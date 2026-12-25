"""Models the Cathedral's great hall and the station roof as repeating bays.

    blender -b --factory-startup -P Scripts/art/ModelHalls.py [-- preview folder [cathedral|station]]

Writes Scripts/art/halls.json.gz for Scripts/AuthorModelledMeshes.py. X runs along the hall, Z is up
and units are centimetres. AHHallShell.cpp places the bays; its spacing has to match PITCH here.
"""
import bpy,bmesh,gzip,json,math,os,random,sys
from mathutils import Euler,Matrix,Vector
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..'))
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
STONE,METAL,GLOW,PANEL,LAMP=0,1,2,3,4
INST='/Game/Ashes/Materials/Instances/'
SLOTS=[['Stone',INST+'MI_Erebus_RuinDark'],['Metal',INST+'MI_Erebus_Steel_Dark'],['Glow',INST+'MI_EmissiveGlyph_Cyan'],['Panel',INST+'MI_Erebus_Concrete_Panels'],['Lamp',INST+'MI_FireGlow_Orange']]
PITCH=900.; STATION=800.
PARTS={}

def add(name,bm,mat,at=None):
    for f in bm.faces: f.material_index=mat
    if at is not None: bm.transform(at)
    PARTS.setdefault(name,[]).append(bm)
def bevel(bm,w,ang=40):
    if w>0:
        e=[x for x in bm.edges if len(x.link_faces)==2 and x.calc_face_angle(0)>math.radians(ang)]
        bmesh.ops.bevel(bm,geom=e,offset=w,segments=1,affect='EDGES',clamp_overlap=True)
def box(name,lo,hi,mat=STONE,bev=4.,top=1.,rot=None):
    """top scales the upper end, for tapering"""
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1.); lo,hi=Vector(lo),Vector(hi); s=hi-lo
    for v in bm.verts:
        k=top if v.co.z>0 else 1.; v.co=Vector((v.co.x*s.x*k,v.co.y*s.y*k,v.co.z*s.z))
    bevel(bm,min(bev,min(s)*.3))
    m=Matrix.Translation((lo+hi)/2)
    if rot: m=m@Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()
    add(name,bm,mat,m)
def bar(name,a,b,r,mat=METAL,seg=10):
    a,b=Vector(a),Vector(b); bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=seg,radius1=r,radius2=r,depth=(b-a).length)
    add(name,bm,mat,Matrix.Translation((a+b)/2)@(b-a).to_track_quat('Z','Y').to_matrix().to_4x4())
def strip(name,pts,x0,x1,t,mat=STONE,bev=0.):
    """a slab of thickness t that follows (y,z) points and runs from x0 to x1"""
    bm=bmesh.new(); n=len(pts); out=[]
    for i,(y,z) in enumerate(pts):
        a=Vector(pts[max(i-1,0)]); b=Vector(pts[min(i+1,n-1)]); d=(b-a).normalized(); nrm=Vector((-d.y,d.x))
        if nrm.y<0: nrm=-nrm
        out.append((y+nrm.x*t,z+nrm.y*t))
    R=[[bm.verts.new((x,y,z)) for y,z in r] for x in (x0,x1) for r in (pts,out)]
    for i in range(n-1):
        for q in ((R[0][i],R[0][i+1],R[2][i+1],R[2][i]),(R[1][i],R[3][i],R[3][i+1],R[1][i+1]),(R[0][i],R[1][i],R[1][i+1],R[0][i+1]),(R[2][i],R[2][i+1],R[3][i+1],R[3][i])): bm.faces.new(q)
    for i in (0,n-1): bm.faces.new((R[0][i],R[2][i],R[3][i],R[1][i]))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bevel(bm,bev); add(name,bm,mat)

def pier():
    n='Cathedral_Pier'; g=random.Random(11)      # the hall is towards -Y
    for z0,z1,w,d in ((-1500,-70,800,780),(-70,46,880,860),(46,1010,716,706),(1010,1080,760,750),(1080,2100,700,690),(2100,2170,744,734),(2170,3080,684,676),(3080,3180,780,770),(3180,3300,900,880)): box(n,(-w/2,-d/2,z0),(w/2,d/2,z1),STONE,9)
    for x in (-262,262):
        box(n,(x-52,-470,-1500),(x+52,-330,2960),STONE,16); box(n,(x-34,-500,120),(x+34,-450,2700),METAL,6)
        box(n,(x-70,-500,-70),(x+70,-330,150),STONE,14); box(n,(x-66,-540,2700),(x+66,-330,3200),STONE,20)
    for s in (-1,1):
        box(n,(s*92-34,-520,-1500),(s*92+34,-340,3080),STONE,14)
        for z in range(-1300,3000,430): box(n,(s*92-44,-536,z),(s*92+44,-340,z+46),METAL,5)
    box(n,(-58,-420,-1500),(58,-340,3080),METAL,0)
    z=210
    while z<2650:
        h=g.choice((90,150,240,330)); box(n,(-13,-436,z),(13,-414,z+h),GLOW,0); z+=h+g.choice((26,40,90))
    for s in (-1,1):   # flanks, seen from along the hall
        for y in (-210,30,250): box(n,(s*350-(26 if s>0 else 40),y-44,-1500),(s*350+(40 if s>0 else 26),y+44,3080),STONE,10)
    for _ in range(46):
        z=g.uniform(-900,2900); w,h,t=g.uniform(40,150),g.uniform(50,260),g.uniform(6,22); side=g.choice('FFLR')
        if side=='F': x=g.choice((-182,182,-330,330)); w=min(w,70); box(n,(x-w/2,-352-t,z),(x+w/2,-330,z+h),g.choice((STONE,METAL)),3)
        else: s=-1 if side=='L' else 1; y=g.uniform(-280,280); a,b=sorted((s*340,s*(360+t))); box(n,(a,y-w/2,z),(b,y+w/2,z+h),g.choice((STONE,METAL)),3)

def wall():
    n='Cathedral_Wall'; P=PITCH/2      # between two piers, inner face at Y=0, the hall towards -Y
    for s in (-1,1):
        a,b=sorted((s*52,s*P)); box(n,(a,0,-1500),(b,130,3500),STONE,0)
        for k,(w,d) in enumerate(((30,70),(26,40))): a,b=sorted((s*(52+k*30),s*(52+k*30+w))); box(n,(a,-d,-60),(b,30,3080-k*40),STONE,7)
    box(n,(-60,0,-1500),(60,130,140),STONE,0); box(n,(-60,0,2920),(60,130,3500),STONE,0)
    box(n,(-52,66,140),(52,80,2920),GLOW,0)
    for z in range(140,2930,278): box(n,(-56,40,z-11),(56,70,z+11),METAL,3)
    bar(n,(-17,52,140),(-17,52,2920),4.5,METAL,6); bar(n,(17,52,140),(17,52,2920),4.5,METAL,6)
    box(n,(-140,-120,40),(140,30,120),STONE,12); box(n,(-130,-96,3010),(130,30,3110),STONE,12)

def arch(y0,z0,h,n=14,p=1.55,q=.72):
    pts=[]
    for i in range(-n,n+1):
        u=math.copysign(math.sin(abs(i)/n*math.pi/2),i); pts.append((u*y0,z0+h*(1-abs(u)**p)**q))
    return pts
def vault():
    n='Cathedral_Vault'; P=PITCH/2
    strip(n,arch(1250,3240,1450),-P,P,90,STONE)
    strip(n,arch(1120,3180,1370),-85,85,190,STONE,12); strip(n,arch(1075,3150,1335),-30,30,60,METAL,5)
    for s in (-1,1): strip(n,arch(1190,3220,1405),s*P-32,s*P+32,60,STONE,6)
    A=arch(1215,3230,1415)
    for i in (3,6,9,12,16,19,22,25):
        y,z=A[i]; box(n,(-P,y-26,z-34),(P,y+26,z+34),STONE,7)
    box(n,(-P,-60,4480),(P,60,4640),STONE,14); box(n,(-P,-8,4466),(P,8,4482),GLOW,0)

def slab():
    n='Cathedral_HangingSlab'; g=random.Random(5)
    box(n,(-150,-110,0),(150,110,1900),STONE,26); box(n,(-164,-60,120),(164,60,1700),METAL,10); box(n,(-60,-124,220),(60,124,1600),STONE,8)
    for s in (-1,1): box(n,(-5,s*125-3,300),(5,s*125+3,1450),GLOW,0)
    for x in (-90,90): bar(n,(x,0,1880),(x,0,3000),7,METAL,8)
    for _ in range(26):
        z=g.uniform(40,1700); s=g.choice((-1,1)); w,h,t=g.uniform(30,110),g.uniform(40,220),g.uniform(6,18); x=g.uniform(-90,90); a,b=sorted((s*108,s*(112+t))); box(n,(x-w/2,a,z),(x+w/2,b,z+h),g.choice((STONE,METAL)),3)

def endwall(n,hw,h):
    """X=0 is the face towards the hall, which lies towards -X."""
    T=260
    for s in (-1,1):
        a,b=sorted((s*(hw+40),s*1500)); box(n,(0,a,-1500),(T,b,3400),STONE,0)
        for k in range(4):   # stepped jambs
            o=hw+10+k*84; d=60+k*46; a,b=sorted((s*o,s*(o+70))); box(n,(-d,a,-1500),(40,b,h-160+k*54),(STONE,METAL,STONE,STONE)[k],10)
        for y in (hw+470,1240):
            if y<1290: a,b=sorted((s*y-60,s*y+60)); box(n,(-190,a,-1500),(20,b,3300),STONE,18)
    box(n,(0,-hw-60,h+hw*.55),(T,hw+60,3400),STONE,0)
    for k in range(4):
        o=hw+45+k*84; d=60+k*46; z=h-160+k*54; peak=z+o*.62
        for s in (-1,1):
            L=math.hypot(o,peak-z); a=math.degrees(math.atan2(peak-z,o)); c=Vector((0,s*o/2,(z+peak)/2))
            box(n,(-d,c.y-L/2-20,c.z-36),(40+(T-60 if k==0 else 0),c.y+L/2+20,c.z+36),(STONE,METAL,STONE,STONE)[k],9,1.,(-s*a,0,0))
    strip(n,arch(1300,3240,1400),0,T,60,STONE)
    pts=arch(1290,3240,1390,12); bm=bmesh.new(); f=[bm.verts.new((20,y,z)) for y,z in pts]; b=[bm.verts.new((T,y,z)) for y,z in pts]
    bm.faces.new(f); bm.faces.new(b); [bm.faces.new((f[i],f[i-1],b[i-1],b[i])) for i in range(len(pts))]; bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(n,bm,STONE)
    C=Vector((-26,0,2560)); N=48       # the sigil: rings, a four-pointed star and rays
    def ring(r,w,mat,depth):
        bm=bmesh.new(); V=[]
        for i in range(N):
            a=i/N*2*math.pi; V.append([bm.verts.new((C.x+dx,math.sin(a)*rr,C.z+math.cos(a)*rr)) for dx,rr in ((-depth,r-w/2),(-depth,r+w/2),(30,r+w/2),(30,r-w/2))])
        for i in range(N):
            a,b=V[i],V[(i+1)%N]
            for j in range(4): bm.faces.new((a[j],a[(j+1)%4],b[(j+1)%4],b[j]))
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(n,bm,mat)
    ring(520,74,METAL,20); ring(520,16,GLOW,26); ring(384,30,METAL,14); ring(384,8,GLOW,20)
    for k in range(4):
        a=k*math.pi/2; long=640 if k in (0,2) else 330; bm=bmesh.new()
        q=[(0,34),(long,0),(0,-34)]; F=[bm.verts.new((C.x-30,math.sin(a)*r+math.cos(a)*t,C.z+math.cos(a)*r-math.sin(a)*t)) for r,t in q]; B=[bm.verts.new((20,v.co.y,v.co.z)) for v in F]
        bm.faces.new(F); bm.faces.new(B); [bm.faces.new((F[i],F[i-1],B[i-1],B[i])) for i in range(3)]; bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(n,bm,GLOW)
    for k in range(16):
        a=(k+.5)/16*2*math.pi; r0,r1=570,(700 if k%2 else 640); c=C+Vector((0,math.sin(a)*(r0+r1)/2,math.cos(a)*(r0+r1)/2))
        box(n,(c.x-12,c.y-6,c.z-(r1-r0)/2),(20,c.y+6,c.z+(r1-r0)/2),GLOW if k%2 else METAL,0,1.,(-math.degrees(a),0,0))

def station_roof():
    n='Station_Roof'; P=STATION/2; H=[(y,1000+240*(1-abs(y/840)**2.4)) for y in [840*math.sin(i/9*math.pi/2) for i in range(-9,10)]]
    strip(n,H,-P,P,40,PANEL)
    for s in (-1,1):
        a,b=sorted((s*836,s*900)); box(n,(-P,a,520),(P,b,1030),PANEL,0)
        for x in (-270,0,270): a,b=sorted((s*822,s*840)); box(n,(x-118,a,620),(x+118,b,930),PANEL,5)
        a,b=sorted((s*800,s*850)); box(n,(-P,a,560),(P,b,602),METAL,6); box(n,(-P,a,956),(P,b,986),METAL,6)
        bar(n,(-P,s*790,900),(P,s*790,900),15); bar(n,(-P,s*772,860),(P,s*772,860),8)
    I=[(y*.985,z-34) for y,z in H]
    for x,w,t in ((-P,22,46),(P,22,46),(0,34,52)):
        strip(n,[(y,z-20) for y,z in I],x-w,x+w,t,METAL,5)
        for s in (-1,1): a,b=sorted((s*778,s*838)); box(n,(x-w,a,520),(x+w,b,1010),METAL,6)
    for x in range(-330,331,60): strip(n,[(y,z-8) for y,z in H],x-9,x+9,12,METAL)
    for y,r in ((-150,34),(-70,20),(60,26),(120,12)): bar(n,(-P,y,1150),(P,y,1150),r,METAL,12)
    for y in (-420,420):    # lamp housings on rods, with a tube below
        box(n,(-300,y-26,884),(300,y+26,914),METAL,6); box(n,(-280,y-9,874),(280,y+9,885),LAMP,0)
        for x in (-240,240): bar(n,(x,y,910),(x,y,1170),3.5,METAL,6)
    box(n,(-170,-250,700),(-150,250,800),METAL,5); box(n,(-178,-236,712),(-169,236,716),LAMP,0); box(n,(-178,-236,784),(-169,236,788),LAMP,0)
    for y in (-200,200): bar(n,(-160,y,795),(-160,y,1190),4,METAL,6)

def station_portal():
    n='Station_Portal'; W=1330   # the street is towards -X
    for s in (-1,1):
        a,b=sorted((s*790,s*W)); box(n,(0,a,-60),(240,b,1540),PANEL,0)
        for k,(y,d) in enumerate(((800,150),(1010,90),(1250,150))): a,b=sorted((s*y-46,s*y+46)); box(n,(-d,a,-60),(20,b,1420),(METAL,PANEL,PANEL)[k],14)
        for z in range(140,1200,260): a,b=sorted((s*870,s*1190)); box(n,(-34,a,z),(10,b,z+190),PANEL,8)
        a,b=sorted((s*868,s*876)); box(n,(-44,a,150),(-30,b,1180),LAMP,0)
    box(n,(0,-800,990),(240,800,1540),PANEL,0); box(n,(-130,-1000,1020),(20,1000,1250),METAL,16); box(n,(-142,-900,1052),(-128,900,1062),LAMP,0); box(n,(-142,-900,1208),(-128,900,1218),LAMP,0)
    box(n,(-200,-W-40,1420),(260,W+40,1560),PANEL,22); box(n,(-90,-780,960),(120,780,1000),METAL,8)
    for y in range(-700,701,200): box(n,(-160,y-20,1250),(0,y+20,1420),PANEL,8)

pier(); wall(); vault(); slab(); endwall('Cathedral_Front',380,1000); endwall('Cathedral_End',670,900); station_roof(); station_portal()
pieces={}; objs={}; total=0
for n,bms in PARTS.items():
    bm=bmesh.new()
    for x in bms: m=bpy.data.meshes.new('t'); x.to_mesh(m); bm.from_mesh(m); x.free()
    bmesh.ops.triangulate(bm,faces=bm.faces[:]); bm.verts.index_update()
    pieces[n]=dict(v=[[round(c,1) for c in v.co] for v in bm.verts],t=[[v.index for v in f.verts] for f in bm.faces],m=[f.material_index for f in bm.faces]); total+=len(bm.faces); print(n,len(bm.faces))
    m=bpy.data.meshes.new(n); bm.to_mesh(m); objs[n]=m; bm.free()
out=dict(folder='/Game/Ashes/Environment/Halls',prefix='SM_',slots=SLOTS,pieces=pieces)
with open(os.path.join(ROOT,'Scripts','art','halls.json.gz'),'wb') as f: f.write(gzip.compress(json.dumps(out,separators=(',',':')).encode(),9,mtime=0))
print('TOTAL',total)
if not ARGS: sys.exit(0)

# ---- preview
S=bpy.context.scene; [bpy.data.objects.remove(o) for o in list(S.objects)]
def mat(n,c,r,metal=0.,em=0.):
    m=bpy.data.materials.new(n); m.use_nodes=True; p=m.node_tree.nodes['Principled BSDF']; p.inputs['Base Color'].default_value=(*c,1); p.inputs['Roughness'].default_value=r; p.inputs['Metallic'].default_value=metal
    if em: p.inputs['Emission Color'].default_value=(*c,1); p.inputs['Emission Strength'].default_value=em
    return m
which=ARGS[1] if len(ARGS)>1 else 'cathedral'; M=[mat('s',(.105,.108,.115),.9),mat('m',(.085,.088,.094),.6,.6),mat('g',(.45,.75,1.),.5,0,9. if which=='cathedral' else 3.),mat('p',(.165,.168,.166),.85),mat('l',(1.,.5,.16),.5,0,14.)]
for m in objs.values(): [m.materials.append(x) for x in M]
def put(n,loc,yaw=0): o=bpy.data.objects.new(n,objs[n]); o.location=loc; o.rotation_euler=(0,0,math.radians(yaw)); S.collection.objects.link(o)
def floor(lo,hi,m):
    bpy.ops.mesh.primitive_cube_add(size=1,location=((lo[0]+hi[0])/2,(lo[1]+hi[1])/2,(lo[2]+hi[2])/2)); o=bpy.context.object; o.scale=[b-a for a,b in zip(lo,hi)]; o.data.materials.append(m)
def lamp(loc,e,c,size=60):
    l=bpy.data.lights.new('l','POINT'); l.energy=e; l.color=c; l.shadow_soft_size=size; o=bpy.data.objects.new('l',l); o.location=loc; S.collection.objects.link(o)
if which=='cathedral':
    for k in range(7):
        x=14200+900*k
        for s in (-1,1): put('Cathedral_Pier',(x,s*1050,790),0 if s>0 else 180)
        put('Cathedral_Vault',(x,0,790))
        for s in (-1,1): put('Cathedral_Wall',(x+450,s*1240,790),0 if s>0 else 180)
    put('Cathedral_End',(19950,0,790)); put('Cathedral_Front',(13950,0,790),180)
    for x,y,z in ((15350,430,3500),(16700,-470,3300),(17950,480,3700)): put('Cathedral_HangingSlab',(x,y,z))
    floor((14000,-300,740),(17200,300,790),M[1]); floor((17200,-600,740),(20100,600,790),M[1])
    for s in (-1,1): floor((14000,s*320-20,790),(17200,s*320+20,900),M[1])
    for k in range(6): lamp((14650+900*k,0,3300),4.e7,(.55,.75,1.),200)
    cam,aim=(14500,-60,960),(19950,0,2050); size=(560,700)
else:
    for k in range(5): put('Station_Roof',(2550+800*k,0,0))
    put('Station_Portal',(2150,0,0)); put('Station_Portal',(6150,0,0),180)
    floor((-500,-3000,-60),(7000,3000,-50),M[3])
    for s in (-1,1): floor((2150,s*780-40,-50),(6150,s*780+40,600),M[3])
    for k in range(5): lamp((2550+800*k,0,840),9.e6,(1.,.62,.3),100)
    cam,aim=((2350,-120,115),(5200,60,360)) if len(ARGS)<3 else ((300,-150,120),(2400,0,520)); size=(760,428)
S.world=bpy.data.worlds.new('w'); S.world.use_nodes=True; S.world.node_tree.nodes['Background'].inputs[0].default_value=(.3,.36,.45,1); S.world.node_tree.nodes['Background'].inputs[1].default_value=.35
S.render.engine='CYCLES'; S.cycles.samples=20; S.cycles.use_denoising=True; S.cycles.max_bounces=4; S.render.threads_mode='FIXED'; S.render.threads=4; S.render.resolution_x,S.render.resolution_y=size; S.view_settings.view_transform='AgX'; S.view_settings.exposure=0
c=bpy.data.cameras.new('c'); c.lens=22; c.clip_end=1e6; o=bpy.data.objects.new('c',c); S.collection.objects.link(o); S.camera=o; o.location=cam; o.rotation_euler=(Vector(aim)-Vector(cam)).to_track_quat('-Z','Y').to_euler()
S.render.filepath=os.path.join(ARGS[0],which+('2' if len(ARGS)>2 else '')+'.png'); bpy.ops.render.render(write_still=True)
