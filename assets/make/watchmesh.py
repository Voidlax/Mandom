# ringo's watch. u = towards the crown, v = towards 60, h = out of the dial, metres
import numpy as np
BOTTOM,CASE,TOP,HAND=0,1,2,3
S=512.
DIAL=(176,176,170)
TILE=dict(centre=(362,2,508,118),side=(362,126,430,242),clasp=(440,126,508,242),gold=(6,368,196,506),
          rim=(206,368,250,506),dark=(260,368,300,436),red=(312,368,340,396),yellow=(348,368,376,396),
          hand=(384,368,500,396),glass=(262,448,298,504),brush=(312,410,500,504))

class Mesh:
    def __init__(self): self.p=[];self.n=[];self.t=[];self.w=[];self.f=[];self.k=0
    def add(self,p,n,t,f,w):
        p=np.asarray(p,float); n=np.asarray(n,float); n=n/np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-12)
        if not isinstance(w,np.ndarray): w=np.tile(np.eye(4)[w],(len(p),1))
        f=np.asarray(f,int)
        # turn every triangle the way its normals look
        fn=np.cross(p[f[:,1]]-p[f[:,0]],p[f[:,2]]-p[f[:,0]]); bad=(fn*n[f].sum(1)).sum(1)<0; f[bad]=f[bad][:,[0,2,1]]
        keep=np.linalg.norm(fn,axis=1)>1e-13
        self.p.append(p);self.n.append(n);self.t.append(np.asarray(t,float));self.w.append(w);self.f.append(f[keep]+self.k);self.k+=len(p)
    def out(self):
        p,n,t,w,f=[np.concatenate(x) for x in (self.p,self.n,self.t,self.w,self.f)]
        flip=lambda a:np.stack([a[:,0],-a[:,2],a[:,1]],1)
        return flip(p),flip(n),t,w,f

def tile(name,a,b):
    x0,y0,x1,y1=TILE[name]; return np.stack([x0+(x1-x0)*np.asarray(a),y0+(y1-y0)*np.asarray(b)],1)/S
def grid(a,b,off=0,wrap=False):
    f=[]
    for i in range(a if wrap else a-1):
        j=(i+1)%a
        for k in range(b-1):
            q=[i*b+k,j*b+k,j*b+k+1,i*b+k+1]; f+=[[q[0],q[1],q[2]],[q[0],q[2],q[3]]]
    return np.array(f)+off

def lathe(m,prof,seg,name,w,axis='h',at=(0,0,0),sign=1):
    # prof: runs of (r,h), a new run is a hard edge
    for run in prof:
        run=np.array(run,float); d=np.diff(run,axis=0); nr=np.stack([d[:,1],-d[:,0]],1); nr/=np.linalg.norm(nr,axis=1,keepdims=True)
        vn=np.zeros_like(run); vn[:-1]+=nr; vn[1:]+=nr
        a=np.linspace(0,2*np.pi,seg+1); P=[];N=[];T=[]
        L=np.r_[0,np.cumsum(np.linalg.norm(d,axis=1))]; L/=L[-1]
        for i,x in enumerate(a):
            c,s=np.cos(x),np.sin(x)
            for (r,h),(q,z),l in zip(run,vn,L):
                P.append((r*c,r*s,h)); N.append((q*c,q*s,z)); T.append((abs(((i/seg*4)%2)-1),l))
        P=np.array(P);N=np.array(N);T=np.array(T)
        if axis=='u': P=P[:,[2,0,1]];N=N[:,[2,0,1]]
        f=grid(seg+1,len(run))
        # outwards whatever way the profile runs
        m.add(P+np.array(at),N*sign,tile(name,T[:,0],T[:,1]),f,w)

def bar(m,frames,sec,secn,name,w,caps=True,uvs=None):
    # section (x,n) pushed along frames (centre, tangent, outward), scale per frame
    K=len(sec); P=[];N=[];T=[]
    sl=np.r_[0,np.cumsum(np.linalg.norm(np.diff(sec,axis=0),axis=1))]; x=sec[:,0]; xt=(x-x.min())/(x.max()-x.min())
    F=len(frames); W=[]
    for i,(c,t,o,s,b,ww) in enumerate(frames):
        for (a,q),(na,nq),xx in zip(sec,secn,xt):
            cx=sec[:,0].mean(); aa=cx+(a-cx)*s[0]; qq=q*s[1]
            P.append((aa,c[0]+o[0]*qq,c[1]+o[1]*qq)); N.append((na,o[0]*nq+t[0]*b,o[1]*nq+t[1]*b)); T.append((xx,i/(F-1) if uvs is None else uvs[i])); W.append(ww)
    P=np.array(P);N=np.array(N);T=np.array(T);W=np.array(W); f=grid(F,K)
    m.add(P,N,tile(name,T[:,0],T[:,1]),f,W)
    if caps:
        for e,sg in ((0,-1),(F-1,1)):
            q=P[e*K:(e+1)*K]; t=frames[e][1]; n=np.tile((0,t[0]*sg,t[1]*sg),(K,1))
            m.add(q,n,tile('dark',xt*.9+.05,np.full(K,.5)),[[0,i,i+1] for i in range(1,K-1)],W[e*K:(e+1)*K])

def section(x0,x1,h0,h1,r,k,round_=(True,True)):
    # closed outline, flat back, rounded shoulders
    pts=[];nor=[]
    def corner(cx,cy,a0,a1):
        for a in np.linspace(a0,a1,k): pts.append((cx+r*np.cos(a),cy+r*np.sin(a))); nor.append((np.cos(a),np.sin(a)))
    pts.append((x1,h0));nor.append((1,0))
    corner(x1-r,h1-r,0,np.pi/2); corner(x0+r,h1-r,np.pi/2,np.pi)
    pts.append((x0,h0));nor.append((-1,0)); pts.append((x0,h0));nor.append((0,-1)); pts.append((x1,h0));nor.append((0,-1))
    return np.array(pts),np.array(nor)

# bracelet line, angle from the dial round the wrist
A=np.radians([40,48,60,75,90,105,120,135,150,165,180,195,210,225,240,255,270,285,300,312,320])
R=np.array([.0322,.0333,.0347,.0353,.0356,.0356,.0350,.0337,.0318,.0307,.0304,.0307,.0318,.0337,.0350,.0356,.0356,.0353,.0347,.0333,.0322])
def spot(a):
    r=np.interp(a,A,R); return np.array([r*np.sin(a),r*np.cos(a)])
def line(n=4000):
    a=np.linspace(np.radians(47),np.radians(313),n); p=np.array([spot(x) for x in a])
    for _ in range(300): p[1:-1]=(p[:-2]+p[1:-1]*2+p[2:])/4 if False else p[1:-1]
    k=np.ones(301)/301; q=np.pad(p,((150,150),(0,0)),'edge'); 
    q[:150]=2*p[0]-p[150:0:-1]; q[-150:]=2*p[-1]-p[-2:-152:-1]
    p=np.stack([np.convolve(q[:,i],k,'valid') for i in (0,1)],1)
    s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))]; return p,s
PATH,LEN=line()
def frame(s):
    s=np.clip(s,0,LEN[-1]); p=np.array([np.interp(s,LEN,PATH[:,i]) for i in (0,1)]); e=2e-4
    a,b=[np.array([np.interp(np.clip(s+d,0,LEN[-1]),LEN,PATH[:,i]) for i in (0,1)]) for d in (-e,e)]
    t=(b-a)/np.linalg.norm(b-a); o=np.array([-t[1],t[0]]); 
    if o@p<0: o=-o
    return p,t,o
def weight(s):
    x=s/LEN[-1]; w=np.zeros(4); c=max(0,1-min(x,1-x)/.10); c=c*c*(3-2*c)
    top=np.clip((.60-x)/.20,0,1); top=top*top*(3-2*top); w[CASE]=c; w[TOP]=(1-c)*top; w[BOTTOM]=(1-c)*(1-top); return w

def bracelet(m,lod):
    n=15; pitch=LEN[-1]/n
    def width(s):
        x=min(s,LEN[-1]-s)/(LEN[-1]/2); return 1-.17*min(1,x*1.5)
    if lod>=2:   # one band
        st=np.linspace(0,LEN[-1],13 if lod==2 else 9)
        for x0,x1,h,nm in ((-.0108,-.0052,.0012,'side'),(-.0052,.0052,.0017,'centre'),(.0052,.0108,.0012,'side')):
            fr=[(*frame(s),(1,1),0,weight(s)) for s in st]
            sec=np.array([(x0,-.0012),(x0,h),(x1,h),(x1,-.0012)]); nor=np.array([(-.7,.7),(-.2,1),(.2,1),(.7,.7)])
            sec=np.vstack([sec,[(x1,-.0013),(x0,-.0013)]]); nor=np.vstack([nor,[(0,-1),(0,-1)]])
            bar(m,fr,sec,nor,nm,CASE,caps=False,uvs=[(i%2)*.8+.1 for i in range(len(st))])
        return
    k=4 if lod==0 else 2; g=.00022
    def link(s0,s1,x0,x1,h0,h1,nm,r):
        z=width((s0+s1)/2); sec,nor=section(x0*z,x1*z,h0,h1,r,k)
        s0+=g;s1-=g; b=.00045
        if lod==0: st=[(s0,(.94,.72),-1),(s0+b,(1,1),-.25),((s0+s1)/2,(1,1.05),0),(s1-b,(1,1),.25),(s1,(.94,.72),1)]; uv=[0,.06,.5,.94,1]
        else: st=[(s0,(1,.9),-.5),((s0+s1)/2,(1,1.05),0),(s1,(1,.9),.5)]; uv=[.02,.5,.98]
        bar(m,[(*frame(s),q,e,weight(s)) for s,q,e in st],sec,nor,nm,CASE,uvs=uv)
    mid=n//2
    for i in range(n):
        a,b=i*pitch,(i+1)*pitch
        if i==mid: continue
        for sg in (-1,1):
            x=sorted((sg*.0054,sg*.0108)); link(a,b,x[0],x[1],-.0014,.0012,'side',.0007)
    for i in range(n+1):
        a,b=max(0,(i-.5)*pitch),min(LEN[-1],(i+.5)*pitch)
        if i in (mid,mid+1): 
            a,b=(a,mid*pitch) if i==mid else ((mid+1)*pitch,b)
        link(a,b,-.0052,.0052,-.0013,.0017,'centre',.0008)
    link(mid*pitch-.0004,(mid+1)*pitch+.0004,-.0112,.0112,-.0015,.0021,'clasp',.0008)

def lugs(m,lod):
    k=4 if lod==0 else 2
    p0,t0,o0=frame(0)
    for sv,s0 in ((1,0),(-1,LEN[-1])):
        for x0,x1,nm,top in ((-.0110,-.0056,'gold',.0021),(.0056,.0110,'gold',.0021),(-.0052,.0052,'centre',.0013)):
            sec,nor=section(x0,x1,-.0022,top,.0009,k)
            q=np.array([[.0135,.0272],[.0180,.0268],[.0212,.0256],[p0[0]-t0[0]*.0002,p0[1]-t0[1]*.0002],[p0[0]+t0[0]*.0011,p0[1]+t0[1]*.0011]])
            if nm=='centre': q=q[:4]
            q[:,0]*=sv; fr=[]
            for i in range(len(q)):
                t=q[min(i+1,len(q)-1)]-q[max(i-1,0)]; t=t/np.linalg.norm(t); o=np.array([-t[1],t[0]])
                if o[1]<0: o=-o
                fr.append((q[i],t,o,(1,1 if i<len(q)-1 else .8),.6 if i==len(q)-1 else 0,np.eye(4)[CASE]))
            bar(m,fr,sec,nor,nm,CASE)

GLYPH={'0':['a','b','c','d','e','f'],'1':['b','c','k'],'3':['a','b','g','c','d'],'4':['f','g','b','c'],'5':['a','f','g','c','d'],'6':['a','f','g','e','c','d']}
def strokes(ch):
    # angular digits of the dial, box 1 wide 1.75 high
    w,h,t=.5,.875,.10; j=.12
    P=dict(a=[(-w+j,h),(w-j,h)],g=[(-w,0),(w,0)],d=[(-w+j,-h),(w-j,-h)],f=[(-w,h-j),(-w,0)],b=[(w,h-j),(w,0)],e=[(-w,0),(-w,-h+j)],c=[(w,0),(w,-h+j)],k=[(.12,h-.28),(w,h)])
    cut={'a':[((-w,h-j),(-w+j,h)),((w-j,h),(w,h-j))],'d':[((-w,-h+j),(-w+j,-h)),((w-j,-h),(w,-h+j))]}
    if ch=='0': return [P[x] for x in 'abcdef']+cut['a']+cut['d']
    if ch=='6': return [P['a'],P['f'],P['e'],P['d'],P['c'],[(-w,0),(w,0)]]+[cut['a'][0]]+cut['d']
    if ch=='5': return [P['a'],[(-w,h),(-w,.05)],[(-w,.05),(w-j,.05)],[(w-j,.05),(w,.05-j)],[(w,.05-j),(w,-h+j)],P['d'],cut['d'][1],[(-w,h),(-w+j,h)],[(w-j,h),(w,h)]]
    if ch=='3': return [P['a'],cut['a'][1],P['b'],[(-w*.5,0),(w,0)],P['c'],P['d'],cut['d'][1]]
    if ch=='4': return [[(.1,h),(-w,-.25)],[(-w,-.25),(w,-.25)],[(.2,.35),(.2,-h)]]
    return [[(.15,h),(.15,-h)],[(-.2,h-.3),(.15,h)]]
MARK=.835*.0165; NUM=.655*.0165
def numerals():
    # list of strokes (a,b,half width) in dial metres
    out=[]
    for text,ang in (('60',0),('15',90),('30',180),('45',270)):
        z=.00116; a=np.radians(ang); up=np.array([np.sin(a),np.cos(a)]); right=np.array([np.cos(a),-np.sin(a)])
        for i,ch in enumerate(text):
            for p,q in strokes(ch):
                f=lambda c:up*(NUM+c[1]*z)+right*((c[0]+(-.86 if i==0 else .86))*z)
                out.append((f(p),f(q),.00018))
    return out

def dial(m,lod):
    seg=(72,40,18,14)[lod]; a=np.linspace(0,2*np.pi,seg,endpoint=False); r=.0165; h=.0266
    P=np.r_[[(0,0,h)],np.stack([r*np.cos(a),r*np.sin(a),np.full(seg,h)],1)]
    uv=lambda q:np.stack([DIAL[0]+q[:,0]/r*DIAL[2],DIAL[1]-q[:,1]/r*DIAL[2]],1)/S
    m.add(P,np.tile((0,0,1),(len(P),1)),uv(P),[[0,i+1,(i+1)%seg+1] for i in range(seg)],CASE)
    if lod==0:
        for ang in np.radians(np.arange(0,360,30)):   # raised squares
            o=np.array([np.sin(ang),np.cos(ang)]);x=np.array([o[1],-o[0]]);s=.00055;x=x*1.35;c=o*MARK
            q=[c-x*s-o*s,c+x*s-o*s,c+x*s+o*s,c-x*s+o*s]; H=h+.00022
            m.add([(*p,H) for p in q],[(0,0,1)]*4,tile('yellow',[.3,.7,.7,.3],[.7,.7,.3,.3]),[[0,1,2],[0,2,3]],CASE)
            for i in range(4):
                p0,p1=q[i],q[(i+1)%4]; d=(p0+p1)/2-c
                m.add([(*p0,h),(*p1,h),(*p1,H),(*p0,H)],[(*d,0)]*4,tile('yellow',[.3,.7,.7,.3],[.9]*4),[[0,1,2],[0,2,3]],CASE)

def hand(m,lod):
    h=.0277; tip=.0133; k=(28,16,8,6)[lod]; W=HAND
    ro=.00135; ri=.00062
    if lod<2:
        lathe(m,[[(ro,h-.0010),(ro,h+.0001)],[(ro,h+.0001),(ro-.0002,h+.00032),(ri+.0001,h+.00032),(ri,h+.0001),(ri,h-.0003)]],k,'hand',W)
        lathe(m,[[(ri,h-.00015),(.00001,h-.00015)]],k,'dark',W)
    else: lathe(m,[[(ro,h),(.0003,h+.0003),(.00001,h+.0003)]],k,'hand',W)
    # blade: two slopes and a ridge
    L=[(ro*.8,.00030),(.0080,.00062),(tip,.00006)]
    for sg in (-1,1):
        P=[];N=[];T=[]
        for v,w in L:
            P+=[(0,v,h+.00026),(sg*w,v,h+.00006)]; N+=[(sg*.42,0,1)]*2; T+=[(v/tip,.5),(v/tip,.5+sg*.4)]
        T=np.array(T); m.add(P,N,tile('hand',T[:,0],T[:,1]),grid(3,2),W)
        if lod==0:
            Q=[];M=[]
            for v,w in L: Q+=[(sg*w,v,h+.00006),(sg*w,v,h-.00012)]; M+=[(sg,0,.2)]*2
            m.add(Q,M,tile('hand',T[:,0],np.full(6,.1)),grid(3,2),W)
    a,b,w=ro*.8,.0037,.00068   # square tail
    m.add([(-w,-a,h+.00022),(w,-a,h+.00022),(w,-b,h+.00022),(-w,-b,h+.00022)],[(0,0,1)]*4,tile('hand',[.1,.1,.3,.3],[.2,.8,.8,.2]),[[0,1,2],[0,2,3]],W)
    if lod==0:
        for p,q,n in (((-w,-a),(-w,-b),(-1,0)),((w,-a),(w,-b),(1,0)),((-w,-b),(w,-b),(0,-1))):
            m.add([(*p,h+.00022),(*q,h+.00022),(*q,h-.00012),(*p,h-.00012)],[(*n,0)]*4,tile('hand',[.1,.3,.3,.1],[.1]*4),[[0,1,2],[0,2,3]],W)

def case(m,lod):
    seg=(72,40,18,14)[lod]
    if lod<2:
        lathe(m,[[(.0165,.0263),(.01655,.0284)],[(.01655,.0284),(.0168,.02885),(.0174,.02905),(.0182,.0287),(.0190,.0277),(.01945,.0263)] if lod==0 else [(.01655,.0284),(.0172,.0290),(.0185,.0284),(.01945,.0263)]],seg,'gold',CASE,sign=-1)
        lathe(m,[[(.0193,.0261),(.0196,.0250),(.0196,.0212),(.0191,.0192),(.0178,.0172)] if lod==0 else [(.0193,.0261),(.0196,.0212),(.0178,.0172)],[(.0178,.0172),(.0160,.0158),(.00001,.0158)]],seg,'gold',CASE,sign=-1)
        if lod==0: lathe(m,[[(.01945,.0263),(.0192,.0262),(.0193,.0261)]],seg,'dark',CASE,sign=-1)
    else: lathe(m,[[(.0165,.0266),(.0168,.0288)],[(.0168,.0288),(.0182,.0287),(.0196,.0255),(.0191,.0192),(.0165,.0165)]],seg,'gold',CASE,sign=-1)

def crown(m,lod):
    at=(0,0,.0268); k=(16,10,6,5)[lod]
    if lod<2:
        r=.00115; x=.0190; run=[(r+.0003,x),(r+.0003,x+.0004)]
        th=[(r+(.00022 if i%2 else 0),x+.0004+i*.00026) for i in range(12 if lod==0 else 2)]
        lathe(m,[[(q,z) for q,z in run+th]],k,'gold',CASE,'u',at)
    x0,x1=.0220,.0262; R0,R1=.0029,.0036
    if lod>=2:
        lathe(m,[[(.0012,.0190),(.0012,x0)],[(.0012,x0),(R1,x0+.0003)],[(R1,x0+.0003),(R1,x1-.0004)],[(R1,x1-.0004),(R1*.8,x1),(.00001,x1)]] if lod==2 else [[(R1,x0-.002),(R1,x1),(.00001,x1)]],k,'gold',CASE,'u',at); return
    n=16; ang=[];rad=[]
    for i in range(n):
        for d,r in ((.0,R1),(.42,R1),(.56,R0),(.86,R0)) if lod==0 else ((.0,R1),(.5,R0)): ang.append((i+d)/n*2*np.pi); rad.append(r)
    ang=np.array(ang);rad=np.array(rad);K=len(ang); c=np.stack([np.cos(ang),np.sin(ang)],1)
    def ring(x,s): return np.c_[np.full(K,x),c*(rad*s)[:,None]]
    a,b=ring(x0+.0004,1),ring(x1-.0005,1); a2,b2=ring(x0,.86),ring(x1,.84)
    for i in range(K):
        j=(i+1)%K; e=(a[j]-a[i])[1:]; nn=np.array([0,e[1],-e[0]]); nn/=np.linalg.norm(nn); g=float(rad[i]+rad[j]<2*R1-1e-5)
        nm='brush' if g else 'gold'; tt=tile(nm,[.1,.2,.2,.1],[.1,.1,.9,.9])
        m.add([a[i],a[j],b[j],b[i]],[nn]*4,tt,[[0,1,2],[0,2,3]],CASE)
        m.add([b[i],b[j],b2[j],b2[i]],[nn+[.9,0,0]]*4,tt,[[0,1,2],[0,2,3]],CASE)
        if lod==0: m.add([a[i],a[j],a2[j],a2[i]],[nn-[.9,0,0]]*4,tt,[[0,1,2],[0,2,3]],CASE)
    for q,sg in ((b2,1),(a2,-1)):
        m.add(np.r_[[(q[0,0],0,0)],q],[(sg,0,0)]*(K+1),tile('gold',np.r_[.5,.5+c[:,0]*.4],np.r_[.5,.5+c[:,1]*.4]),[[0,i+1,(i+1)%K+1] for i in range(K)],CASE)
    # move along the crown height
    for i in range(len(m.p)-(K*(3 if lod==0 else 2)+2),len(m.p)): m.p[i]=m.p[i]+np.array(at)

def ink(m,lod):
    # numbers and triangle as real faces, the picture alone is too soft up close
    H=.0266+.00012
    for a,b,w in numerals():
        a,b=np.array(a),np.array(b); t=(b-a)/np.linalg.norm(b-a); o=np.array([-t[1],t[0]])*w; a=a-t*w*.45; b=b+t*w*.45
        m.add([(*(a-o),H),(*(b-o),H),(*(b+o),H),(*(a+o),H)],[(0,0,1)]*4,tile('red',[.3,.7,.7,.3],[.3,.3,.7,.7]),[[0,1,2],[0,2,3]],CASE)
    m.add([(-.0008,.01605,H),(0,.01475,H),(.0008,.01605,H)],[(0,0,1)]*3,tile('yellow',[.3,.5,.7],[.3,.7,.3]),[[0,1,2]],CASE)
UP=.0044
def raised(m):
    # taller case, or arm hair comes through the glass
    for q in m.p: q[:,2]+=UP*np.clip((q[:,2]-.0172)/.0050,0,1)
def metal(lod):
    m=Mesh(); case(m,lod); dial(m,lod); hand(m,lod)
    if lod<2: ink(m,lod)
    raised(m); crown(m,lod)
    lugs(m,min(lod,1)) if lod<3 else None; bracelet(m,lod); return m.out()
def glass(lod):
    m=Mesh(); seg=(48,24)[lod]; r=[(.01658,.0284),(.0150,.02885),(.0090,.0293),(.00001,.0295)]
    if lod: r=[r[0],r[2],r[3]]
    lathe(m,[r],seg,'glass',CASE); raised(m); return m.out()
if __name__=='__main__':
    print('start',frame(0))
    for l in range(4): x=metal(l); print(l,len(x[0]),len(x[4]),x[0].min(0).round(4),x[0].max(0).round(4))
    for l in range(2): x=glass(l); print('glass',l,len(x[0]),len(x[4]))
