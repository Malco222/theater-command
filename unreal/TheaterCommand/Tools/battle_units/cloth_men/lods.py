import squad,pickle; from squad import *
GX_,LV,Wo_=pickle.load(open('sov_levels.pkl','rb')); STEM=dict(A='sov',B='sov_b',C='sov_c',D='sov_c')
def man_at(level,m):
    """one man at one level of detail"""
    GX=bent(m['clip'],m['t'],m.get('post',())); h,b=m.get('high',1.),m.get('wide',1.); Rz=rot('z',m['turn']); S=np.diag([h*b,h*b,h]); hide=set(sum((GEAR[k] for k in GEAR if k not in m['gear']),())); fp,fn,ft=face(m.get('face',0)); ms=[]; tone=m.get('tone',1.)
    base=np.array([BP.get(int(p),BP[0]) for p in L['paints']])*ft; c=paints('SOV',man); c['piping']=np.array([.42,.10,.17]); c['star']=np.array([.62,.08,.07])
    for e in LV[level]:
        if e['name'] in hide: continue
        p,n=e['p2'],e['n2']
        if e['d'] is None: ids=e['old']['ids'][e['v']]; p,n,col=fp[ids],fn[ids],base[ids]
        elif e['d'].get('ids') is not None: tri=e['d']['ids'][e['d']['t'][e['T']]]; w=e['B']; near=tri[np.arange(len(tri)),w.argmax(1)][e['v']]; p=p+np.einsum('nk,nkj->nj',w,(fp-L['points'])[tri])[e['v']]; col=base[near]
        else: col=np.tile(c[e['d']['paint']],(len(p),1))
        if e['kind'] in('cloth','board','wool','canvas') and e['name'] not in('pipe_l','pipe_r'): col=col*tone
        W=e['w2']; p,n=posed(man,p,W,GX),turned(p,n,W,GX); p=p@(Rz@S).T+m['at']; n=n@(Rz@np.linalg.inv(S)).T; n/=np.linalg.norm(n,axis=1,keepdims=True); s=STEM[level]
        if level=='D': mu=e['mul']; g=mu[:,1:2]*m.get('bleach',.5); gr=col.mean(1,keepdims=True); col=np.clip(((col*(1-g)+((col*.55+gr*.45)*1.35+.022)*g)*(1-mu[:,2:3]*m.get('dirt',.75))+np.array([.33,.29,.22])*mu[:,2:3]*m.get('dirt',.75))*(2*mu[:,:1])**2,0,1); ms.append(mesh(p,e['t2'],n,col,order=[0,2,1])); continue
        ms.append(mesh(p,e['t2'],n,np.clip(col,0,1),e['uv'],order=[0,2,1],mk=f'/{s}_M.png',nmap=f'/{s}_N.png',patch=patch(bleach=m.get('bleach',.5),dirt=m.get('dirt',.75),wa=.55 if level=='A' else 0.)))
    return ms
if __name__=='__main__':
    ms=[]
    for i,lv in enumerate('ABCD'):
        for j,k in enumerate((0,1)): ms+=man_at(lv,dict(SQUAD[k],at=[j*1.5,1.65-i*1.1,0],turn=180 if j else 0))
    view('l1.json',ms+field(near=300),[-4.6,0,1.7],[0,0,.98],fov=42,w=1500,h=760,sun_from=[-.5,-.8,.7],shadowSpan=8,sky='#aab3b6')
    view('l2.json',ms+field(near=300),[-60,0,4],[0,0,.9],fov=11,w=750,h=400,sun_from=[-.5,-.8,.7],shadowSpan=8,sky='#aab3b6')
