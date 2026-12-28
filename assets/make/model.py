import bpy,bmesh,math,numpy as np,sys
from mathutils import Vector as V,Matrix
bpy.ops.wm.read_factory_settings(use_empty=True)
# materials: 0 head 1 cord 2 gold 3 bead 4 plate 5 tube 6 watch gold 7 dial 8 dial marks 9 neck
objs=[]
def obj(bm,mat,part,smooth=35):
    me=bpy.data.meshes.new('m'); bmesh.ops.recalc_face_normals(bm,faces=bm.faces) ; bm.to_mesh(me); bm.free()
    o=bpy.data.objects.new('o',me); bpy.context.scene.collection.objects.link(o)
    for p in me.polygons: p.use_smooth=True
    me.set_sharp_from_angle(angle=math.radians(smooth)); o['mat']=mat;o['part']=part; objs.append(o); return o
H=.262
def prof(s):                       # s 0 top .. 1 bottom -> r,z
    a=s*math.pi; z=.5*H*(1+math.cos(a)); r=.0925*math.sin(a)*(1+.17*math.cos(a)-.05*math.sin(a)**2)
    return r,z+.030
LEAN=Matrix.Rotation(math.radians(-7),4,'X')
def egg(s,a,out=0):
    r,z=prof(s); r2,z2=prof(s+1e-3); n=V((-(z2-z),r2-r)); n.normalize(); r+=n.x*out; z+=n.y*out
    return LEAN@V((r*math.cos(a),r*math.sin(a),z)), (LEAN@V((n.x*math.cos(a),n.x*math.sin(a),n.y))).normalized()
def lathe(f,ns,na,mat,part):
    bm=bmesh.new(); rows=[[bm.verts.new(f(i/ns,2*math.pi*k/na)) for k in range(na)] for i in range(ns+1)]
    for i in range(ns):
        for k in range(na): bm.faces.new((rows[i][k],rows[i][(k+1)%na],rows[i+1][(k+1)%na],rows[i+1][k]))
    bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-5); return obj(bm,mat,part)
def sweep(bm,pts,r,sides,up=None,cap=True):
    rings=[];prev=None
    for i,p in enumerate(pts):
        t=(pts[min(i+1,len(pts)-1)]-pts[max(i-1,0)]).normalized()
        n=(prev-t*prev.dot(t)).normalized() if prev else t.orthogonal().normalized(); prev=n; b=t.cross(n)
        rings.append([bm.verts.new(p+(n*math.cos(2*math.pi*k/sides)+b*math.sin(2*math.pi*k/sides))*r) for k in range(sides)])
    for a,b in zip(rings,rings[1:]):
        for k in range(sides): bm.faces.new((a[k],a[(k+1)%sides],b[(k+1)%sides],b[k]))
    if cap: bm.faces.new(rings[0][::-1]); bm.faces.new(rings[-1])
lathe(lambda s,a:egg(max(1e-4,min(s,.9999)),a)[0],28,40,0,0)
N=12;ROWS=9;S0,S1=.045,.93;K=ROWS*math.pi/N
bm=bmesh.new()
for d in (1,-1):
    for i in range(N):
        sweep(bm,[egg(S0+(S1-S0)*j/44,d*K*j/44+2*math.pi*i/N,.0012)[0] for j in range(45)],.0021,5)
obj(bm,1,0,60)
gold=bmesh.new();bead=bmesh.new()
def button(p,n,k=1):
    q=n.to_track_quat('Z','Y').to_matrix().to_4x4(); M=Matrix.Translation(p)@q
    a,b=10,5
    vs=[[gold.verts.new(M@V(((.0060+.0021*math.cos(2*math.pi*y/b))*math.cos(2*math.pi*x/a)*k,(.0060+.0021*math.cos(2*math.pi*y/b))*math.sin(2*math.pi*x/a)*k,.0014+.0021*math.sin(2*math.pi*y/b)*k))) for y in range(b)] for x in range(a)]
    for x in range(a):
        for y in range(b): gold.faces.new((vs[x][y],vs[(x+1)%a][y],vs[(x+1)%a][(y+1)%b],vs[x][(y+1)%b]))
    bmesh.ops.create_uvsphere(bead,u_segments=8,v_segments=5,radius=.0046*k,matrix=M@Matrix.Translation((0,0,.0028)))
for r in range(0,ROWS+1):
    s=S0+(S1-S0)*r/ROWS
    if r==0: continue
    for i in range(N):
        a=2*math.pi*i/N+(math.pi/N if r%2 else 0); p,n=egg(s,a,.0014); button(p,n,.62 if r==1 or r==ROWS else 1)
p,n=egg(1e-3,0,.001); button(p,V((0,0,1)),1.2)
obj(gold,2,0,60);obj(bead,3,0,60)
# neck, a smaller bulb behind and under the head
NC=V((0,-.018,0))
def neck(s,a,o=0):
    z=-.004+.062*(1-s); r=.043+.016*math.sin(math.pi*min(1,(1-s)*1.0))*1.0+o
    if s>.8: r+=(s-.8)*.05
    return NC+V((r*math.cos(a),r*math.sin(a),z))
lathe(neck,10,28,9,0)
bm=bmesh.new()
for d in (1,-1):
    for i in range(10): sweep(bm,[neck(.1+.85*j/12,d*1.25*j/12+2*math.pi*i/10,.0012) for j in range(13)],.0019,5)
obj(bm,1,0,60)
# the slab it stands on
def bend(p):
    x=p.x; z=p.z-(1.55*x*x if x<0 else .25*x*x)+.10*x; return V((x,p.y+.55*x*x*(1 if x<0 else .4)-.02,z))
def slab(pts,z0,z1,mat,bev=.004,part=0,cut=True,f=bend):
    bm=bmesh.new(); vs=[bm.verts.new((x,y,z0)) for x,y in pts]; fa=bm.faces.new(vs)
    e=bmesh.ops.extrude_face_region(bm,geom=[fa]); bmesh.ops.translate(bm,vec=(0,0,z1-z0),verts=[v for v in e['geom'] if isinstance(v,bmesh.types.BMVert)])
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    if bev: bmesh.ops.bevel(bm,geom=[e for e in bm.edges if e.calc_face_angle(0)>.6 and abs(e.verts[0].co.z-e.verts[1].co.z)<1e-6],offset=bev,segments=2,profile=.6,affect='EDGES')
    if cut:
        xs=[p[0] for p in pts]; x=math.floor(min(xs)/.018)*.018
        while x<max(xs):
            bmesh.ops.bisect_plane(bm,geom=bm.verts[:]+bm.edges[:]+bm.faces[:],plane_co=(x,0,0),plane_no=(1,0,0)); x+=.018
    for v in bm.verts: v.co=f(v.co)
    bmesh.ops.triangulate(bm,faces=bm.faces); return obj(bm,mat,part,40)
def spline(c,n=5):
    o=[]
    for i in range(len(c)-1):
        p0,p1,p2,p3=[np.array(c[max(0,min(len(c)-1,j))]) for j in (i-1,i,i+1,i+2)]
        for t in np.linspace(0,1,n,endpoint=False): o.append(tuple(.5*(2*p1+(p2-p0)*t+(2*p0-5*p1+4*p2-p3)*t*t+(3*p1-p0-3*p2+p3)*t**3)))
    return o+[tuple(c[-1])]
back=spline([(-.170,.012),(-.150,-.030),(-.09,-.066),(0,-.086),(.09,-.086),(.15,-.066),(.182,-.036)])
end=[(.186,-.012),(.170,-.012),(.170,-.004),(.196,-.004),(.200,.022),(.176,.022),(.176,.030),(.192,.030),(.188,.054),(.160,.062),(.160,.050),(.146,.050),(.146,.074)]
front=spline([(.118,.080),(.06,.078),(-.02,.066),(-.10,.052),(-.155,.036)])
slab(back+end+front,-.030,0,4,.0045)
slab(spline([(-.150,.012),(-.128,-.026),(-.07,-.054),(0,-.070),(.06,-.070),(.082,-.060)])+[(.082,.058)]+spline([(.05,.060),(-.03,.050),(-.10,.038),(-.140,.026)]),-.002,.0045,4,.0028)
def box(x0,y0,x1,y1,z0,z1,b=.0022): slab([(x0,y0),(x1,y0),(x1,y1),(x0,y1)],z0,z1,4,b)
# squares let into each other, like on the page
box(.092,-.060,.158,-.022,-.002,.007); box(.101,-.052,.149,-.030,.005,.0115)
box(.090,-.014,.166,.044,-.002,.006)
for q in ((.096,-.008,.160,.002),(.096,.028,.160,.038),(.096,.002,.106,.028),(.150,.002,.160,.028)): box(*q,.004,.012)
box(.114,.007,.142,.023,.004,.0145)
box(.092,.052,.140,.072,-.002,.0075)
box(.170,.000,.196,.018,-.018,.0045,.003);box(.172,.033,.188,.050,-.018,.0045,.003)
for x,y in ((.165,-.046),(-.112,-.018)):
    bm=bmesh.new(); m=Matrix.Translation(bend(V((x,y,.020)))); bmesh.ops.create_cone(bm,cap_ends=True,segments=14,radius1=.0092,radius2=.0086,depth=.050,matrix=m)
    bmesh.ops.bevel(bm,geom=[e for e in bm.edges if e.calc_face_angle(0)>1],offset=.0018,segments=2,affect='EDGES'); obj(bm,4,0,40)
# tubes: t, angle; the shader lays them along their curve
T=12;SEG=30;SID=8
tubes=[]
def clamp(part):
    bm=bmesh.new(); pts=[]
    for i in range(26):
        a=math.radians(38+284*i/25); pts.append((.027*math.cos(a),.027*math.sin(a)))
    pts+=[(.030,-.019),(.040,-.0165),(.031,-.0085),(.044,-.0045),(.044,.0010),(.032,.0050),(.0405,.0135),(.0375,.0175),(.029,.0170)]
    vs=[bm.verts.new((x,y,-.002)) for x,y in pts]; f=bm.faces.new(vs); e=bmesh.ops.extrude_face_region(bm,geom=[f]); bmesh.ops.translate(bm,vec=(0,0,.004),verts=[v for v in e['geom'] if isinstance(v,bmesh.types.BMVert)])
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bmesh.ops.bevel(bm,geom=[e for e in bm.edges if e.calc_face_angle(0)>.6 and abs(e.verts[0].co.z-e.verts[1].co.z)<1e-6],offset=.0008,segments=1,affect='EDGES'); bmesh.ops.triangulate(bm,faces=bm.faces); obj(bm,2,part,30)
    bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=12,radius1=.0165,radius2=.0135,depth=.007,matrix=Matrix.Translation((0,0,-.0045))@Matrix.Rotation(math.pi,4,'X')); obj(bm,2,part,30)
for i in range(T): clamp(2+T+i)
# the watch: z out of the arm, y along it, x round it
A,B=.0335,.0265
bm=bmesh.new(); L=22
for i in range(L):
    a=2*math.pi*(i+.5)/L
    if math.sin(a)>.86: continue
    c=V((A*math.cos(a),0,B*math.sin(a)-B)); t=V((-A*math.sin(a),0,B*math.cos(a))); w=t.length*2*math.pi/L*.88; t.normalize(); n=t.cross(V((0,1,0)))
    for y,ww,h in ((-.0055,.0040,.0030),(0,.0058,.0038),(.0055,.0040,.0030)):
        m=Matrix((( t.x,0,n.x,c.x),(0,1,0,y),(t.z,0,n.z,c.z),(0,0,0,1)))
        r=bmesh.ops.create_cube(bm,size=1,matrix=m@Matrix.Diagonal((w,ww,h,1)))
obj(bm,6,1,20)
def cyl(r1,r2,z0,z1,mat,seg=24,M=Matrix()):
    bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=seg,radius1=r1,radius2=r2,depth=z1-z0,matrix=M@Matrix.Translation((0,0,(z0+z1)/2))); obj(bm,mat,1,40)
cyl(.0168,.0178,-.002,.0050,6);cyl(.0178,.0150,.0050,.0078,6);cyl(.0148,.0148,.0070,.0080,7)
cyl(.0030,.0030,0,.0060,6,10,Matrix.Translation((.0165,0,.003))@Matrix.Rotation(math.pi/2,4,'Y'))
for k in range(12):
    big=k%3==0; bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1,matrix=Matrix.Rotation(k*math.pi/6,4,'Z')@Matrix.Translation((0,.0116,.0082))@Matrix.Diagonal((.0024 if big else .0010,.0040 if big else .0022,.0006,1))); obj(bm,8,1,20)
bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1,matrix=Matrix.Rotation(-math.pi/6,4,'Z')@Matrix.Translation((0,.0040,.0088))@Matrix.Diagonal((.0011,.0135,.0008,1))); obj(bm,6,1,20)

P=[];Nn=[];M_=[];Pt=[];I=[];base=0
for o in objs:
    me=o.data; me.calc_loop_triangles(); cn=me.corner_normals; seen={}
    for t in me.loop_triangles:
        for l in t.loops:
            v=me.loops[l].vertex_index; n=cn[l].vector; key=(v,round(n.x,2),round(n.y,2),round(n.z,2))
            if key not in seen: seen[key]=base+len(seen); P.append(me.vertices[v].co[:]);Nn.append(n[:]);M_.append(o['mat']);Pt.append(o['part'])
            I.append(seen[key])
    base+=len(seen)
for k in range(T):
    b=len(P)
    for i in range(SEG+1):
        for s in range(SID):
            a=2*math.pi*s/SID; P.append((i/SEG,math.cos(a),math.sin(a)));Nn.append((0,math.cos(a),math.sin(a)));M_.append(5);Pt.append(2+k)
    for i in range(SEG):
        for s in range(SID):
            q=b+i*SID+s;r=b+i*SID+(s+1)%SID; I+=[q,r,q+SID,r,r+SID,q+SID]
P=np.array(P,np.float32);Nn=np.array(Nn,np.float32);M_=np.array(M_);Pt=np.array(Pt);I=np.array(I,np.uint32)
# one normal for all the corners in a place: the outline is blown up along it and must not tear
key={};E=np.zeros_like(Nn)
for i in range(len(P)):
    if 2<=Pt[i]<2+T: E[i]=Nn[i]; continue
    key.setdefault((Pt[i],M_[i])+tuple(np.round(P[i]*2e4).astype(int)),[]).append(i)
for l in key.values():
    n=np.unique(np.round(Nn[l],2),axis=0).sum(0); E[l]=n/(np.linalg.norm(n) or 1)
print('verts',len(P),'tris',len(I)//3,'body box',P[Pt==0].min(0),P[Pt==0].max(0))
np.savez('mesh.npz',P=P,N=Nn,E=E,M=M_,T=Pt,I=I)
