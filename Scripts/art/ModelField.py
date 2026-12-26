"""Models the churned ground, parapets, wire and shattered trees of the open battlefield.

    blender -b --factory-startup -P Scripts/art/ModelField.py [-- preview folder]

Writes Scripts/art/field.json.gz for Scripts/AuthorModelledMeshes.py. AHHallShell.cpp places the
pieces; its spacing has to match W here. Z=0 is the flat ground the player really stands on.
"""
import bmesh,math,os,random,sys
from mathutils import Matrix,Vector
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import INST,Preview,add,bar,box,chunk,export
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
MUD,BAG,STEEL,RUST,CHAR,STONE=range(6)
SLOTS=[['Mud',INST+'MI_Erebus_Mud'],['Bag',INST+'MI_Erebus_Sandbag'],['Steel',INST+'MI_Erebus_Steel_Dark'],['Rust',INST+'MI_Erebus_Rust'],['Charred',INST+'MI_Erebus_Concrete_Burned'],['Stone',INST+'MI_Erebus_Concrete_Panels']]
W=900.

def height(x,y):
    """repeats every W in both directions, so neighbouring squares meet"""
    u,v=x/W*2*math.pi,y/W*2*math.pi
    h=math.sin(2*u+1.3*math.sin(v))+.8*math.sin(3*v+math.sin(2*u)+2)+.6*math.sin(5*u-2*v+1)+.5*math.sin(4*v+3*u)+.35*math.sin(9*u+7*v)
    return 3.2+h*3.4
def ground(n,seed,edge):
    g=random.Random(seed); N=22; bm=bmesh.new(); V={}
    for i in range(N+1):
        for k in range(N+1):
            x,y=-W/2+i*W/N,-W/2+k*W/N; z=height(x,y)
            if edge: t=min(1,(y+W/2)/220); z=z*t-3*(1-t)      # fades out towards the vehicle lane
            V[i,k]=bm.verts.new((x,y,z))
    for i in range(N):
        for k in range(N): bm.faces.new((V[i,k],V[i+1,k],V[i+1,k+1],V[i,k+1]))
    add(n,bm,MUD)
    for _ in range(46):
        s=g.choice((4,5,7,9,12,18,26)); x,y=g.uniform(-420,420),g.uniform(-300 if edge else -430,430); chunk(n,g,s,(x,y,height(x,y)+s*.1),g.choice((MUD,MUD,STONE,CHAR)))
    for _ in range(5): x,y=g.uniform(-380,380),g.uniform(-250,380); a=g.uniform(0,3.14); l=g.uniform(50,150); bar(n,(x,y,height(x,y)),(x+math.cos(a)*l,y+math.sin(a)*l,g.uniform(8,55)),g.choice((2,3,6)),g.choice((RUST,CHAR)),5)

def bag(n,g,x,y,z,yaw):
    bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=2,radius=1.)
    for v in bm.verts:       # a soft box, flattened by the ones above it
        c=v.co; v.co=Vector([math.copysign(abs(a)**.62,a) for a in c]); v.co=Vector((v.co.x*33,v.co.y*18,v.co.z*9.5-1.5*(1-abs(c.x))))
    add(n,bm,BAG,Matrix.Translation((x,y,z))@Matrix.Rotation(yaw,4,'Z')@Matrix.Rotation(g.uniform(-.05,.05),4,'X'))
def parapet():
    n='Field_Parapet'; g=random.Random(9)      # the side to shelter behind is +Y
    for r in range(5):
        for k in range(15 if r<4 else 9):
            if r>=3 and g.random()<.16: continue
            bag(n,g,-W/2+32+k*60+(30 if r%2 else 0)+g.uniform(-3,3),g.uniform(-3,3)+r*3,9+r*17.5,g.uniform(-.09,.09))
    for x in range(-420,421,140): bar(n,(x,34,-5),(x,38,112+g.uniform(-14,10)),4.5,RUST,6)
    for x in range(-440,440,110):
        if g.random()<.85: box(n,(x,30,0),(x+106,34,92),STEEL,0,1.,(g.uniform(-3,3),0,0)); [box(n,(x+a,27.5,2),(x+a+7,30.5,90),STEEL,0) for a in range(8,100,18)]
    for x in (-330,120,300): box(n,(x-34,52,0),(x+34,92,34),RUST,2,1.,(0,0,g.uniform(-14,14)))
    for _ in range(24): s=g.choice((5,8,12,17)); chunk(n,g,s,(g.uniform(-440,440),g.uniform(-95,-24),s*.2),g.choice((MUD,STONE)))

def wire():
    n='Field_Wire'; g=random.Random(12)
    for k in range(7): x=-W/2+k*150; bar(n,(x,g.uniform(-6,6),-5),(x+g.uniform(-9,9),g.uniform(-9,9),105),2.6,RUST,5); k<6 and [bar(n,(x,0,z),(x+150,0,z+g.uniform(-8,8)),.8,STEEL,3) for z in (34,68,98)]
    for y,z,r in ((-34,34,34),(34,34,34),(0,84,30)):
        p=None; T=26
        for k in range(T*8+1): a=k/8*2*math.pi; q=Vector((-W/2+k/(T*8)*W,y+math.cos(a)*r,z+math.sin(a)*r)); p is not None and bar(n,p,q,.9,STEEL,3); p=q

def tree(n,seed,h):
    g=random.Random(seed); p=Vector((0,0,-10)); d=Vector((g.uniform(-.12,.12),g.uniform(-.12,.12),1)); r=24; K=9; bm=bmesh.new(); rings=[]
    for s in range(8):
        rings.append([bm.verts.new(p+Vector((math.cos(a/K*6.283)*r*g.uniform(.82,1.15),math.sin(a/K*6.283)*r*g.uniform(.82,1.15),0))) for a in range(K)])
        p=p+d*(h/7); d=(d+Vector((g.uniform(-.1,.1),g.uniform(-.1,.1),0))); r*=.89
    for v in rings[-1]: v.co.z+=g.choice((-26,-8,10,34,62))          # splintered where the shell cut it
    for a,b in zip(rings,rings[1:]):
        for i in range(K): bm.faces.new((a[i],a[(i+1)%K],b[(i+1)%K],b[i]))
    c=bm.verts.new(sum((v.co for v in rings[-1]),Vector())/K-Vector((0,0,22))); [bm.faces.new((rings[-1][i],rings[-1][(i+1)%K],c)) for i in range(K)]
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); tops=[sum((v.co for v in q),Vector())/K for q in rings]; add(n,bm,CHAR)
    for k in range(4):
        q=tops[g.randrange(3,7)]; a=g.uniform(0,6.283); l=g.uniform(60,150); e=q+Vector((math.cos(a)*l,math.sin(a)*l,l*g.uniform(.25,.8))); bar(n,q,e,6,CHAR,6); bar(n,e,e+Vector((math.cos(a+.6)*l*.5,math.sin(a+.6)*l*.5,l*.5)),3,CHAR,5)
    for k in range(5): a=k/5*6.283+g.uniform(-.3,.3); bar(n,(math.cos(a)*14,math.sin(a)*14,16),(math.cos(a)*62,math.sin(a)*62,-6),8,CHAR,6)

def crater():
    """A shell hole. The ground cannot be dug into, so the thrown-up rim makes the bowl."""
    n='Field_Crater'; g=random.Random(23); K,R=44,300.; prof=((0,.8),(.16,1.),(.30,2.2),(.42,6.),(.52,13.),(.60,19.),(.67,20.),(.76,14.),(.87,6.),(1.,-3.)); burn,mud=bmesh.new(),bmesh.new()
    wob=[1+.10*math.sin(3*k/K*6.283+1)+.07*math.sin(5*k/K*6.283+2)+.05*math.sin(11*k/K*6.283)+g.uniform(-.03,.03) for k in range(K)]
    def P(i,k): q,z=prof[i]; r=q*R*(1+(wob[k%K]-1)*min(1,q*1.6)); a=k/K*6.283; f=1+.35*math.sin(4*a+1)+.2*math.sin(9*a); return (math.cos(a)*r,math.sin(a)*r,z*(f if 3<z else 1))
    for bm,A,B in ((burn,0,5),(mud,5,9)):
        V={(i,k):bm.verts.new(P(i,k)) for i in range(max(A,1),B+1) for k in range(K)}
        for i in range(max(A,1),B):
            for k in range(K): bm.faces.new((V[i,k],V[i+1,k],V[i+1,(k+1)%K],V[i,(k+1)%K]))
        if A==0: c=bm.verts.new(P(0,0)); [bm.faces.new((c,V[1,k],V[1,(k+1)%K])) for k in range(K)]
    add(n,burn,CHAR); add(n,mud,MUD)
    for _ in range(70):       # thrown out, thinner the farther it went
        a=g.uniform(0,6.283); d=R*(.5+abs(g.gauss(0,.42))); s=g.choice((4,5,7,9,13,19)); chunk(n,g,s,(math.cos(a)*d,math.sin(a)*d,(16 if d<R*.7 else 3)+s*.05),g.choice((MUD,MUD,CHAR,STONE)))

crater(); ground('Field_Ground',3,False); ground('Field_Edge',8,True); parapet(); wire(); tree('Field_Tree_A',4,430); tree('Field_Tree_B',19,300)
objs=export('field.json.gz','/Game/Ashes/Environment/Field',SLOTS)
if not ARGS: sys.exit(0)
P=Preview(objs,[((.036,.03,.024),.8),((.105,.094,.072),.95),((.085,.088,.094),.6,.7),((.062,.03,.018),.9),((.06,.055,.05),.95),((.165,.168,.166),.9)])
for i in range(6):
    for s in (-1,1): P.put('Field_Edge',(6750+900*i,s*900,-50),0 if s>0 else 180); P.put('Field_Ground',(6750+900*i,s*1800,-50),0 if s>0 else 180)
for x,y,a in ((6850,-1350,90),(7900,1250,90),(8650,-1250,82),(8950,1350,95)): P.put('Field_Parapet',(x,y,-50),a); P.put('Field_Wire',(x+260,y,-50),a+3)
[P.put('Field_Crater',(x,y,-50),k*70) for k,(x,y) in enumerate(((7050,-330),(8300,150)))]
for k,(x,y) in enumerate(((6700,850),(7300,-1000),(7600,1500),(8200,-900),(8350,1050),(9000,-1600),(9400,900),(7050,1650))): P.put('Field_Tree_'+'AB'[k%2],(x,y,-50),k*77)
P.slab((3000,-6000,-60),(20000,6000,-50),0); P.sun(-32,-160,9.,(1.,.89,.76)); P.render(os.path.join(ARGS[0],'field.png'),(6200,-520,130),(8200,-700,60),(800,450),((.45,.55,.7),.8),20,16,.6)
