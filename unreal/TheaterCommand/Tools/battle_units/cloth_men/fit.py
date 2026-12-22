"""From the dressed man to what the game draws: near mesh, one picture atlas (relief, tone, roughness), mid mesh."""
import pickle,sys,time,os,numpy as np,xatlas
from concurrent.futures import ThreadPoolExecutor
from bake import *; from gunview import hard; import guns,extras
from man import *
N=2048
WANT=dict(tunic=4400,trousers=1900,boots=1800,collar=420,roll=900,duffel=1300,cap=420,cap_turnup=420,bag=420,bottle=260,stock=620,sling=220,knob=60)
# what only some of them carry throws no baked shade on the rest
CHOICE={'eyes','helmet','chin','cap','cap_turnup','cap_star','roll','duffel','duffel_tie','duffel_strap_l','duffel_strap_r','bay_spike','bay_socket','bay_arm','sling'}
SHARP={'steel','wood','sole','board','leather','canvas'}
DENS=dict(cloth=1.,kirza=.8,sole=.55,wool=.8,wood=1.05,steel=.9,leather=1.,canvas=1.,felt=.9,board=1.3,skin=1.,face=1.55,helmet=.85,flat=.5)
def gather(man,L,out,gun,keep):
    """every piece as (name, p, t, n, paint, W, kind, c0, high)"""
    nb=len(man.names); P=[]; I=np.eye(nb)
    for k,d in out.items(): P.append(dict(name=k,p=d['p'],t=d['t'],paint=d['paint'],W=d['W'],kind=d['kind'],c0=d.get('c0',d['p'])))
    for k,(pn,p,t) in gun.items():
        b=man.names.index('bolt' if k in('bolt','cock','handle','knob') else 'weapon'); P.append(dict(name=k,p=p,t=t,paint=pn,W=np.tile(I[b],(len(p),1)),kind={8:'wood',9:'steel',6:'canvas'}[pn],c0=p))
    return P
def one(d):
    """fewer triangles for one piece; what each new point is on the fine one"""
    want=WANT.get(d['name'],len(d['t'])); p,t=(decimate(d['p'],d['t'],want) if want<len(d['t']) else (d['p'],d['t'])); hn=vert_n(d['p'],d['t'])
    if d['kind'] in SHARP: q,T,n=hard(p,t); 
    else: q,T,n=p,t,vert_n(p,t)
    return q,T,n,hn
def near_on(q,nq,d,hn,k=8):
    from scipy.spatial import cKDTree
    t=d['t']; o=np.argsort(t.ravel(),kind='stable'); st=np.zeros(len(d['p'])+1,np.int64); np.add.at(st,t.ravel()+1,1); st=np.cumsum(st); inc=o//3
    if '_kd' not in d: d['_kd']=cKDTree(d['p'])
    _,c=d['_kd'].query(q,k=min(k,len(d['p'])),workers=4); T,B=closest(q,nq,d['p'],t,hn,c.reshape(len(q),-1),st,inc); bad=T<0
    if bad.any(): T[bad]=inc[st[c.reshape(len(q),-1)[bad,0]]]; B[bad]=1/3
    return T,B
def unwrap(parts):
    """parts: (shape for the cut, t, scale); one atlas. Gives uv per new point, which old point it was, triangles"""
    at=xatlas.Atlas()
    for p,t,n in parts: at.add_mesh(p.astype('f4'),t.astype('u4'),n.astype('f4'))
    co=xatlas.ChartOptions(); co.max_cost=3.2; co.max_iterations=2; co.normal_seam_weight=1.; co.straightness_weight=4.; po=xatlas.PackOptions(); po.padding=3; po.resolution=N; po.bilinear=True; po.create_image=False
    lo,hi=None,None; at.generate(co,po); return at
import cloths
class Fit:
    def __init__(s,name,out,gun,keep):
        """keep: {name: (old triangles, kind)} pieces of today's file that stay as they are"""
        s.man=Man(name); s.army=name.split('_')[0]; s.L=L=s.man.lod(); s.P=gather(s.man,L,out,gun,keep); nb=len(s.man.names)
        Wo=np.zeros((len(L['points']),nb)); i=np.arange(len(Wo)); np.add.at(Wo,(i,L['part']),1-L['w2']); np.add.at(Wo,(i,L['part2']),L['w2'])
        s.old=[]
        for k,(tr,kind) in keep.items(): s.old.append(dict(name=k,ids=np.unique(L['triangles'][tr]),tr=np.asarray(tr),kind=kind))
        s.Wo=Wo
    def low(s):
        """fewer points, then where the picture is cut"""
        t0=time.time(); s.new=[]
        for d in s.P:
            q,T,n,hn=one(d); s.new.append(dict(d=d,p=q,t=T,n=n,hn=hn,kind=d['kind'],name=d['name']))
        for o in s.old:
            r=np.full(len(s.L['points']),-1); r[o['ids']]=np.arange(len(o['ids'])); t=r[s.L['triangles'][o['tr']]][:,::-1]; s.new.append(dict(d=None,old=o,p=s.L['points'][o['ids']],t=t,n=s.L['facings'][o['ids']],kind=o['kind'],name=o['name']))
        sh=[]
        for e in s.new:
            if e['d'] is not None:
                e['T'],e['B']=near_on(e['p'],e['n'],e['d'],e['hn']); c0=e['d']['c0']; q=np.einsum('nk,nkj->nj',e['B'],c0[e['d']['t'][e['T']]]) if e['name'] in('tunic','trousers','boots') else e['p']
                cn=vert_n(q,e['t']) if e['name'] in('tunic','trousers','boots') else e['n']
            else: q,cn=e['p'],e['n']
            k=DENS[e['kind']]; sh.append((q*k,e['t'],cn))
        print('low',sum(len(e['t']) for e in s.new),round(time.time()-t0,1)); t0=time.time(); at=unwrap(sh); print('cut',at.width,at.height,'used',round(at.utilization if not hasattr(at.utilization,'__len__') else at.utilization[0],3),'charts',at.chart_count,'sheets',at.atlas_count,round(time.time()-t0,1))
        for i,e in enumerate(s.new):
            v,T,uv=at.get_mesh(i); v=v.astype(int); e['v']=v; e['t2']=T.astype(int); e['uv']=np.array(uv,float); e['p2']=e['p'][v]; e['n2']=e['n'][v]
            if at.width!=at.height: e['uv']=e['uv']*[at.width/max(at.width,at.height),at.height/max(at.width,at.height)]
        s.at=at
    A=None
    def sky(s):
        """how much open sky each fine point sees, near and wide"""
        ms=[(e['d']['p'],e['d']['t']) if e['d'] is not None else (e['p'],e['t']) for e in s.new if e['name'] not in CHOICE]
        jobs=[(e['d']['p'],e['hn']) if e['d'] is not None else (e['p'],e['n']) for e in s.new]; J=[]
        import multiprocessing as mp
        def work(a): 
            p,m=jobs[a]; m=m/(np.linalg.norm(m,axis=1,keepdims=True)+1e-12); return rays_ao(p,m,ms,40,.26,a),rays_ao(p,m,ms,24,.035,a+99,0)
        global _w; _w=work
        with mp.get_context('fork').Pool(4) as pl: A=pl.map(_go,sorted(range(len(jobs)),key=lambda a:-len(jobs[a][0])),1); 
        A=dict(zip(sorted(range(len(jobs)),key=lambda a:-len(jobs[a][0])),A))
        return A
    def bake(s,N=N):
        """normal (rg), weave (b), sky (a); tone x2 (rgb), roughness (a)"""
        t0=time.time(); off=0; P=[];NN=[];UV=[];T=[];O=[]
        for i,e in enumerate(s.new): P.append(e['p2']);NN.append(e['n2']);UV.append(e['uv']);T.append(e['t2']+off);O.append(np.full(len(e['t2']),i));off+=len(e['p2'])
        P,NN,UV,T,O=map(np.concatenate,(P,NN,UV,T,O)); tid,bar=raster(UV,T,N); ys,xs=np.nonzero(tid>=0); k=tid[ys,xs]; b=bar[ys,xs].astype(float); q=np.einsum('nk,nkj->nj',b,P[T[k]]); n=np.einsum('nk,nkj->nj',b,NN[T[k]]); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-12; print('texels',len(q),round(len(q)/N/N,3),round(time.time()-t0,1))
        # the open sky at each fine point
        if s.A is not None: A={i:s.A[e['name'].split('#')[0]] for i,e in enumerate(s.new)}
        else: A=s.sky()
        print('sky',round(time.time()-t0,1))
        M=len(q); hn=n.copy(); h=np.zeros(M,'f4'); c=np.ones(M,'f4'); r=np.full(M,.9,'f4'); w=np.zeros(M,'f4'); ao=np.ones(M,'f4'); cav=np.ones(M,'f4'); fade=np.zeros(M,'f4'); dirt=np.zeros(M,'f4'); o=O[k]
        for i,e in enumerate(s.new):
            m=np.nonzero(o==i)[0]
            if not len(m): continue
            a0,a1=A[i]
            if e['d'] is not None:
                d=e['d']; TT,B=near_on(q[m],n[m],d,e['hn']); F=d['t'][TT]; g=np.einsum('nk,nkj->nj',B,e['hn'][F]); g/=np.linalg.norm(g,axis=1,keepdims=True)+1e-12
                if e['kind'] not in SHARP: hn[m]=g
                c0=np.einsum('nk,nkj->nj',B,d['c0'][F]); ao[m]=np.maximum((B*a0[F]).sum(1),.34); cav[m]=np.maximum((B*a1[F]).sum(1),.55)
            else:
                F=T[k[m]]-(np.cumsum([0]+[len(x['p2']) for x in s.new]))[i]; F=e['v'][F]; c0=q[m]; ao[m]=(b[m]*a0[F]).sum(1); cav[m]=(b[m]*a1[F]).sum(1)
            h[m],c[m],r[m],w[m]=cloths.detail(e['kind'],e['name'],c0,n[m],s.man)
            fade[m],dirt[m]=cloths.wear(e['kind'],e['name'],q[m],hn[m],ao[m],cav[m])
        print('detail',round(time.time()-t0,1))
        # slope of the small heights, along the picture, inside each piece of it
        img=np.zeros((N,N),'f4'); img[ys,xs]=h; own=np.full((N,N),-1,np.int32); own[ys,xs]=o
        def slope(ax):
            f=np.roll(img,-1,ax);g=np.roll(img,1,ax); a=np.roll(own,-1,ax)==own;bb=np.roll(own,1,ax)==own; return np.where(a&bb,(f-g)/2,np.where(a,f-img,np.where(bb,img-g,0)))[ys,xs]*N
        hu,hv=slope(1),slope(0)
        e1=P[T[k,1]]-P[T[k,0]];e2=P[T[k,2]]-P[T[k,0]];d1=UV[T[k,1]]-UV[T[k,0]];d2=UV[T[k,2]]-UV[T[k,0]]
        X1=np.cross(e2,n);X2=np.cross(n,e1); vol=(np.cross(e1,e2)*n).sum(1); sg=np.where(np.abs(vol)<1e-14,1e-14,vol)[:,None]; TT=(X1*d1[:,:1]+X2*d2[:,:1])/sg; BB=(X1*d1[:,1:]+X2*d2[:,1:])/sg   # true slopes of u and v
        lim=.9; dv=TT*hu[:,None]+BB*hv[:,None]; l=np.linalg.norm(dv,axis=1,keepdims=True); dv*=np.tanh(l/lim)*lim/np.maximum(l,1e-9); g=hn-dv; g/=np.linalg.norm(g,axis=1,keepdims=True)
        sc=1/np.sqrt(np.maximum((TT**2).sum(1),(BB**2).sum(1)))[:,None]; Tn,Bn=TT*sc,BB*sc
        a=(g*n).sum(1); g=g+n*np.clip(.18-a,0,None)[:,None]; g/=np.linalg.norm(g,axis=1,keepdims=True); a=(g*n).sum(1); gt=(g*Tn).sum(1);gb=(g*Bn).sum(1); tt=(Tn*Tn).sum(1);tb=(Tn*Bn).sum(1);bb=(Bn*Bn).sum(1); de=tt*bb-tb*tb; de=np.where(de<1e-4,1e-4,de); x=(gt*bb-gb*tb)/de; y=(gb*tt-gt*tb)/de; l=np.sqrt(x*x+y*y+a*a); x/=l;y/=l
        x=np.clip(x,-.98,.98);y=np.clip(y,-.98,.98)
        cl=np.clip(ao,0,1); tone=c*(.42+.58*np.clip(cl*1.35,0,1))*(.80+.24*np.clip((cav-.55)/.45,0,1.0)); s.N=np.zeros((N,N,4),'f4'); s.M=np.zeros((N,N,4),'f4'); s.N[...,:2]=.5; s.M[...]=.5
        s.N[ys,xs]=np.stack([x*.5+.5,y*.5+.5,w,np.clip(ao,0,1)],1); s.M[ys,xs]=np.stack([np.sqrt(np.clip(tone,0,4))*.5,fade,dirt,r],1); s.pad(tid>=0); print('baked',round(time.time()-t0,1))
    def colour(s,e):
        from man import paints
        c=paints(s.army,s.man); return c[e['d']['paint']] if e['d'] is not None else c[int(np.bincount(s.L['paints'][e['old']['ids']]).argmax())]
    def pad(s,has):
        """carry each piece's edge outwards, so no seam shows when the picture is seen small"""
        from scipy.ndimage import distance_transform_edt as E
        _,(iy,ix)=E(~has,return_indices=True); s.N=s.N[iy,ix]; s.M=s.M[iy,ix]
    def save(s,stem):
        for k in('N','M'): Image.fromarray((getattr(s,k)*255+.5).astype('u1'),'RGBA').save(f'{stem}_{k}.png',compress_level=1)
def _go(a): return _w(a)
def sov():
    GX,out=pickle.load(open('sov_dress.pkl','rb')); t=np.arange; L=Man('SOV').lod(); tr=L['triangles']; P=L['paints'][tr[:,0]]; z=L['points'][tr].mean(1); keep=np.r_[t(2793,5291),t(8712,len(tr))]; ey=np.isin(P[keep],(46,47)); hd=(z[keep,2]>1.44)&~ey
    f=Fit('SOV',out,{**guns.mosin(),**guns.mosin_bolt(),**extras.bayonet()},dict(face=(keep[hd],'face'),hands=(keep[~hd&~ey],'skin'),eyes=(keep[ey],'flat'),chin=(t(5431,5639),'leather'),helmet=(t(7776,8712),'helmet'))); f.low(); f.bake(); f.save('sov'); return GX,f
if __name__=='__main__':
    GX,f=sov(); f.P=None; f.at=None
    for e in f.new:
        if e['d'] is not None: e['d'].pop('_kd',None)
    pickle.dump((GX,f.new,f.Wo),open('sov_fit.pkl','wb'))
