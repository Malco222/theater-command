"""Two bones a point, chosen over the poses he really takes, and what lies on his cloth bends as the cloth under it does"""
import numpy as np, itertools
from cloth import vert_n
from bake import closest
from look2 import posed,weights
CLIPS=('idle','walk','run','run_b','run_c','advance','advance_b','creep','flee','crawl','kneel_down','go_prone','fire_stand','fire_kneel','fire_prone','throw_grenade','cower','sprint','sprint_b','dash','dash_b','jog_loaded','run_tired','limp_l','die_back_a','die_side_b','stretcher_front','reel_walk')
RIDES=('board_','pipe_','btn','duffel_strap'); WHOLE=('btn',)
def poses(man): return [man.pose(c,man.d['clips'][c]['long']*f) for c in CLIPS if c in man.d['clips'] for f in(.15,.5,.85)]
def bones(man,p,S):
    """where each bone alone would take each point: bones x points x poses x 3"""
    G=np.array([g for g,_ in S]);X=np.array([x for _,x in S]); return lambda b,i: np.einsum('sjk,nk->nsj',G[:,b],p[i]-man.head[b])+X[None,:,b]
def fit(man,p,aim,cand,S):
    """the best two of cand (points x k bones, -1 none) and their share, for points p to follow aim (points x poses x 3)"""
    n,k=cand.shape; best=np.full(n,1e9); out=np.zeros((n,len(man.names))); at=bones(man,p,S); U=np.unique(cand[cand>=0]); pos={b:np.full((n,len(S),3),0,'f4') for b in U}; has=np.zeros((n,len(man.names)),bool)
    for b in U: i=np.nonzero((cand==b).any(1))[0]; pos[b][i]=at(b,i); has[i,b]=True
    for a,b in itertools.combinations_with_replacement(U,2):
        i=np.nonzero(has[:,a]&has[:,b])[0]
        if not len(i): continue
        A,B=pos[a][i],pos[b][i]; d=A-B; w=np.clip((d*(aim[i]-B)).sum((1,2))/np.maximum((d*d).sum((1,2)),1e-9),0,1); e=((w[:,None,None]*A+(1-w)[:,None,None]*B-aim[i])**2).sum((1,2)); o=e<best[i]-1e-9; j=i[o]; best[j]=e[o]; out[j]=0; out[j,b]+=1-w[o]; out[j,a]+=w[o]
    return out,np.sqrt(best/len(S))
def top(W,k): o=np.argsort(-W,1)[:,:k]; return np.where(np.take_along_axis(W,o,1)>.02,o,-1)
def ride(man,new,Wo,least=.0045,say=True):
    """sets e['w2'] on every piece (and lifts what would sink in the cloth)"""
    S=poses(man); by={e['name']:e for e in new}
    for e in new:
        W=weights(e,Wo); W=np.where(W<1e-4,0,W); W/=W.sum(1,keepdims=True)
        if (np.count_nonzero(W,1)<=2).all(): e['w2']=W; continue
        aim=np.stack([posed(man,e['p2'],W,g) for g in S],1); e['w2'],r=fit(man,e['p2'],aim,top(W,5),S)
        if say: print(e['name'],'off by mm: mean',round(r.mean()*1e3,1),'worst',round(r.max()*1e3,1))
    tu=by['tunic']; q,t=tu['p2'],tu['t2']; h=vert_n(q,t); inc=np.argsort(t.ravel(),kind='stable')//3; st=np.r_[0,np.cumsum(np.bincount(t.ravel(),minlength=len(q)))]
    from scipy.spatial import cKDTree
    kd=cKDTree(q); PS=np.stack([posed(man,q,tu['w2'],g) for g in S],1).astype('f4'); F=lambda Q,T: frame(Q[T[:,0]],Q[T[:,1]],Q[T[:,2]])
    was={}
    for e in new:
        if not e['name'].startswith(RIDES): continue
        if e['name'].startswith('pipe_'):   # the piping goes where its board goes
            b,p0=was[e['name'].replace('pipe','board')]; _,i=cKDTree(p0).query(e['p2']); e['p2']=e['p2']+(b['p2']-p0)[i]; e['w2']=b['w2'][i]; continue
        was[e['name']]=(e,e['p2'].copy()); stiff=e['name'].startswith('board_'); p=e['p2'].copy(); whole=e['name'].startswith(WHOLE); s=p.mean(0,keepdims=True) if whole else p; _,c=kd.query(s,k=24); T,B=closest(s,np.repeat(e['n2'].mean(0,keepdims=True),1,0) if whole else np.zeros_like(s)+smooth_n(s,q,h,kd),q,t,h,c.astype(np.int64),st,inc); ok=T>=0; 
        f=t[np.where(ok,T,inc[st[c[:,0]]])]; B=np.where(ok[:,None],B,1/3); foot=np.einsum('nk,nkj->nj',B,q[f]); R=F(q,f); o=np.einsum('nij,ni->nj',R,s-foot)  # in the cloth's own frame: along, across, off it
        far=np.linalg.norm(s-foot,axis=1)>.05
        if whole: mv=np.zeros(1); 
        else: mv=np.where(far|stiff,0,np.clip(least-o[:,2],0,None)); o[:,2]+=mv; p=p+R[:,:,2]*mv[:,None]; s=p
        aim=np.stack([np.einsum('nk,nkj->nj',B,PS[:,j][f])+np.einsum('nij,nj->ni',F(PS[:,j],f),o) for j in range(len(S))],1); w=np.einsum('nk,nkj->nj',B,tu['w2'][f]); w2,r=fit(man,s,aim,top(w,6),S); keep=e['w2'].copy(); e['w2']=np.repeat(w2,len(p),0) if whole else np.where(far[:,None],keep,w2); e['p2']=p
        if not whole:   # what still dips into the cloth in one pose or another stands off it by that much, eased along the piece
            for _ in range(2):
                P2=np.stack([posed(man,e['p2'],e['w2'],g) for g in S],1); dip=np.stack([(.0015 if stiff else least*.8)-((P2[:,j]-np.einsum('nk,nkj->nj',B,PS[:,j][f]))*F(PS[:,j],f)[:,:,2]).sum(1) for j in range(len(S))],1); up=np.where(far,0,np.clip(np.quantile(dip,.93,axis=1),0,.009)); _,c8=cKDTree(e['p2']).query(e['p2'],k=min(60 if stiff else 14,len(p))); up=.5*up[c8].max(1)+.5*up[c8].mean(1); e['p2']=e['p2']+R[:,:,2]*up[:,None]*.8; mv=np.maximum(mv,up)
        if say: print(e['name'],'on cloth, off by mm: mean',round(r.mean()*1e3,1),'worst',round(r.max()*1e3,1),'lifted',round(mv.max()*1e3,1),'far',int(far.sum()))
def smooth_n(s,q,h,kd): _,i=kd.query(s,k=6); n=h[i].mean(1); return n/np.linalg.norm(n,axis=1,keepdims=True)
def frame(a,b,c): x=b-a; n=np.cross(x,c-a); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-12; x=x/(np.linalg.norm(x,axis=1,keepdims=True)+1e-12); return np.stack([x,np.cross(n,x),n],2)
if __name__=='__main__':
    import pickle,json; from man import Man; m=Man('SOV'); m.d['clips'].update(json.load(open('gaits/soldier_SOV.gaits.json'))['clips']); GX,new,Wo=pickle.load(open('sov_fit.pkl','rb')); ride(m,new,Wo); pickle.dump((GX,new,Wo),open('sov_ride.pkl','wb'))
