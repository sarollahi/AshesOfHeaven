"""Models the shelled buildings, wall fittings and rubble along the opening street.

    blender -b --factory-startup -P Scripts/art/ModelStreet.py [-- preview folder]

Writes Scripts/art/street.json.gz for Scripts/AuthorModelledMeshes.py. AHHallShell.cpp places the
pieces; its spacing has to match W here. The street lies towards -Y and Z=0 is the ground. A barrier
wall hides the first four metres of every building, so nothing is spent on their ground floors.
"""
import bmesh,math,os,random,sys
from mathutils import Matrix,Vector,noise
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import INST,Preview,add,bar,box,export
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
LIGHT,PANEL,BURNED,METAL,RUST,GLASS,LAMP=range(7)
SLOTS=[['Light',INST+'MI_Erebus_Concrete_Light'],['Panel',INST+'MI_Erebus_Concrete_Panels'],['Burned',INST+'MI_Erebus_Concrete_Burned'],['Metal',INST+'MI_Erebus_Steel_Dark'],['Rust',INST+'MI_Erebus_Rust'],['Glass',INST+'MI_Erebus_Glass_Damaged'],['Lamp',INST+'MI_FireGlow_Orange']]
W=900.; C=25.; T=38.

class Front:
    """A wall of C sized cells with openings, shell holes and a broken top."""
    def __init__(self,name,seed,height,openings,top,holes=(),mat=LIGHT,y=0.):
        self.name,self.seed,self.top,self.holes,self.y=name,seed,top,holes,y; g=random.Random(seed)
        nx,nz=int(W/C),int(height/C); full={}
        for i in range(nx):
            for k in range(nz):
                x,z=-W/2+(i+.5)*C,(k+.5)*C
                full[i,k]=2 if any(a<x<b and c<z<d for a,b,c,d in openings) else 0 if self.gone(x,z) else 1
        at=lambda i,k: full.get((i,k),2)
        bm=bmesh.new(); F={}; B={}
        def corner(i,k):
            if (i,k) not in F:
                x,z=-W/2+i*C,k*C; near=[at(i-a,k-b) for a in (0,1) for b in (0,1)]
                if 0 in near and 0<i<nx: x+=g.uniform(-.42,.42)*C; z+=g.uniform(-.42,.42)*C
                F[i,k]=bm.verts.new((x,y,z)); B[i,k]=bm.verts.new((x,y+T,z))
            return F[i,k],B[i,k]
        for (i,k),v in full.items():
            if v!=1: continue
            q=[corner(i,k),corner(i+1,k),corner(i+1,k+1),corner(i,k+1)]; bm.faces.new([a for a,_ in q]); bm.faces.new([b for _,b in reversed(q)])
            for e,(di,dk) in enumerate(((0,-1),(1,0),(0,1),(-1,0))):
                if at(i+di,k+dk)!=1: a,b=q[e],q[(e+1)%4]; bm.faces.new((a[1],b[1],b[0],a[0]))
        bmesh.ops.dissolve_limit(bm,angle_limit=.02,verts=bm.verts,edges=bm.edges); bmesh.ops.triangulate(bm,faces=bm.faces[:]); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(name,bm,mat); self.full,self.nx,self.nz=full,nx,nz
    def gone(self,x,z):
        r=noise.noise((x*.011,z*.011,self.seed*3.7))*70
        return z>self.top(x)+r or any((x-a)**2+((z-b)*1.1)**2<(s+r*.7)**2 for a,b,s in self.holes)
    def solid(self,x,z): return self.full.get((int((x+W/2)//C),int(z//C)),2)==1
    def run(self,z,h,out,mat):
        """a ledge along the wall, only where there is wall behind it"""
        a=None
        for i in range(self.nx+1):
            x=-W/2+i*C; ok=i<self.nx and self.solid(x+C/2,z+h/2)
            if ok and a is None: a=x
            if not ok and a is not None:
                if x-a>C: box(self.name,(a,self.y-out,z),(x,self.y+4,z+h),mat,3)
                a=None
    def rebar(self,g,count):
        for _ in range(count):
            x=g.uniform(-W/2+20,W/2-20); z=max((k*C for k in range(self.nz) if self.solid(x,k*C+1)),default=0)
            if z<380: continue
            p=Vector((x,self.y+g.uniform(8,30),z)); q=p+Vector((g.uniform(-14,14),g.uniform(-12,12),g.uniform(35,95))); bar(self.name,p,q,1.7,RUST,4); bar(self.name,q,q+Vector((g.uniform(-34,34),g.uniform(-30,30),g.uniform(-6,34))),1.7,RUST,4)

def window(n,g,x0,x1,z0,z1,y,mullions,dressing=LIGHT):
    box(n,(x0-14,y-20,z0-14),(x1+14,y+6,z0),dressing,3)
    if g.random()<.22: return
    r=5; d=y+20
    for a,b in (((x0,z0),(x0+r,z1)),((x1-r,z0),(x1,z1)),((x0,z0),(x1,z0+r)),((x0,z1-r),(x1,z1))): box(n,(a[0],d,a[1]),(b[0],d+8,b[1]),METAL,0)
    for k in range(1,mullions+1):
        if g.random()<.75: x=x0+(x1-x0)*k/(mullions+1); box(n,(x-2.5,d,z0),(x+2.5,d+7,z1),METAL,0)
    if g.random()<.8: z=z0+(z1-z0)*.62; box(n,(x0,d,z-2.5),(x1,d+7,z+2.5),METAL,0)
    if g.random()<.45:   # what is left of the panes
        w=(x1-x0)/(mullions+1); k=g.randrange(mullions+1); bm=bmesh.new(); a=x0+w*k; bm.faces.new([bm.verts.new(p) for p in ((a,d+4,z0+r),(a+w,d+4,z0+r),(a+w,d+4,z0+g.uniform(30,110)),(a+w*.55,d+4,z0+g.uniform(20,60)),(a,d+4,z0+g.uniform(60,150)))]); add(n,bm,GLASS)

def inside(n,g,floors,step,first,back,mat):
    """floor slabs, a few inner walls and a back wall, which is what the openings show"""
    for f in range(floors+1):
        z=first+f*step; x=-W/2; d=g.uniform(300,420) if f<floors-1 else g.uniform(120,260)
        while x<W/2-1:
            w=min(g.uniform(150,320),W/2-x); e=d+g.uniform(-110,40); box(n,(x,T-4,z-26),(x+w,T+max(60,e),z),mat,0); x+=w
    for f in range(floors):
        z=first+f*step
        for _ in range(2): x=g.uniform(-W/2+60,W/2-60); box(n,(x-9,T,z),(x+9,T+g.uniform(180,360),z+step*g.uniform(.55,.95)),mat,0)
    z=0; x=-W/2
    while x<W/2-1: w=min(g.uniform(120,260),W/2-x); box(n,(x,440,0),(x+w,470,back+g.uniform(-130,130)),mat,0); x+=w

def sides(n,h,mat):
    for s in (-1,1): a,b=sorted((s*(W/2),s*(W/2-26))); box(n,(a,T-2,0),(b,460,h),mat,0)

def block_a():
    n='Street_Block_A'; g=random.Random(21); cols=(-350,-175,0,175,350); op=[]
    for f in range(4):
        for x in cols: op.append((x-50,x+50,425+f*325+75,425+f*325+250))
    top=lambda x:1560-abs(x+180)*.35-(520 if x>210 else 0)
    F=Front(n,3,1750,op,top,((-120,1010,85),(330,700,95)),LIGHT)
    for i,(a,b,c,d) in enumerate(op):
        if F.solid((a+b)/2,c-20) and F.solid((a+b)/2,d+20): window(n,g,a,b,c,d,0,1)
    for f in range(5): F.run(400+f*325,22,16,LIGHT)
    for x in (-437,-262,-87,87,262,437):
        z=max((k*C for k in range(F.nz) if F.solid(x,k*C+1)),default=0); z>500 and box(n,(x-13,-12,380),(x+13,2,z-40),LIGHT,3)
    for x,f in ((-175,1),(175,0),(-350,2)):     # balconies
        z=425+f*325+50; box(n,(x-90,-120,z),(x+90,2,z+16),PANEL,4); [bar(n,(x+a,-114,z+16),(x+a,-114,z+100),2,METAL,4) for a in range(-84,85,28)]; bar(n,(x-88,-114,z+100),(x+88,-114,z+100),3,METAL,5); [bar(n,(x+a,-114,z+100),(x+a,0,z+100),3,METAL,5) for a in (-86,86)]
    inside(n,g,3,325,425,900,BURNED); sides(n,1050,LIGHT); F.rebar(g,16)

def block_b():
    n='Street_Block_B'; g=random.Random(5); op=[(x-137,x+137,425+f*350+50,425+f*350+275) for f in range(2) for x in (-300,0,300)]
    F=Front(n,8,1300,op,lambda x:1190-(x+450)*.42,((250,860,120),),PANEL)
    for a,b,c,d in op:
        if F.solid(a-10,c+60) or F.solid(b+10,c+60): window(n,g,a,b,c,d,0,3,PANEL)
    for f in range(3): F.run(400+f*350,34,24,PANEL)
    for x in (-450,-150,150,450): z=max((k*C for k in range(F.nz) if F.solid(max(-440,min(440,x)),k*C+1)),default=0); a=max(-450,x-16); b=min(450,x+16); z>500 and box(n,(a,-20,380),(b,2,z-30),PANEL,4)
    box(n,(-330,-70,455-40),(40,-24,455+44),METAL,5); box(n,(-316,-75,425),(26,-69,431),LAMP,0); box(n,(-316,-75,483),(26,-69,489),LAMP,0)
    for x,z in ((-230,600),(120,950)): box(n,(x-34,-46,z-10),(x+34,-2,z+40),METAL,4); bar(n,(x,-48,z+15),(x,-44,z+15),17,RUST,8)
    bar(n,(412,-16,380),(412,-16,820),9,RUST,8); inside(n,g,2,350,425,760,BURNED); sides(n,820,PANEL); F.rebar(g,18)

def block_c():
    n='Street_Block_C'; g=random.Random(14); op=[(x-50,x+50,500,675) for x in (-337,-162,162,337)]+[(-387+0,-287,825,1000)]
    F=Front(n,17,1100,op,lambda x:640+max(0,-x-120)*1.35+max(0,x-250)*.8,((40,560,120),),BURNED)
    for a,b,c,d in op:
        if F.solid((a+b)/2,c-20): window(n,g,a,b,c,d,0,1,BURNED)
    F.run(400,24,18,BURNED); F.run(725,22,16,BURNED)
    for x,y,z,a,b in ((70,190,600,24,-14),(260,240,520,-30,8),(-80,300,700,12,22)): box(n,(x-190,y-130,z-13),(x+190,y+130,z+13),BURNED,3,1.,(b,a,g.uniform(-20,20)))
    for k in range(5): x=-380+k*190; bar(n,(x,250,400),(x+g.uniform(-60,60),230,g.uniform(700,1000)),11,RUST,6)
    inside(n,g,1,325,425,560,BURNED); sides(n,560,BURNED); F.rebar(g,26)

def block_d():
    n='Street_Block_D'; g=random.Random(33); op=[(x-37,x+37,z,z+75) for z in range(550,1700,225) for x in (-337,-187,-37,112,262)]
    F=Front(n,29,2050,op,lambda x:1930-max(0,x)*1.1,((-60,1240,130),(300,820,75)),PANEL)
    for a,b,c,d in op:
        if F.solid((a+b)/2,c-20) and F.solid((a+b)/2,d+20): box(n,(a-10,-10,c-10),(b+10,3,c),PANEL,2); [box(n,(a,14,z),(b,24,z+5),METAL,0) for z in range(c+8,d,14)]
    for x in (-425,-112,187,425):
        z=max((k*C for k in range(F.nz) if F.solid(max(-440,min(440,x)),k*C+1)),default=0); a,b=max(-450,x-34),min(450,x+34); z>600 and box(n,(a,-70,380),(b,2,z-90),PANEL,9)
    for z in (480,980,1480): F.run(z,40,30,METAL)
    for x,r in ((-262,13),(-232,8)): bar(n,(x,-24,380),(x,-24,1500),r,RUST,8)
    inside(n,g,4,325,425,1500,BURNED); sides(n,1500,PANEL); F.rebar(g,14)

def wall_trim():
    n='Street_WallTrim'; g=random.Random(4)    # the barrier wall's face is Y=0 and its top is about Z=400
    box(n,(-W/2,-22,0),(W/2,2,58),PANEL,6); box(n,(-W/2,-14,330),(W/2,2,352),METAL,3)
    for x in (-450,-150,150):
        box(n,(x,-26,0),(x+34,2,392),PANEL,6); box(n,(x+6,-32,60),(x+28,-24,120),METAL,3); box(n,(x+6,-32,300),(x+28,-24,345),METAL,3)
    for z,r in ((286,6),(270,4),(258,4)): bar(n,(-W/2,-14,z),(W/2,-14,z),r,(METAL,RUST,METAL)[z%3],6)
    for x,z,w,h in ((-330,110,120,130),(-60,90,90,150),(270,120,150,110)): box(n,(x-w/2,-10,z),(x+w/2,2,z+h),METAL,4); box(n,(x-w/2+12,-14,z+12),(x+w/2-12,-8,z+h-12),PANEL,2)
    box(n,(-20,-44,215),(100,-2,240),METAL,4); box(n,(-10,-40,210),(90,-10,216),LAMP,0)
    p=None                                      # razor wire
    for k in range(0,30*7+1): a=k/7*2*math.pi; q=Vector((-W/2+k/210*W,16+math.cos(a)*27,425+math.sin(a)*27)); p is not None and bar(n,p,q,1.1,METAL,3); p=q
    for x in (-440,-150,150,440): bar(n,(x,16,380),(x,16,455),2.5,RUST,5)

def chunk(n,g,s,at,mat):
    bm=bmesh.new()
    for _ in range(9): bm.verts.new((g.gauss(0,.55)*s,g.gauss(0,.55)*s,g.gauss(0,.38)*s))
    h=bmesh.ops.convex_hull(bm,input=bm.verts); bmesh.ops.delete(bm,geom=[v for v in h['geom_interior'] if isinstance(v,bmesh.types.BMVert)],context='VERTS'); bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    add(n,bm,mat,Matrix.Translation(at))

def road():
    n='Street_Road'; g=random.Random(52)       # Z=0 is the top of the asphalt
    for k in range(6):                          # the tram line to Transit North
        x=-W/2+k*150; tilt=lambda: (g.uniform(-.7,.7),g.uniform(-.5,.5),0)
        for a,b in ((52,97),(103,197),(203,248)):
            if g.random()<.9: box(n,(x+2,a,-14),(x+148,b,g.uniform(.5,3)),PANEL,2.5,1.,tilt())
    for y in (100,200): box(n,(-W/2,y-3.5,-8),(W/2,y+3.5,6),METAL,1.2); box(n,(-W/2,y-9,-8),(W/2,y-5,3),METAL,0)
    def worn(x0,x1,y0,y1):                      # paint with pieces missing
        x=x0
        while x<x1-6: w=min(g.uniform(14,60),x1-x); g.random()<.82 and box(n,(x,y0+g.uniform(0,3),-2),(x+w-g.uniform(.5,5),y1-g.uniform(0,3),1.3),LIGHT,0); x+=w
    for x in (-380,-80,220): worn(x,x+170,-122,-108)
    for y in (-305,300): worn(-W/2,W/2,y-6,y+6)
    for x,y in ((-210,-40),(265,-215)): bar(n,(x,y,-6),(x,y,1.6),34,METAL,18); bar(n,(x,y,-6),(x,y,2.4),27,RUST,18); [box(n,(x-20,y+a-1.5,0),(x+20,y+a+1.5,3.4),METAL,0) for a in (-15,-5,5,15)]
    for x in (-300,150):
        for y in (-330,330): box(n,(x-45,y-15,-6),(x+45,y+15,.8),METAL,1); [box(n,(x-40+a,y-11,0),(x-36+a,y+11,2.2),RUST,0) for a in range(0,80,9)]
    for x,y,r in ((-120,-220,95),(330,-20,70),(60,20,48),(-380,30,60),(150,-290,55)):
        bm=bmesh.new(); v=[bm.verts.new((x+math.cos(a/11*6.283)*r*g.uniform(.6,1.15),y+math.sin(a/11*6.283)*r*g.uniform(.45,.8),0)) for a in range(11)]; f=bm.faces.new(v); e=bmesh.ops.extrude_face_region(bm,geom=[f]); [setattr(q,'co',q.co+Vector((0,0,1.1))) for q in e['geom'] if isinstance(q,bmesh.types.BMVert)]; bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(n,bm,BURNED)
    for _ in range(70): s=g.choice((2.5,3,4,5,7,10)); chunk(n,g,s,(g.uniform(-440,440),g.uniform(-330,330),s*.2),g.choice((PANEL,PANEL,BURNED,LIGHT)))

def rubble():
    n='Street_Rubble'; g=random.Random(77)     # a strip against the wall, thickest at Y=0
    for k in range(120):
        d=g.random()**1.7; s=g.choice((7,9,12,16,22,30,44))*(1.15-d*.8); chunk(n,g,s,(g.uniform(-W/2+30,W/2-30),-d*250,s*.18+max(0,(1-d*3))*g.uniform(0,34)),g.choice((LIGHT,PANEL,PANEL,BURNED)))
    for k in range(9): x=g.uniform(-400,400); y=g.uniform(-150,-10); a=g.uniform(0,3.14); l=g.uniform(40,120); bar(n,(x,y,8),(x+math.cos(a)*l,y+math.sin(a)*l*.4,g.uniform(6,60)),1.8,RUST,4)
    for k in range(5): x=g.uniform(-380,380); y=g.uniform(-190,-40); box(n,(x-60,y-9,4),(x+60,y+9,10),METAL,1,1.,(g.uniform(-8,8),g.uniform(-10,4),g.uniform(-70,70)))

block_a(); block_b(); block_c(); block_d(); wall_trim(); road(); rubble()
objs=export('street.json.gz','/Game/Ashes/Environment/Street',SLOTS)
if not ARGS: sys.exit(0)

P=Preview(objs,[((.235,.238,.236),.9),((.165,.168,.166),.9),((.06,.055,.05),.95),((.085,.088,.094),.6,.7),((.062,.03,.018),.9),((.1,.13,.15),.2),((1.,.5,.16),.5,0,14.)])
right='DABCA'; left='BACDB'
for k in range(5):
    x=-1550+900*k; P.put('Street_Road',(x,0,-30)); P.put('Street_Block_'+right[k],(x,1075,-50)); P.put('Street_Block_'+left[k],(x,-1125,-50),180)
    for s,y in ((1,919),(-1,-989)): P.put('Street_WallTrim',(x,y,-50),0 if s>0 else 180); P.put('Street_Rubble',(x,y,-50),0 if s>0 else 180)
P.slab((-3000,919,-50),(3000,1000,385),1); P.slab((-3000,-1070,-50),(3000,-989,317),1); P.slab((-6000,-6000,-60),(9000,6000,-50),P.mat((.05,.051,.055),.8)); P.slab((-3000,-350,-60),(3000,350,-30),P.mat((.036,.037,.041),.75)); [P.slab((-3000,y-20,-60),(3000,y+20,-18),1) for y in (-370,370)]
P.sun(-32,-160,9.,(1.,.89,.76)); P.render(os.path.join(ARGS[0],'street.png'),(-1380,-120,210),(1500,-120,330),(800,450),((.45,.55,.7),.8),20,16,-.3)
