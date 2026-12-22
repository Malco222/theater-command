"""Seams, stitches, patches, creases and weave as small heights (metres) and tones, read off the cut of each piece (its shape before it was worn)"""
import numpy as np
from numba import njit,prange
@njit(parallel=True,cache=True,fastmath=True)
def vn(p,s,seed,G):
    n=len(p); o=np.empty(n,np.float32); M=G.shape[0]
    for i in prange(n):
        x=p[i,0]/s+seed*3.17;y=p[i,1]/s+seed*7.31;z=p[i,2]/s+seed*5.77; a=np.floor(x);b=np.floor(y);c=np.floor(z); u=x-a;v=y-b;w=z-c; u=u*u*(3-2*u);v=v*v*(3-2*v);w=w*w*(3-2*w); a=int(a)%M;b=int(b)%M;c=int(c)%M; A=(a+1)%M;B=(b+1)%M;C=(c+1)%M
        o[i]=((G[a,b,c]*(1-u)+G[A,b,c]*u)*(1-v)+(G[a,B,c]*(1-u)+G[A,B,c]*u)*v)*(1-w)+((G[a,b,C]*(1-u)+G[A,b,C]*u)*(1-v)+(G[a,B,C]*(1-u)+G[A,B,C]*u)*v)*w
    return o
_G=np.random.default_rng(5).uniform(-1,1,(64,64,64)).astype('f4')
def noise(p,s,seed=0): return vn(np.ascontiguousarray(p,dtype='f8'),s,seed,_G)
def fbm(p,s,o=3,seed=0): return sum(noise(p,s/2**k,seed+k)*.5**k for k in range(o))
def st(a,b,x): t=np.clip((x-a)/(b-a),0,1); return t*t*(3-2*t)
def groove(d,w): return -np.exp(-(d/w)**2)
def stitch(d,along,w=.0011,pitch=.0045): return .00030*np.exp(-(d/w)**2)*(np.abs(((along/pitch)%1)-.5)<.33)-.00022*np.exp(-(d/(2.2*w))**2)
def crumple(p,s=.030,seed=1):
    """the small sharp creases cotton keeps"""
    q=p+.35*s*np.stack([noise(p,s*1.6,seed+20),noise(p,s*1.6,seed+21),noise(p,s*1.6,seed+22)],1); a=1-np.abs(noise(q,s,seed))*2.2; b=1-np.abs(noise(q,s*.55,seed+3))*2.2; return np.clip(a,0,1)**2.2+.5*np.clip(b,0,1)**2.2
def tunic(p,man):
    """(height, tone, how shiny is rough, weave) for the blouse: p in the cut"""
    H=man.head; x,y,z=p.T; h=np.zeros(len(p)); c=np.ones(len(p)); ay=np.abs(y)
    sh=H[man.names.index('upperarm_l')]; el=H[man.names.index('lowerarm_l')]; wr=H[man.names.index('hand_l')]; m=p*[1,np.sign(sh[1]),1]*np.where(y[:,None]>0,[1.,1,1],[1.,-1,1]); a=wr-sh; L=np.linalg.norm(a); a/=L; s=(m-sh)@a; arm=s>.0; r=np.linalg.norm(m-sh-s[:,None]*a,axis=1)
    pk=.0011*(noise(p*[1,1,1],.012,4)+.4*noise(p,.006,5))
    # armhole, side and shoulder seams, each with its pucker
    for d,al,on in((s-.035+.03*st(-.12,.1,z-sh[2]),z+x,(ay>.12)&(z>1.24)),(x+.012,z,(ay>.1)&(s<.03)),(m[:,2]-(sh[2]+.0)-.0+.0*x+1e3*(s<0),s,arm&(m[:,2]<sh[2])&False)):
        g=np.where(on,np.exp(-(d/.013)**2),0); h+=np.where(on,.0009*groove(d,.0016)+stitch(d-.0052,al),0)+g*pk; c*=1-.16*np.where(on,np.exp(-(d/.0022)**2),0)
    # sleeve's under seam and the cuff: a band with pleats running up from it
    fa=wr-el; cu=(1.872-1-((m-el)@fa)/(fa@fa))*np.linalg.norm(fa); on=arm; band=st(.0,.0015,.056-cu)*on; h+=.0012*band+np.where(on,stitch(cu-.0535,r*0+np.arctan2(m[:,0]-sh[0],m[:,2]-sh[2])*.045)+stitch(cu-.004,np.arctan2(m[:,0]-sh[0],m[:,2]-sh[2])*.045),0); c*=1-.18*np.where(on,np.exp(-((cu-.0567)/.0016)**2),0)
    th=np.arctan2(m[:,0]-sh[0]-s*a[0],m[:,2]-sh[2]-s*a[2]); h+=np.where(on,.0016*np.exp(-np.clip(cu-.056,0,1)/.03)*(cu>.056)*np.cos(th*16+2*noise(p,.05,7)),0)
    # elbow patches
    e=(el-sh)@a; ea=np.hypot((s-e)/.085,(np.angle(np.exp(1j*(th-np.pi*1.0))))/1.0); q=st(1.0,.985,ea)*on*(m[:,0]<sh[0]+.02); h+=.0009*q; 
    # the front opening: a band to mid chest, stitched round and crossed at its foot
    f=(x>.02)&(z>1.285); w=.0205; b=st(w+.0008,w-.0008,ay)*st(1.288,1.2905,z)*f; h+=.0015*b+np.where(f,stitch(ay-w+.0035,z)+groove(np.abs(y-.0185),.0012)*.0009*(z>1.31),0); c*=1-.20*np.where(f,np.exp(-((ay-w-.0008)/.0013)**2)*(z>1.287),0)
    h+=np.where(f&(ay<w),stitch(z-1.293,y)+stitch(z-1.314,y)+stitch(np.abs((z-1.3035)-y*.55),y)+stitch(np.abs((z-1.3035)+y*.55),y),0)
    # hem
    h+=np.where(z<.86,stitch(z-.797-.0,np.arctan2(y,x)*.17)+.0007*st(.7985,.797,z),0)
    # yoke seam across the back and chest gathers
    bk=(x<-.02)&(ay<.17); d=z-1.405-.012*np.cos(y*9); h+=np.where(bk,.0008*groove(d,.0015)+stitch(d+.005,y),0); c*=1-.12*np.where(bk,np.exp(-(d/.002)**2),0)
    cr=crumple(p,.034,1); h+=.00085*cr*(.55+.45*noise(p,.13,9)); c*=1+.05*noise(p,.09,11)+.045*noise(p,.02,12)+.03*(cr-.3)
    return h,c,np.full(len(p),.93),np.ones(len(p))
def trousers(p,man):
    H=man.head; x,y,z=p.T; h=np.zeros(len(p)); c=np.ones(len(p)); s=np.sign(y); hip=H[man.names.index('thigh_r')]; kn=H[man.names.index('calf_r')]; an=H[man.names.index('foot_r')]
    f=np.clip((z-kn[2])/(hip[2]-kn[2]),0,1); cy=np.abs(kn[1])*(1-f)+np.abs(hip[1])*f; cx=kn[0]*(1-f)+hip[0]*f; u=np.abs(y)-cy; v=x-cx; th=np.arctan2(u,v)   # 0 front, +90 outer, -90 inner
    r=np.hypot(u,v); 
    for a in(np.pi/2,-np.pi/2):
        d=np.angle(np.exp(1j*(th-a)))*r; g=np.exp(-(d/.012)**2); h+=.0010*groove(d,.0016)+stitch(d-.005,z)+g*.0010*noise(p,.012,4); c*=1-.17*np.exp(-(d/.0022)**2)
    # knee patch: five sided, sewn on
    d=th*r; w=.062*(1-.0*z); top=kn[2]+.135-np.abs(d)*.55; bot=kn[2]-.10; q=np.minimum(np.minimum(w-np.abs(d),top-z),z-bot); on=v>-.01; h+=np.where(on,.0013*st(-.0008,.0012,q)+stitch(q-.0042,z+d),0); c*=1-.15*np.where(on,np.exp(-((q+.0006)/.0014)**2),0); c*=1-.05*np.where(on,st(0,.01,q),0)
    cr=crumple(p,.036,31); h+=.0009*cr*(.55+.45*noise(p,.14,39)); c*=1+.05*noise(p,.1,41)+.045*noise(p,.02,42)+.03*(cr-.3)
    return h,c,np.full(len(p),.94),np.ones(len(p))
def boots(p,man):
    H=man.head; x,y,z=p.T; an=H[man.names.index('foot_r')]; s=np.abs(y)-np.abs(an[1]); v=x-an[0]; c=np.ones(len(p)); h=np.zeros(len(p)); sh=st(.135,.165,z)
    peb=noise(p,.0032,2)+.6*noise(p,.0019,3); h+=.00016*peb*sh+.00006*peb*(1-sh)
    d=np.where(v<-.0,s,1); h+=np.where(z>.05,.0010*np.exp(-(d/.006)**2)-.0009*np.exp(-((np.abs(d)-.0085)/.0014)**2),0)*(v<0)          # back stay
    q=z-(.150-.055*st(-.02,.10,v)+.00*s); h+=.0011*st(.0008,-.0008,q)+stitch(q+.004,v+s); c*=1-.25*np.exp(-(q/.0016)**2)                 # vamp laid over the shaft
    h+=.0013*st(.0012,-.0004,z-.044)*0; cr=crumple(p*[1,1,1.5],.022,51); h+=.0005*cr*st(.24,.14,z); 
    c*=1+.10*noise(p,.03,52)+.10*(cr-.25)*st(.26,.14,z); r=.62+.16*sh+.10*noise(p,.03,53)-.10*cr*st(.24,.14,z); return h,c,np.clip(r,.4,.95),np.zeros(len(p))
def canvas(p,man,n):
    h=.0005*crumple(p,.03,61)+.0004*noise(p,.012,62); return h,1+.07*noise(p,.03,63)+.05*noise(p,.008,64),np.full(len(p),.92),np.full(len(p),.9)
def wool(p,man,n): 
    q=fbm(p,.004,2,71); return .00035*q+.0013*crumple(p,.05,72),1+.10*fbm(p,.02,3,73)+.07*q,np.full(len(p),.98),np.full(len(p),.55)
def wood(p,man,n):
    g=noise(p*[.09,1,1],.0024,81)+.6*noise(p*[.05,1,1],.0045,82); b=noise(p*[.12,1,1],.02,83); w=st(.35,.8,fbm(p,.05,2,85)); return .00007*g,1+.17*g*.6+.13*b+.10*w,.55+.10*g+.12*w,np.zeros(len(p))
def steel(p,man,n):
    b=fbm(p,.012,3,91); return .00004*noise(p,.0025,92),1+.12*b,.42+.13*b,np.zeros(len(p))
def leather(p,man,n):
    q=noise(p,.0035,95)+.5*noise(p,.002,96); cr=crumple(p,.018,97); return .00012*q+.00022*cr,1+.12*fbm(p,.02,2,98)+.12*(cr-.3),.60+.12*noise(p,.02,99),np.zeros(len(p))
def helmet(p,man,n):
    q=noise(p,.0022,101); d=np.clip(noise(p,.045,102)-.45,0,1); z=p[:,2]; rim=st(z.min()+.035,z.min()+.004,z); sc=st(.70,.80,noise(p,.007,103)+.5*noise(p,.0028,104)+.42*rim-.10); return .00005*q-.0018*d-.00010*sc,1+.10*fbm(p,.04,3,105)-.30*sc,.66+.10*fbm(p,.03,2,106)-.12*sc,np.zeros(len(p))
def skin(p,man,n):
    x,y,z=p.T; h=.00010*noise(p,.0016,111)+.00008*noise(p,.0009,112); c=1+.05*fbm(p,.012,2,113); return h,c,.60+.08*noise(p,.01,114),np.zeros(len(p))
def detail(kind,name,p,n,man):
    if name in('tunic','trousers','boots'): return globals()[name](p,man)
    if name=='collar':
        h,c,r,w=canvas(p,man,n); return h*.6,c,r,np.ones(len(p))
    if name.startswith('board'): h,c,r,w=canvas(p,man,n); return h*.3,c,r,w
    return dict(canvas=canvas,wool=wool,felt=wool,wood=wood,steel=steel,leather=leather,sole=leather,helmet=helmet,skin=skin,face=skin,kirza=leather,cloth=canvas,board=canvas).get(kind,canvas)(p,man,n)

# ---- what the war leaves on him
def wear(kind,name,p,n,ao,cav):
    """(bleach, dirt) a place: how far sun and rubbing have paled him, and how much soil lies on him"""
    x,y,z=p.T; up=np.clip(n[:,2],0,1); a=fbm(p,.10,3,201); b=fbm(p,.028,3,202); c=noise(p,.007,203); b=b*(.55 if kind=='kirza' else 1.); f=np.zeros(len(p)); mu=np.zeros(len(p))
    if kind in('cloth','board','canvas','felt','wool'): f=np.clip(.40+.55*up*st(1.15,1.45,z)+.22*a+.9*(cav-.82),0,1)
    if kind in('kirza','leather'): f=np.clip(.10+.5*st(.80,.97,cav)*(.6+b),0,1)*.6
    if kind=='wood': f=np.clip(.1+.5*b,0,1)*.5
    if kind=='steel': f=np.clip(.15+.7*b,0,1)*.5
    if kind=='helmet': f=np.clip(.25+.5*up+.3*b,0,1)
    if kind not in('face','flat','skin'):
        knee=np.exp(-((z-.50)/.075)**2)*st(-.0,.08,x)*.62; seat=np.exp(-((z-.86)/.10)**2)*st(.02,-.10,x)*.30
        low=st(.40,.0,z)*.95+st(.80,.30,z)*.22; mu=(low+(knee+seat)*(name=='trousers')+.13)*(.80+.9*b+.35*a+.25*c)*(st(.97,.6,cav)*.5+.65)
        if kind in('wood','steel'): mu=np.clip(.07+.10*b+.25*st(.95,.7,cav),0,.4)
        if kind=='helmet': mu=.13+.16*up*(.6+b)+.10*c
    if kind=='skin': mu=np.clip(.16+.2*b+.4*st(.95,.7,cav),0,.5)
    if kind=='face': mu=np.clip(.05+.10*b+.18*st(.9,.6,cav),0,.3)
    return np.clip(f,0,1),np.clip(mu,0,.95)
