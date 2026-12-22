"""The same men, the same light and camera: as they are in the game today, and dressed and told apart"""
import pickle,sys,json
from scene import *; from look2 import *; from cloth import vert_n
from PIL import Image
man=Man('SOV'); g_=json.load(open('gaits/soldier_SOV.gaits.json'))
for k,v in g_['clips'].items(): man.d['clips'][k]=v
_,new,Wo=pickle.load(open('sov_ride.pkl','rb')); L=man.lod(); NM=man.names; BP=paints('SOV',man)
GEAR=dict(helmet=('helmet','chin'),cap=('cap','cap_turnup','cap_star'),roll=('roll',),sack=('duffel','duffel_tie','duffel_strap_l','duffel_strap_r'),spade=('spade_cover','spade_handle','spade_strap0.03','spade_strap-0.06'),bottle=('bottle','bottle_cap','bottle_strap_a','bottle_strap_b'),bag=('bag','bag_flap'),bayonet=('bay_spike','bay_socket','bay_arm'))
W2=[e['w2'] for e in new]
def rot(ax,deg):
    a=np.radians(deg); c,s=np.cos(a),np.sin(a); return {'x':np.array([[1,0,0],[0,c,-s],[0,s,c]]),'y':np.array([[c,0,s],[0,1,0],[-s,0,c]]),'z':np.array([[c,-s,0],[s,c,0],[0,0,1]])}[ax]
def bent(clip,t,post):
    """his clip, with his own bearing laid on it: post {bone:(axis,deg)...} turned about the bone, all it carries with it"""
    G,X=man.pose(clip,t); G=G.copy();X=X.copy()
    for b,ax,dg in post:
        i=NM.index(b); R=rot(ax,dg); kids=[j for j in range(len(NM)) if j==i or any(k==i for k in chain(j))]; 
        for j in kids: X[j]=X[i]+R@(X[j]-X[i]); G[j]=R@G[j]
    return G,X
def chain(j):
    o=[]; p=man.parent[j]
    while p is not None: o.append(p); p=man.parent[p]
    return o
def face(k):
    p,n,ti=L['points'].copy(),L['facings'].copy(),np.ones((len(L['points']),3)); f=man.d['faces'][k]; q=f['near']; at=np.array(q.get('at',[]),int); 
    if len(at): p[at]+=np.array(q['move']).reshape(-1,3); n[at]=np.array(q['facing']).reshape(-1,3)
    fd=man.d['face_detail']['faces'].get(str(k),{}).get('near',{}); a=np.array(fd.get('tint_at',[]),int)
    if len(a): ti[a]=np.array(fd['tint']).reshape(-1,3)
    return p,n,ti*np.where(np.isin(L['paints'],(7,))[:,None],np.array(f['tone']),1)
def soldier(m):
    GX=bent(m['clip'],m['t'],m.get('post',())); h,b=m.get('high',1.),m.get('wide',1.); Rz=rot('z',m['turn']); S=np.diag([h*b,h*b,h]); hide=set(sum((GEAR[k] for k in GEAR if k not in m['gear']),())); fp,fn,ft=face(m.get('face',0)); ms=[]; tone=m.get('tone',1.)
    base=np.array([BP.get(int(p),BP[0]) for p in L['paints']])*ft; c=paints('SOV',man); c['piping']=np.array([.42,.10,.17]); c['star']=np.array([.62,.08,.07])
    for e,W in zip(new,W2):
        if e['name'] in hide: continue
        if e['d'] is None: ids=e['old']['ids'][e['v']]; p,n,col=fp[ids],fn[ids],base[ids]
        else: p,n=e['p2'],e['n2']; col=np.tile(c[e['d']['paint']],(len(p),1)); 
        if e['kind'] in('cloth','board','wool','canvas') and e['name'] not in('pipe_l','pipe_r'): col=col*tone
        p,n=posed(man,p,W,GX),turned(p,n,W,GX); p=p@(Rz@S).T+m['at']; n=n@(Rz@np.linalg.inv(S)).T; n/=np.linalg.norm(n,axis=1,keepdims=True)
        ms.append(mesh(p,e['t2'],n,np.clip(col,0,1),e['uv'],order=[0,2,1],mk='/sov_M.png',nmap='/sov_N.png',patch=patch(bleach=m.get('bleach',.5),dirt=m.get('dirt',.75))))
    return ms
def today(m):
    GX=man.pose(m['clip0'],m['t0']); p,n=man.skin(L['points'],L['facings'],L['part'],L['part2'],L['w2'],GX); Rz=rot('z',m['turn0'] if 'turn0' in m else m['turn']); return [mesh(p@Rz.T+m['at'],L['triangles'],n@Rz.T,colours(man,'SOV',L))]
def field(seed=4,near=1200,wide=30,deep=45,back=-4,clear=()):
    r=np.random.default_rng(seed); n=1024; f=np.fft.fftfreq(n)*n; k=np.hypot(*np.meshgrid(f,f)); q=lambda s,w:(lambda a:a/a.std())(np.fft.ifft2(np.fft.fft2(r.normal(size=(n,n)))*np.exp(-((k-s)/w)**2)).real); a=q(0,7)*.5+q(12,12)*.4+q(60,50)*.45+q(200,140)*.4; im=np.clip(np.array([.700,.655,.520])+a[...,None]*np.array([.030,.032,.036]),0,1); Image.fromarray((im*255).astype('u1')).save('ground.png',compress_level=1)
    p=np.array([[-20,-120,0],[260,-120,0],[260,120,0],[-20,120,0.]]); G=mesh(p,np.array([[0,1,2],[0,2,3]]),np.tile([0,0,1.],(4,1)),None,p[:,:2]/6.,order=[0,2,1],map='/ground.png',cast=False)
    P=[];T_=[];C=[];N_=[]; k=0; x=back+(deep-back)*r.random(near)**1.5; y=(r.random(near)-.5)*wide*(.35+x.clip(0)/deep*1.6)
    for a,b in zip(x,y):
        if any(np.hypot(a-c[0],b-c[1])<.35 for c in clear): continue
        s=r.uniform(.5,1.25); hue=r.random()
        for _ in range(int(r.integers(7,14))):
            an=r.uniform(0,6.28); le=r.uniform(.10,.24)*s; w=.0035*s; d=np.array([np.cos(an),np.sin(an),0]); o=np.array([a,b,0])+d*r.uniform(0,.05)*s; sd=np.array([-d[1],d[0],0])*w; lean=r.uniform(.15,.6); m1=o+d*le*lean*.35+[0,0,le*.6]; tp=o+d*le*lean+[0,0,le]; P+=[o-sd,o+sd,m1-sd*.8,m1+sd*.8,tp]; T_+=[(k,k+1,k+2),(k+1,k+3,k+2),(k+2,k+3,k+4)]; c0=np.array([.40,.40,.22])*(.8+.4*hue); C+=[c0*.7]*2+[c0]*2+[c0*1.35+.05]; N_+=[[0,0,1.]]*5; k+=5
    return [G,mesh(np.array(P),np.array(T_),np.array(N_),np.clip(np.array(C),0,1),double=True)]
def grade(fn,out,q=93):
    a=np.asarray(Image.open(fn).convert('RGB')).astype('f4')/255; g=a@np.array([.3,.59,.11],'f4'); a=g[...,None]+(a-g[...,None])*.80; Image.fromarray((np.clip(a*.97+.02,0,1)*255).astype('u1')).save(out,quality=q)
SQUAD=[  # (placed as in his picture: the camera low behind them; then the rest of the section ahead)
 dict(at=[0,.22,0],turn=2,clip='jog_loaded',t=.10,high=1.02,wide=1.05,gear={'helmet','roll','spade','bottle','bag'},bleach=.45,dirt=.9,face=1,post=(('spine_01','y',5),('head','z',14)),clip0='run',t0=.10),
 dict(at=[1.95,-.95,0],turn=-4,clip='dash',t=.22,high=.955,wide=.98,gear={'cap','sack','bottle','bag'},bleach=.85,dirt=.6,face=2,tone=np.array([1.05,1.04,1.0]),post=(('head','z',-20),),clip0='run',t0=.32),
 dict(at=[4.3,1.55,0],turn=5,clip='run_tired',t=.40,high=1.05,wide=.955,gear={'helmet','sack','spade','bayonet'},bleach=.65,dirt=1.,face=3,tone=np.array([.92,.93,.92]),post=(('neck','y',-14),('head','y',-16)),clip0='run',t0=.55),
 dict(at=[6.6,-2.6,0],turn=-8,clip='sprint',t=.12,high=.985,wide=1.07,gear={'helmet','roll','bag','bayonet'},bleach=.3,dirt=.7,face=4,post=(('head','z',10),),clip0='run',t0=.20),
 dict(at=[8.4,3.7,0],turn=9,clip='run_c',t=.35,high=1.03,wide=1.,gear={'cap','roll','spade','bottle'},bleach=.9,dirt=.8,face=5,tone=np.array([1.08,1.05,.98]),clip0='run',t0=.42),
 dict(at=[10.5,.35,0],turn=0,clip='advance_b',t=.3,high=.965,wide=1.03,gear={'helmet','sack','spade','bottle','bag'},bleach=.55,dirt=.9,face=6,clip0='run',t0=.05),
 dict(at=[13.,-5.2,0],turn=-3,clip='sprint_c',t=.3,high=1.,wide=.98,gear={'helmet','bottle','bag','bayonet'},bleach=.7,dirt=.7,face=7,clip0='run',t0=.6)]
def picture(kind,stem,eye,at,fov,w=1280,h=720,ratio=1,sun=(-.35,-.85,.75),men=SQUAD,**k):
    ms=sum(((soldier if kind=='after' else today)(m) for m in men),[]); view(f'{stem}.json',ms+field(clear=[(m['at'][0],m['at'][1]) for m in men]),eye,at,fov=fov,w=w,h=h,sun_from=list(sun),shadowSpan=14,ratio=ratio,sky='#aab3b6',fog=[25,150],**k)
if __name__=='__main__':
    r=float(sys.argv[1]) if len(sys.argv)>1 else 1
    for k in('before','after'):
        picture(k,k,[-3.3,.05,2.12],[1.2,-.12,1.28],46,ratio=r)
        picture(k,k+'_front',[4.6,-1.7,1.55],[.9,-.35,1.12],40,ratio=r,men=SQUAD[:2]+[dict(SQUAD[4],at=[-1.6,.95,0]),dict(SQUAD[3],at=[-3.2,-1.9,0]),dict(SQUAD[5],at=[-4.4,.1,0])],sun=(.55,-.8,.75))
