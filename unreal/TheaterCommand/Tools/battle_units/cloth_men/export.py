"""The dressed man as the game reads him: Content/Models/Soldiers/Cloth/soldier_SOV.json and his pictures"""
import pickle,json,sys,os,shutil,numpy as np
from man import PROJECT
from squad import GEAR,face,L,man
OUT=sys.argv[1] if len(sys.argv)>1 else PROJECT+'/Content/Models/Soldiers/Cloth'
KITS=['helmet','cap','roll','sack','spade','bottle','bag','bayonet','weapon']   # kit k is bit k of a man's mask; 255: always worn; weapon: all that rides on his gun's bones (put away: a rider unarmed)
ISSUE=dict(own_helmet='helmet',bare='cap',cap=.22,one_of=[dict(share=.52,kits=['roll']),dict(share=.33,kits=['sack']),dict(share=.15,kits=[])],each=dict(spade=.62,bottle=.72,bag=.8,bayonet=.3),load=['roll','sack'],
  own_finishes={'plain':0,'summer dust':.12,'mud':.25})   # the helmets of his old file that this one stands for, and the dirt each adds; the others are drawn as they were, on his head
NEWP={60:('piping','6B1A2B'),61:('star','9E1412')}
KIT={n:KITS.index(k) for k,v in GEAR.items() for n in v}
def rnd(a,k): return [int(x) if float(x).is_integer() else x for x in np.round(np.asarray(a,float).ravel(),k).tolist()]
def paint_of(e):
    if e['d'] is None: return L['paints'][e['old']['ids'][e['v']]]
    d=e['d']
    if d.get('ids') is not None: tri=d['ids'][d['t'][e['T']]]; return L['paints'][tri[np.arange(len(tri)),e['B'].argmax(1)]][e['v']]
    p={'piping':60,'star':61}.get(d['paint'],None); return np.full(len(e['p2']),p if p is not None else man_names.index(d['paint']) if isinstance(d['paint'],str) else d['paint'])
from man import NAMES as man_names
GUN=[i for i,n in enumerate(man.names) if n in('weapon','bolt','bipod')]
KINDS=dict(cloth=1,board=1,wool=1,canvas=1,skin=2,face=2)
def rows(ps,k=None):
    """pieces joined: every list one entry a point"""
    o=dict(at=[],facing=[],uv=[],part=[],part2=[],w2=[],paint=[],kit=[],kind=[],triangles=[]); off=0; ti=[]; mul=[]
    for e in ps:
        W=e['w2']; a=np.argsort(-W,1)[:,:2]; i=np.arange(len(W)); w=W[i,a[:,1]]/(W[i,a[:,0]]+W[i,a[:,1]]); p2=np.where(w>1e-3,a[:,1],a[:,0]); w=np.where(w>1e-3,w,0); pt=paint_of(e); n=len(W)
        kd=np.full(n,KINDS.get(e['kind'],0)); kd=np.where(np.isin(pt,(7,)),2,kd); kd=np.where(np.isin(pt,(46,47)),0,kd)
        if e['name'] in('pipe_l','pipe_r'): kd[:]=0
        P,N,T=e['p2'],e['n2'],np.ones((n,3)); f=k if k is not None else 0; fp,fn,ft=FACE[f]
        if e['d'] is None: ids=e['old']['ids'][e['v']]; P,N,T=fp[ids],fn[ids],ft[ids]
        elif e['d'].get('ids') is not None: tri=e['d']['ids'][e['d']['t'][e['T']]]; B=e['B']; v=e['v']; P=P+np.einsum('nk,nkj->nj',B,(fp-L['points'])[tri])[v]; N=N+np.einsum('nk,nkj->nj',B,(fn-L['facings'])[tri])[v]; N/=np.linalg.norm(N,axis=1,keepdims=True)+1e-9; T=np.einsum('nk,nkj->nj',B,ft[tri])[v]
        if k is None and f==0: pass
        o['at'].append(P);o['facing'].append(N);o['uv'].append(e['uv']);o['part'].append(a[:,0]);o['part2'].append(p2);o['w2'].append(w);o['paint'].append(pt);o['kit'].append(np.full(n,KIT.get(e['name'],255)));o['kind'].append(kd);o['triangles'].append(e['t2'][:,[0,2,1]]+off);ti.append(T);mul.append(e.get('mul',np.zeros((n,4)))); off+=n
    o={q:np.concatenate(v) for q,v in o.items()}; o['kit']=np.where((o['kit']==255)&np.isin(o['part'],GUN),KITS.index('weapon'),o['kit']); o['tint']=np.concatenate(ti); o['mul']=np.concatenate(mul); return o
R=dict(at=4,facing=3,uv=5,part=0,part2=0,w2=3,paint=0,kit=0,kind=0,triangles=0,tint=3,mul=3)
def put(o,keys): return {k:rnd(o[k],R[k]) for k in keys}
FACE=[face(k) for k in range(len(man.d['faces']))]
def flat_tone(k):  # his own tone is laid by the game, a man at a time
    p,n,t=FACE[k]; tone=np.array(man.d['faces'][k]['tone']); return p,n,t/np.where((L['paints']==7)[:,None],tone,1)
FACE=[flat_tone(k) for k in range(len(FACE))]
def main():
    _,LV,_=pickle.load(open('sov_levels.pkl','rb')); g=json.load(open('gaits/soldier_SOV.gaits.json')); levels={}
    BASE=['at','facing','uv','part','part2','w2','paint','kit','kind','triangles']
    for lv in 'ABCD':
        head=[e for e in LV[lv] if e['name'] in('face','eyes')] if lv in 'AB' else []; body=[e for e in LV[lv] if not any(e is h for h in head)]; b=rows(body); q=put(b,BASE+(['tint'] if lv in 'CD' else []))
        if lv=='D': q.pop('uv'); q['mul']=rnd(b['mul'],3)
        if head:
            hs=[rows(head,k) for k in range(len(FACE))]; q['head']=dict(put(hs[0],['uv','part','part2','w2','paint','kind','triangles']),faces=[put(h,['at','facing','tint']) for h in hs])
        levels[lv]=q; print(lv,len(b['at']),len(b['triangles']),'head',len(hs[0]['at']) if head else 0)
    bar=[e for e in LV['A'] if e['name']=='barrel'][0]['p2']; mz=bar[bar[:,0]>bar[:,0].max()-.002].mean(0)
    d=dict(name='The Soviet rifleman dressed (our own design)',about='Made by Tools/battle_units/cloth_men (22 December 2026) from soldier_SOV.json: cloth dropped on his body, sewn boots, belt and kit, his own rifle, at four sizes. A: near, B: close, C: middle, D: far (no picture: mul is tone, bleach, dirt, roughness at each point). Points in metres, x forward, y right, z up; part, part2 and w2 as the soldier files; kit: which piece of kit a point is of (kits; 255 always worn); kind: 1 cloth and canvas (his own shade), 2 skin (his face\'s tone). Pictures beside it: T_Cloth_SOV_<level>_N (relief x, y; weave; open sky) and _M (tone; bleach; dirt; roughness); C\'s is C. clips: more gaits, laid on his file\'s own.',
      army='SOV',pictures=dict(A='T_Cloth_SOV_A',B='T_Cloth_SOV_B',C='T_Cloth_SOV_C'),muzzle=rnd(mz,4),kits=KITS,issue=ISSUE,new_paints={str(k):dict(name=n,rgb=c) for k,(n,c) in NEWP.items()},levels=levels,clips=g['clips'],pace=g['pace_add'],about_gaits=g['about_gaits'])
    os.makedirs(OUT,exist_ok=True); json.dump(d,open(f'{OUT}/soldier_SOV.json','w'),separators=(',',':'))
    from PIL import Image
    for s,k in(('sov','A'),('sov_b','B'),('sov_c','C')):
        for m in 'NM': Image.open(f'{s}_{m}.png').save(f'{OUT}/T_Cloth_SOV_{k}_{m}.png',compress_level=9)
main()
