"""The dressed man for farther off: made again from the fine one at three smaller sizes, each with its own pictures"""
import sys,time,pickle,json,numpy as np
from fit import *; import fit,extras,guns
B_=dict(tunic=1500,trousers=720,boots=760,collar=150,board_l=26,board_r=26,pipe_l=26,pipe_r=26,sole_l=44,sole_r=44,belt=150,buckle=12,pouch0=40,pouch1=40,pouch2=40,pouch3=40,roll=300,duffel=420,duffel_tie=70,duffel_strap_l=110,duffel_strap_r=110,cap=130,cap_turnup=130,spade_cover=40,spade_handle=70,bottle=96,bottle_cap=16,bottle_strap_a=70,bottle_strap_b=70,bag=110,bag_flap=30,stock=260,barrel=40,receiver=30,mag=40,guard=50,fore=12,hood=20,sling=70,bolt=20,cock=16,handle=16,knob=20,bay_spike=30,bay_socket=16,face=1500,hands=420,chin=60,helmet=280); B_['band0.655']=24; B_['band0.945']=24
C_=dict(sole_l=14,sole_r=14,tunic=400,trousers=180,boots=190,collar=36,belt=44,pouch0=12,pouch1=12,pouch2=12,pouch3=12,roll=84,duffel=110,cap=44,cap_turnup=44,spade_cover=12,spade_handle=14,bottle=24,bag=28,stock=76,barrel=14,receiver=12,mag=8,handle=6,bay_spike=8,face=250,hands=90,helmet=90)
D_=dict(tunic=170,trousers=80,boots=74,belt=20,roll=30,duffel=40,cap_turnup=24,cap=20,bag=8,bottle=8,stock=24,barrel=8,face=50,hands=26,helmet=54)
import pyfqmr
def fewer(p,t,n):
    """open edges kept where that leaves few enough; a tube too plain to thin becomes its own box"""
    if n>=len(t): return p,t
    for border in(True,False):
        s=pyfqmr.Simplify(); s.setMesh(p,t.astype(np.int32)); s.simplify_mesh(target_count=n,aggressiveness=4,preserve_border=border,verbose=0); q,k,_=s.getMesh()
        if len(k)<=max(n*1.12,n+3): return np.asarray(q,float),np.asarray(k,int)
    if len(k)>2*n and n<=20:
        a,b=p.min(0),p.max(0); q=np.array([[x,y,z] for x in(a[0],b[0]) for y in(a[1],b[1]) for z in(a[2],b[2])]); k=np.array([[0,1,3],[0,3,2],[4,6,7],[4,7,5],[0,4,5],[0,5,1],[2,3,7],[2,7,6],[0,2,6],[0,6,4],[1,5,7],[1,7,3]]); return q,k if (tri_n(q,k)*(q[k].mean(1)-q.mean(0))).sum()>0 else k[:,::-1]
    return np.asarray(q,float),np.asarray(k,int)
from cloth import tri_n
fit.decimate=fewer
WHOLE={'cap_star':10,'btn0':0,'eyes':0}
class Low(Fit):
    def __init__(s,man,fine,A,wants):
        s.man=man; s.army='SOV'; s.L=man.lod(); s.A=A; s.fine=fine; s.wants=wants; s.old=[]
        s.P=[]
        for lv,w in wants.items():
            for d in fine:
                k=d['name']; n=w.get(k,WHOLE.get(k,0) if lv=='B' else 0)
                if n: s.P.append((lv,n,d))
    def low(s):
        s.new=[]; t0=time.time()
        for lv,n,d in s.P:
            WANT[d['name']]=n; q,T,nn,hn=one(d); 
            if 'n' in d: hn=d['n']
            s.new.append(dict(d=d,p=q,t=T,n=nn,hn=hn,kind=d['kind'],name=d['name']+'#'+lv,level=lv))
        print('few',round(time.time()-t0,1),flush=True); sh=[]
        for e in s.new:
            if s.flat(e): e['T'],e['B']=near_on(e['p'],e['n'],e['d'],e['hn']); z=.012; sh.append((np.array([[0,0,0],[z,0,0],[z,z,0],[0,z,0.]]),np.array([[0,1,2],[0,2,3]]),np.tile([0,0,1.],(4,1)))); continue
            e['T'],e['B']=near_on(e['p'],e['n'],e['d'],e['hn']); k=DENS[e['kind']]*(1. if e['level']!='D' else .6); q=np.einsum('nk,nkj->nj',e['B'],e['d']['c0'][e['d']['t'][e['T']]]) if e['name'].split('#')[0] in('tunic','trousers','boots') else e['p']; sh.append((q*k,e['t'],vert_n(q,e['t']) if q is not e['p'] else e['n']))
        print('found',round(time.time()-t0,1),flush=True); at=unwrap(sh); print({lv:sum(len(e['t']) for e in s.new if e['level']==lv) for lv in s.wants},'cut',at.width,at.height,'charts',at.chart_count,'sheets',at.atlas_count,round(time.time()-t0,1))
        for i,e in enumerate(s.new):
            if s.flat(e):
                _,_,uv=at.get_mesh(i); u=np.array(uv,float)*[at.width/max(at.width,at.height),at.height/max(at.width,at.height)]; e['cell']=(u.min(0),u.max(0)); e['v']=np.arange(len(e['p'])); e['t2']=e['t']; e['uv']=np.tile(u.mean(0),(len(e['p']),1)); e['p2'],e['n2']=e['p'],e['n']; continue
            v,T,uv=at.get_mesh(i); v=v.astype(int); e['v']=v; e['t2']=T.astype(int); e['uv']=np.array(uv,float)*[at.width/max(at.width,at.height),at.height/max(at.width,at.height)]; e['p2']=e['p'][v]; e['n2']=e['n'][v]
        print({lv:sum(len(e['p2']) for e in s.new if e['level']==lv) for lv in s.wants},'points')
    FLAT=set()
    def flat(s,e): return e['level']=='C' and e['name'].split('#')[0] not in ROUND
    def fill(s,mean):
        """a small plain piece far off: one even patch of what it is on the average"""
        for e in s.new:
            if 'cell' in e:
                a,b=np.floor(e['cell'][0]*fit.N-2).astype(int).clip(0),np.ceil(e['cell'][1]*fit.N+2).astype(int); v=mean[e['name'].split('#')[0]]; s.N[a[1]:b[1],a[0]:b[0]]=[.5,.5,0,.8]; s.M[a[1]:b[1],a[0]:b[0]]=v
ROUND={'tunic','trousers','boots','roll','duffel','cap','cap_turnup','helmet','face','hands','stock'}
def samples(new,M,k=1):
    """what is painted where, piece by piece: places on the fine man, and his picture there"""
    o={}; r=np.random.default_rng(5); H=M.shape[0]
    for e in new:
        p,t,uv=e['p2'],e['t2'],e['uv']; a=np.linalg.norm(np.cross(p[t[:,1]]-p[t[:,0]],p[t[:,2]]-p[t[:,0]]),axis=1); n=int(np.clip(a.sum()/2/.00004,200,20000)); i=r.choice(len(t),n,p=a/a.sum()); b=r.dirichlet([1,1,1],n); q=np.einsum('nk,nkj->nj',b,p[t[i]]); u=(np.einsum('nk,nkj->nj',b,uv[t[i]])*H).astype(int).clip(0,H-1); v=M[u[:,1],u[:,0]]; k=e['name'].split('#')[0]; o[k]=(np.r_[o[k][0],q],np.r_[o[k][1],v]) if k in o else (q,v)
    return o
def coarse(p,t,n):
    """a shape kept from afar, whatever its seams: used where the careful way cannot go so low"""
    import meshoptimizer as mo
    o=np.zeros(t.size,np.uint32); k=mo.simplify_sloppy(o,t.astype(np.uint32).ravel(),p.astype(np.float32),target_index_count=n*3,target_error=.2); k=o[:k].reshape(-1,3).astype(int)
    u,i=np.unique(k,return_inverse=True); return p[u],i.reshape(-1,3)
def farthest(items,S,wants):
    """the man as a dash of colour: no picture, each corner its own shade"""
    from scipy.spatial import cKDTree
    out=[]
    for d in items:
        n=wants.get(d['name'],0)
        if not n: continue
        WANT[d['name']]=n; q,T,nn,hn=one(d)
        if len(T)>1.4*n and n>20: q,T=coarse(q,T,n); nn=vert_n(q,T)
        k,b=near_on(q,nn,d,d['n'] if 'n' in d else hn); g=np.einsum('nk,nkj->nj',b,(d['n'] if 'n' in d else hn)[d['t'][k]]); g/=np.linalg.norm(g,axis=1,keepdims=True)+1e-9
        P,V=S[d['name']]; w,i=cKDTree(P).query(q,k=min(120,len(P))); f=np.exp(-(w/.05)**2)+1e-6; v=np.einsum('nk,nkj->nj',f/f.sum(1,keepdims=True),V[i]); out.append(dict(d=d,p=q,t=T,n=g,p2=q,n2=g,t2=T,v=np.arange(len(q)),T=k,B=b,kind=d['kind'],name=d['name']+'#D',level='D',uv=np.zeros((len(q),2)),mul=v))
    return out
def unwrap(parts):
    at=xatlas.Atlas()
    for p,t,n in parts: at.add_mesh(p.astype('f4'),t.astype('u4'),n.astype('f4'))
    co=xatlas.ChartOptions(); co.max_cost=8. if fit.N>512 else 24.; co.max_iterations=2 if fit.N>512 else 5; co.normal_seam_weight=.6; co.normal_deviation_weight=1.2 if fit.N>512 else .5; co.straightness_weight=3. if fit.N>512 else 1.; po=xatlas.PackOptions(); po.padding=2; po.resolution=fit.N; po.bilinear=True; po.create_image=False; at.generate(co,po); return at
def fine_items(man,P):
    """the pieces as they were sewn, and those of today's file that stay, all alike"""
    L=man.lod(); nb=len(man.names); Wo=np.zeros((len(L['points']),nb)); i=np.arange(len(Wo)); np.add.at(Wo,(i,L['part']),1-L['w2']); np.add.at(Wo,(i,L['part2']),L['w2']); return Wo
def rebuild():
    GX,out=pickle.load(open('sov_dress.pkl','rb')); L=Man('SOV').lod(); t=np.arange; tr=L['triangles']; P=L['paints'][tr[:,0]]; z=L['points'][tr].mean(1); keep=np.r_[t(2793,5291),t(8712,len(tr))]; hd=(z[keep,2]>1.44)
    f=Fit('SOV',out,{**guns.mosin(),**guns.mosin_bolt(),**extras.bayonet()},dict(face=(keep[hd],'face'),hands=(keep[~hd],'skin'),chin=(t(5431,5639),'leather'),helmet=(t(7776,8712),'helmet'))); items=f.P
    for o in f.old:
        ids=o['ids']; r=np.full(len(L['points']),-1); r[ids]=np.arange(len(ids)); items.append(dict(name=o['name'],p=L['points'][ids],n=L['facings'][ids],t=r[tr[o['tr']]][:,::-1],W=f.Wo[ids],kind=o['kind'],c0=L['points'][ids],ids=ids,paint=None))
    return GX,f,items
if __name__=='__main__':
    import faulthandler; faulthandler.dump_traceback_later(45,exit=True); t0=time.time(); GX,f,items=rebuild(); f.new=[dict(d=d,p=d['p'],t=d['t'],n=d.get('n'),hn=d['n'] if 'n' in d else vert_n(d['p'],d['t']),name=d['name']) for d in items]; A=f.sky(); A={e['name']:A[i] for i,e in enumerate(f.new)}; print('sky',round(time.time()-t0,1)); res={}
    fineM=np.asarray(Image.open('sov_M.png')).astype(float)/255; S=samples(pickle.load(open('sov_fit.pkl','rb'))[1],fineM); mean={k:v[1].mean(0) for k,v in S.items()}
    for stem,N,w in(('sov_b',1024,{'B':B_}),('sov_c',512,{'C':C_})):
        fit.N=N; g=Low(f.man,items,A,w); g.low(); g.bake(N); g.fill(mean); g.save(stem)
        if stem=='sov_c': g.new+=farthest(items,S,D_)
        for e in g.new: e['d']={k:e['d'][k] for k in('name','paint','W','t','ids','kind') if k in e['d']}; e.pop('hn',None)
        res[stem]=g.new
    pickle.dump(res,open('sov_low.pkl','wb')); print('all',round(time.time()-t0,1))
