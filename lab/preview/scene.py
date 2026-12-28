import bpy, math, sys, json, random
import numpy as np
from mathutils import Vector as V, Euler
from mathutils.bvhtree import BVHTree
out=sys.argv[sys.argv.index('--')+1]
random.seed(4)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
def mat(n,c,r=.8):
    m=bpy.data.materials.new(n); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']; b.inputs['Base Color'].default_value=(*c,1); b.inputs['Roughness'].default_value=r; return m
def obj(n,vs,fs,m,idx=0):
    me=bpy.data.meshes.new(n); me.from_pydata(vs,[],fs); o=bpy.data.objects.new(n,me); sc.collection.objects.link(o); me.materials.append(m); o.pass_index=idx; return o
def box(n,a,b,m):
    x0,y0,z0=a;x1,y1,z1=b
    return obj(n,[(x,y,z) for x in(x0,x1) for y in(y0,y1) for z in(z0,z1)],[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)],m)
asph=mat('a',(.10,.10,.11)); walk=mat('w',(.42,.40,.37)); line=mat('l',(.8,.65,.2)); glass=mat('g',(.05,.12,.18),.15)
box('ground',(-80,-40,-.2),(80,160,0),asph)
box('sw',(-9,-40,0),(-3.5,160,.14),walk); box('sw2',(9,-40,0),(14,160,.14),walk)
for i in range(30): box('ln',(2.6,-10+i*5,0),(2.75,-7+i*5,.006),line)
cols=[(.75,.45,.38),(.85,.78,.62),(.35,.55,.60),(.80,.60,.55),(.60,.62,.66),(.86,.70,.45)]
for side in(-1,1):
    y=-6
    k=0
    while y<140:
        w=random.uniform(9,16); h=random.uniform(6,22); x0=-9.2 if side<0 else 14.2
        box('b',(min(x0,x0+side*14),y,0),(max(x0,x0+side*14),y+w-.8,h),mat('c%d%d'%(side,k),random.choice(cols)))
        for z in range(int(h//3)):
            for j in range(int(w//2.4)):
                box('win',(x0-.06,y+.6+j*2.4,1+z*3),(x0+.06,y+2.1+j*2.4,2.7+z*3),glass)
        y+=w;k+=1
trunk=mat('t',(.35,.25,.17)); leaf=mat('lf',(.10,.26,.08))
def palm(x,y,h):
    bpy.ops.mesh.primitive_cylinder_add(radius=.16,depth=h,location=(x,y,h/2)); bpy.context.object.data.materials.append(trunk)
    vs=[];fs=[]
    for k in range(11):
        a=k*math.tau/11
        for s in range(6):
            r=s*.5; z=h+.5*math.sin(s*.55)-.05*s*s
            w=.28*math.sin((s+.6)/6.2*math.pi)
            for d in(-1,1): vs.append((x+math.cos(a)*r-math.sin(a)*w*d,y+math.sin(a)*r+math.cos(a)*w*d,z-abs(w)*.4))
        n=len(vs)-12
        for s in range(5): fs.append((n+2*s,n+2*s+1,n+2*s+3,n+2*s+2))
    obj('leaf',vs,fs,leaf)
for i in range(8): palm(-5.5,2+i*11,7+random.random()*2); palm(11,6+i*11,7+random.random()*2)
def caps(rig,name,at,yaw,shirt,trou,skin,hair):
    pts=[]
    verts=[];faces=[]
    for a,b,ra,rb in rig['caps']:
        a=V(rig['b'][a]);b=V(rig['b'][b])
        n=14
        for i in range(n+1):
            t=i/n;bpy.ops
            c=a.lerp(b,t); r=ra+(rb-ra)*t
            base=len(verts); U=10;W=7
            for u in range(W+1):
                th=u/W*math.pi
                for v in range(U):
                    ph=v/U*math.tau
                    verts.append(c+V((math.sin(th)*math.cos(ph),math.sin(th)*math.sin(ph),math.cos(th)))*r)
            for u in range(W):
                for v in range(U): faces.append((base+u*U+v,base+u*U+(v+1)%U,base+(u+1)*U+(v+1)%U,base+(u+1)*U+v))
    o=obj(name,[tuple(p) for p in verts],faces,shirt,0x41)
    bpy.context.view_layer.objects.active=o
    m=o.modifiers.new('r','REMESH'); m.mode='VOXEL'; m.voxel_size=.014; m.use_smooth_shade=True
    s=o.modifiers.new('s','SMOOTH'); s.iterations=7; s.factor=.6
    dg=bpy.context.evaluated_depsgraph_get(); me=bpy.data.meshes.new_from_object(o.evaluated_get(dg)); o.modifiers.clear(); o.data=me
    me.materials.clear()
    for q in(shirt,trou,skin,hair): me.materials.append(q)
    for p in me.polygons:
        z=p.center.z;x=abs(p.center.x)
        p.material_index=3 if z>1.70 or(z>1.60 and p.center.y<.0 and x<.12) else 2 if z>1.50 and x<.12 else 1 if z<.98 and x<.35 and p.center.y<.2 else 0
        if rig.get('arm') and p.center.y>.17: p.material_index=2
    o.location=at;o.rotation_euler=(0,0,yaw)
    return o
L=[(1,112,.152,.138),(112,113,.132,.062),(113,224,.055,.085),(224,250,.085,.092),(115,340,.048,.048),(115,116,.042,.036),(116,117,.035,.029),(117,153,.030,.035),(340,341,.042,.036),(341,342,.035,.029),(342,357,.030,.035),(2,3,.105,.08),(3,4,.075,.07),(38,39,.105,.08),(39,40,.075,.07)]
def ik(s,to,way,lu=.29,lf=.26):
    s=V(s);to=V(to);d=to-s;l=min(d.length,lu+lf-.01);d.normalize();to=s+d*l
    al=(lu*lu-lf*lf+l*l)/(2*l);h=math.sqrt(max(lu*lu-al*al,0));w=V(way);w-=d*w.dot(d);w.normalize()
    return s+d*al+w*h,to
B={1:(0,0,1.0),112:(0,.0,1.30),113:(0,.0,1.50),224:(0,.02,1.60),250:(0,.03,1.70),115:(.185,0,1.44),340:(-.185,0,1.44),2:(.10,0,.95),3:(.12,.04,.52),4:(.13,-.01,.10),38:(-.10,0,.95),39:(-.12,.02,.52),40:(-.14,-.05,.10)}
def armed(up):
    b={k:V(v) for k,v in B.items()}
    if up:
        e,w=ik(B[115],(.09,.29,1.205),(.55,-.25,-1)); al=(w-e).normalized(); b[116],b[117],b[153]=e,w,w+al*.09
        e,w2=ik(B[340],w+al*.105+V((0,0,.07)),(-.75,-.25,-1)); b[341],b[342],b[357]=e,w2,w2+(w2-e).normalized()*.08
    else:
        for s,(a,c,d,f) in((1,(115,116,117,153)),(-1,(340,341,342,357))):
            b[c]=V((s*.235,-.03,1.16)); b[d]=V((s*.25,.05,.91)); b[f]=V((s*.245,.08,.82))
    return b
skin=mat('sk',(.50,.30,.20),.6)
rigs=[]
def person(up,at,yaw,sh,tr,hr):
    r={'b':armed(up),'caps':L,'arm':up}
    caps(r,'p',at,yaw,mat('sh',sh),mat('tr',tr),skin,mat('hr',hr)); return r
pose=out.split('_')[-1]
me=person(pose=='up',(0,0,0),0,(.62,.62,.60),(.07,.10,.20),(.05,.03,.02))
person(False,(-2.4,3.4,0),2.6,(.75,.20,.25),(.20,.20,.22),(.30,.18,.06))
person(False,(3.8,6.5,0),-2.2,(.15,.35,.65),(.45,.38,.28),(.05,.04,.03))
person(False,(-4.6,9,.14),.4,(.85,.80,.45),(.12,.12,.14),(.4,.25,.1))
w=bpy.data.worlds.new('w');sc.world=w;w.use_nodes=True
bg=w.node_tree.nodes['Background'];bg.inputs[0].default_value=(.42,.56,.80,1);bg.inputs[1].default_value=.75
su=bpy.data.lights.new('s','SUN');su.energy=4.2;su.color=(1,.80,.58);su.angle=.02;so=bpy.data.objects.new('s',su);sc.collection.objects.link(so);so.rotation_euler=(math.radians(52),0,math.radians(-35))
cams={'back':((.42,-2.7,1.62),(-3,0,4),48),'side':((-2.0,-1.75,1.60),(-5,0,-49),46),'front':((.95,2.35,1.45),(-2,0,158),42),'close':((.85,-1.15,1.72),(-10,0,30),50)}
sc.render.engine='BLENDER_EEVEE'
sc.render.resolution_x,sc.render.resolution_y=1920,1080;sc.view_settings.view_transform='Standard';sc.eevee.taa_render_samples=16
sc.render.image_settings.file_format='PNG'
dg=bpy.context.evaluated_depsgraph_get()
W,H=960,540
# everything in one tree, and whose face it is
vs=[];fs=[];who=[]
for o in sc.objects:
    if o.type!='MESH': continue
    n=len(vs);M=o.matrix_world
    bpy.context.view_layer.update()
    M=o.matrix_world
    vs+=[M@v.co for v in o.data.vertices]
    for p in o.data.polygons: fs.append([n+i for i in p.vertices]); who.append((0x45 if p.material_index==3 else 0x41) if o.pass_index else 0)
tree=BVHTree.FromPolygons(vs,fs)
info={'bones':{str(k):list(v) for k,v in me['b'].items()},'cams':{}}
for n,(at,rot,fov) in cams.items():
    if pose!='up' and n!='back': continue
    c=bpy.data.cameras.new(n);c.sensor_fit='VERTICAL';c.angle=math.radians(fov);o=bpy.data.objects.new(n,c);sc.collection.objects.link(o)
    r=Euler((math.radians(90+rot[0]),0,math.radians(rot[2])));o.location=at;o.rotation_euler=r;sc.camera=o
    sc.render.filepath=out+'_'+n+'.png';bpy.ops.render.render(write_still=True)
    m=r.to_matrix();f=.5/math.tan(math.radians(fov)/2);e=V(at)
    d=np.zeros((H,W),np.float32);s=np.zeros((H,W),np.uint8);ax=m@V((1,0,0));ay=m@V((0,1,0));az=m@V((0,0,-1))
    for y in range(H):
        for x in range(W):
            q=(az+ax*(((x+.5)/W-.5)*W/H/f)+ay*((.5-(y+.5)/H)/f)); l=q.length
            hit=tree.ray_cast(e,q/l,400)
            if hit[0] is not None: d[y,x]=.05/(hit[3]/l);s[y,x]=who[hit[2]]
    d.tofile(out+'_'+n+'.d');s.tofile(out+'_'+n+'.s')
    info['cams'][n]=[*at,math.radians(rot[0]),0,math.radians(rot[2]),fov]
with open(out+'.txt','w') as t:
    for k,v in info['bones'].items(): t.write('b %s %f %f %f\n'%(k,*v))
    for k,v in info['cams'].items(): t.write('c %s '%k+' '.join('%f'%x for x in v)+'\n')
