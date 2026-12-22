from garment import *
import pickle,os
def together(jobs):
    """each piece in a process of its own"""
    ids={}
    for k,f in jobs.items():
        if os.fork()==0:
            try: pickle.dump(f(),open(f'/tmp/piece_{k}.pkl','wb')); os._exit(0)
            except BaseException: import traceback; traceback.print_exc(); os._exit(1)
    for _ in jobs:
        if os.wait()[1]: raise SystemExit('a piece failed')
    return {k:pickle.load(open(f'/tmp/piece_{k}.pkl','rb')) for k in jobs}
def build(cell=.009,steps=160,only=None,out=None):
    T=Tailor('SOV'); H=T.H; GX=mean_pose(T.man); f=T.f
    BELT=(1.028,1.082); HEM=.775; NECK=1.505; BT=.452
    S=T.shell; pc=T.L['paints'][S]; legs=S[np.isin(pc,(1,2)).all(1)&(pc.max(1)>0)]; print('shell paints',np.unique(pc)); tt=T.L['triangles']; kt=tt[2793:]; kp=T.L['paints'][kt][:,0]; kb=T.L['part'][kt]; wp={T.man.names.index(x) for x in('weapon','bolt','bipod','head')}
    kit=kt[np.isin(kp,(4,6,13,8,9,12))&~np.isin(kb,list(wp)).any(1)]
    def near_paint(p): return T.paint_of[f.tree.query(p,workers=4)[1]]
    def armness(p):
        a=np.zeros(len(p)); u=np.zeros(len(p))
        for sd,sg in(('l',-1),('r',1)):
            on=p[:,1]*sg>0; k=st(.15,.22,p[:,1]*sg+ (p[:,2]-1.35)*.25); a=np.where(on,k,a); u=np.where(on,T.arm(p,sd),u)
        return a,u
    # how far the cloth stands off his body, by place
    def off_tunic(p):
        a,u=armness(p); z=p[:,2]
        body=.004+.006*st(1.46,1.36,z)+.012*st(1.30,1.16,z)*st(BELT[1]+.005,BELT[1]+.05,z)
        body=np.where(z<BELT[1]+.05,np.where(z>BELT[0]-.004,.001+(body-.001)*st(BELT[1]+.004,BELT[1]+.05,z),.001+.018*st(BELT[0]-.002,HEM+.02,z)),body)
        sl=.005+.010*st(.15,.7,u)+.005*st(.8,1.2,u)-.017*st(1.70,1.92,u)
        return body*(1-a)+sl*a
    def keep_tunic(p):
        a,u=armness(p); return ((near_paint(p)==0)|(p[:,2]<.80))&(p[:,2]>HEM-.02)&(u<1.99)
    def wrist(p): a,u=armness(p); return np.where(a>.5,(1.872-u)*.25,.05)
    def neck(p): return np.where(np.abs(p[:,1])<.14,np.maximum(NECK-.10*(p[:,0]-.01)-p[:,2],np.hypot(p[:,0]-.012,p[:,1]*1.0)-.075)*1.,.05)
    def gap_t(p): return np.where((p[:,2]<BELT[0]-.03)&(armness(p)[0]<.5),-1.,.0025)
    def gap_l(p): return np.full(len(p),.0025)
    def do_tunic():
        out={}
        ft=Field(T.L['points'],S[(pc==0).all(1)],T.L['facings'],cell=.006,near=.07,lo=f.lo,hi=f.hi); far=np.abs(ft.d)>=.0699; ft.d[far]=np.where(f.d[far]<0,-.07,.07)
        p,t=T.cut(off_tunic,keep_tunic,cell,field=ft,clips=(lambda p:p[:,2]-HEM,wrist,neck))
        # the skirt hangs round him as one cone, not into the hollow between his legs
        from scipy.spatial import ConvexHull
        sp=T.L['points'][np.unique(S[(pc==0).all(1)])]; sp=sp[(sp[:,2]<BELT[1]+.02)&(np.abs(sp[:,1])<.30)]; zs=np.linspace(HEM,BELT[0],9); th=np.linspace(-np.pi,np.pi,121); R=[]; cx=.02
        for z in zs:
            q=sp[np.abs(sp[:,2]-z)<.04][:,:2]-[cx,0]; h=q[ConvexHull(q).vertices]; d=np.stack([np.cos(th),np.sin(th)],1); e=np.roll(h,-1,0)-h; nn=np.stack([e[:,1],-e[:,0]],1); nn/=np.linalg.norm(nn,axis=1,keepdims=True); o=(h*nn).sum(1); k=d@nn.T; R.append(np.where(k>1e-3,o/np.maximum(k,1e-3),9).min(1))
        R=np.array(R); R=np.maximum.accumulate(R[::-1],0)[::-1]
        from scipy.interpolate import RegularGridInterpolator as RG; rf=RG((zs,th),R,bounds_error=False,fill_value=None)
        # below the belt the cut is thrown away and the skirt swept down ring by ring, so it has no holes
        z0=BELT[0]-.010; p,t=compact(*clip(p,t,lambda q:np.where(armness(q)[0]<.5,q[:,2]-z0,.05))); t=biggest(p,t); p,t=compact(p,t); lp=[l for l in loops(t) if abs(p[l][:,2].mean()-z0)<.004 and len(l)>40][0]; lp=np.array(lp)
        v=p[lp][:,:2]-[cx,0]; an=np.unwrap(np.arctan2(v[:,1],v[:,0])); r0=np.hypot(*v.T); n=len(lp); dz=cell*.95; K=int(round((z0-HEM)/dz)); ev=an[0]+np.sign(an[-1]-an[0])*np.arange(n)/n*2*np.pi; ev+=np.mean(an-ev); rows=[lp]; P=[p]; k0=len(p); f3=[]
        for k in range(1,K+1):
            z=z0-(z0-HEM)*k/K; m=st(0,12,float(k)); g=an*(1-m)+ev*m; w=(np.angle(np.exp(1j*g))); w=rf(np.stack([np.full(n,z),w],1))+.004+.016*st(BELT[0],HEM,z); r=r0+(w-r0)*st(BELT[0]+.002,BELT[0]-.05,z); P.append(np.stack([cx+r*np.cos(g),r*np.sin(g),np.full(n,z)],1)); rows.append(np.arange(n)+k0); k0+=n
        for a,b in zip(rows[:-1],rows[1:]):
            for i in range(n): j=(i+1)%n; f3+=([(a[j],a[i],b[i]),(a[j],b[i],b[j])] if (i%2) else [(a[j],a[i],b[j]),(a[i],b[i],b[j])])
        p=np.vstack(P); t=np.vstack([t,np.array(f3)]); print('skirt',n,'round',K,'down; open edges',[len(l) for l in loops(t)])
        belt=(p[:,2]<BELT[1])&(p[:,2]>BELT[0])&(np.abs(p[:,1])<.21)
        def pin_tunic(p):
            a,u=armness(p); z=p[:,2]
            return np.maximum.reduce([np.where((z>BELT[0])&(z<BELT[1])&(a<.5),1.,0),st(1.80,1.86,u)*(a>.5),st(1.475,1.495,z)*(a<.6)*st(.16,.13,np.abs(p[:,1])),.012*(z<BELT[0]-.02)*(a<.5)])
        def grow_tunic(p,A,B):
            e=B-A; m=(A+B)/2; a,u=armness(m); z=m[:,2]
            ax=np.zeros_like(m)
            for sd,sg in(('l',-1),('r',1)):
                on=m[:,1]*sg>0; up=H['lowerarm_'+sd]-H['upperarm_'+sd]; lo=H['hand_'+sd]-H['lowerarm_'+sd]
                k=st(.85,1.15,u)[:,None]; d=(1-k)*up/np.linalg.norm(up)+k*lo/np.linalg.norm(lo); ax[on]=d[on]
            ax=np.where(a[:,None]>.5,ax,np.array([0,0,1.])); ax/=np.linalg.norm(ax,axis=1,keepdims=True)
            along=np.where(a>.5,1.10+.10*st(.5,1.1,u),np.where(z>BELT[1],1.07,1.02)); across=np.where(a>.5,1.03,np.where(z>BELT[1],1.03,1.05))
            q=(e*ax).sum(1,keepdims=True)*ax; return q*along[:,None]+(e-q)*across[:,None]
        r,x,W,g=T.sew(p,t,GX,pin_tunic,grow_tunic,gap_t,steps=steps,log='tunic',body=S[(pc==0).any(1)],kit=kit,wsmooth=(lambda p:(p[:,2]<BELT[0]+.01)&(armness(p)[0]<.5),80))
        out['tunic']=(p,t,r,x,W)
        return out['tunic']
    def do_trousers():
        out={}
        # breeches: full at the thigh, gathered into the boots
        BT=.452
        def off_tr(p):
            z=p[:,2]; return .004-.016*st(.765,.785,z)+.014*st(.735,.64,z)-.004*st(.60,.50,z)+.010*st(.56,.50,z)-.022*st(.485,.452,z)
        def keep_tr(p): return (p[:,2]<HEM+.06)&(p[:,2]>BT-.025)
        # (the shell has no trousers under the skirt: they start at its hem)
        q,s2=T.cut(off_tr,keep_tr,cell,(lambda p:HEM+.035-p[:,2],lambda p:p[:,2]-BT+.006))
        def pin_tr(p): return np.maximum(st(HEM+.012,HEM+.026,p[:,2]),st(BT+.012,BT+.002,p[:,2]))
        def grow_tr(p,A,B):
            e=B-A; z=((A+B)/2)[:,2]; al=1.05+.17*st(.60,.50,z); return e*np.stack([np.full(len(e),1.05)]*2+[al],1)
        r2,x2,W2,g2=T.sew(q,s2,GX,pin_tr,grow_tr,gap_l,steps=steps,log='breeches',body=legs,wsmooth=(lambda p:p[:,2]>.70,40))
        out['trousers']=(q,s2,r2,x2,W2)
        return out['trousers']
    def do_boots():
        out={}
        # boots: stiffer, creased at the ankle
        def off_b(p): return np.full(len(p),.001)+.006*st(.17,.30,p[:,2])
        def keep_b(p): return (p[:,2]<BT+.02)&(p[:,2]>.02)
        bt=S[(pc==2).all(1)]; bf=Field(T.L['points'],bt,T.L['facings'],cell=.006,near=.07,pad=.05)
        b,t3=T.cut(off_b,keep_b,cell*.8,field=bf,clips=(lambda p:BT+.004-p[:,2],lambda p:p[:,2]-.024))
        def pin_b(p): return np.maximum(st(.105,.075,p[:,2]),st(BT-.03,BT-.012,p[:,2]))
        def grow_b(p,A,B):
            e=B-A; z=((A+B)/2)[:,2]; al=1.02+.12*st(.26,.18,z)*st(.08,.11,z); return e*np.stack([np.full(len(e),1.01)]*2+[al],1)
        r3,x3,W3,g3=T.sew(b,t3,GX,pin_b,grow_b,gap_l,steps=steps,cb=1e-8,log='boots',wob=.001,body=legs)
        out['boots']=(b,t3,r3,x3,W3)
        return out['boots']
    jobs={"tunic":do_tunic,"trousers":do_trousers,"boots":do_boots}
    if only: out=together({k:jobs[k] for k in only}); out.update({k:pickle.load(open(f'/tmp/piece_{k}.pkl','rb')) for k in jobs if k not in only})
    else: out=together(jobs)
    # the breeches' tops stay under the skirt
    import trimesh
    (tp,tt2,tr,tx,tW)=out['tunic']; (q,s2,r2,x2,W2)=out['trousers']; r2=r2.copy()
    for _ in range(3):
        M=trimesh.Trimesh(tr,tt2,process=False); n=vert_n(r2,s2); up=r2[:,2]>HEM-.045; o=r2+n*.02; h,ry,_f=M.ray.intersects_location(o[up],-n[up],multiple_hits=False); i=np.where(up)[0][ry]; dd=((o[i]-h)*n[i]).sum(1); w=dd<.055; mv=np.zeros(len(r2)); mv[i[w]]=np.minimum(0,-(.02-dd[w])*-1-.004) if False else np.minimum(0,(.02-dd[w])-.004)
        mv=np.minimum(mv,smooth_on(s2,len(r2),mv,3)); r2+=n*mv[:,None]
    out['trousers']=(q,s2,r2,x2,W2)
    return T,GX,out
if __name__=='__main__':
    T,GX,o=build(float(sys.argv[1]) if len(sys.argv)>1 else .009,only=sys.argv[2].split(',') if len(sys.argv)>2 else None); pickle.dump((GX,o),open('sov_sim.pkl','wb'))
