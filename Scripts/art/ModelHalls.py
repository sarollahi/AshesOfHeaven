"""Models the Cathedral's great hall and the station roof as repeating bays.

    blender -b --factory-startup -P Scripts/art/ModelHalls.py [-- preview folder [cathedral|approach|station]]

Writes Scripts/art/halls.json.gz for Scripts/AuthorModelledMeshes.py. AHHallShell.cpp places the bays;
its spacing has to match PITCH and STATION here.
"""
import bmesh,math,os,random,sys
from mathutils import Matrix,Vector
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import INST,Preview,add,bar,box,chunk,export,letters,strip
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
STONE,METAL,GLOW,PANEL,LAMP,LAMPED,PAPER=range(7)      # LAMPED: the yellow warning tiles
SLOTS=[['Stone',INST+'MI_Erebus_RuinDark'],['Metal',INST+'MI_Erebus_Steel_Dark'],['Glow',INST+'MI_EmissiveGlyph_Cyan'],['Panel',INST+'MI_Erebus_Concrete_Panels'],['Lamp',INST+'MI_FireGlow_Orange'],['Warning',INST+'MI_Erebus_Sandbag'],['Paper',INST+'MI_Erebus_Concrete_Light']]
PITCH=900.; STATION=800.; DECK=800.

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

def stair():
    """The way up to the front. X=0 is the bottom; the player really walks a straight ramp through the middle of the steps."""
    n='Cathedral_Stair'; L,R,N=2600.,840.,52; at=lambda x: x/L*R; w=L/N
    for k in range(N):
        x=k*w; z=at(x+w/2); box(n,(x,-300,z-90),(x+w+4,300,z),STONE,0); box(n,(x-1.5,-292,z-5),(x+5,292,z+1),METAL,0)
        if k%3==1:
            for y in (-250,250): box(n,(x+14,y-9,z-2),(x+38,y+9,z+1.4),GLOW,0)
    for k in range(13):
        x=k*200; box(n,(x,-298,-1550),(x+200,298,at(x)-30),STONE,0)
        for s in (-1,1):
            a,b=sorted((s*300,s*372)); box(n,(x-1,a,-1550),(x+201,b,at(x+200)+64),STONE,9); a,b=sorted((s*294,s*304)); box(n,(x+16,a,at(x)+18),(x+184,b,at(x)+44),METAL,2)
    for k in range(6):
        x=60+k*480; z=at(x)
        for s in (-1,1):
            a,b=sorted((s*290,s*440)); box(n,(x-70,a,-1550),(x+70,b,z+330),STONE,14,.94); a,b=sorted((s*280,s*452)); box(n,(x-82,a,z+300),(x+82,b,z+352),METAL,8)
            a,b=sorted((s*284,s*294)); box(n,(x-7,a,z+70),(x+7,b,z+262),GLOW,0)

def deck(n,half,seed):
    """8 m of walkway. Z=0 is the solid deck that BuildCathedralSpatialRoute makes."""
    g=random.Random(seed); L=DECK; box(n,(-L/2,-half-20,-52),(L/2,half+20,-5),METAL,0)
    for k in range(4):
        x=-L/2+k*L/4
        rows=((4,98),(104,200),(203,half-4)) if half<400 else ((4,98),(104,250),(253,398),(404,half-4))
        for lo,hi in rows:
            for s in (-1,1):
                a,b=sorted((s*lo,s*hi)); m=g.uniform(.35,.65)*L/4
                for x0,x1 in ((x+1.5,x+m-1.5),(x+m+1.5,x+L/4-1.5)): box(n,(x0,a,-6),(x1,b,1.5+g.uniform(0,1.6)),STONE,3,1.,(g.uniform(-.25,.25),g.uniform(-.25,.25),0))
    for s in (-1,1):
        for y in ((101,) if half<400 else (101,401)):      # light runs in the joints, broken here and there
            x=-L/2
            while x<L/2-8: w=min(g.choice((90,140,210)),L/2-x); g.random()<.82 and box(n,(x,s*y-1.6,0),(x+w-6,s*y+1.6,3.4),GLOW,0); x+=w
        a,b=sorted((s*half,s*(half+44))); box(n,(-L/2,a,-6),(L/2,b,24),STONE,5); a,b=sorted((s*(half+4),s*(half+40))); box(n,(-L/2,a,98),(L/2,b,114),STONE,5)
        a,b=sorted((s*(half+10),s*(half+34))); box(n,(-L/2,a,84),(L/2,b,92),METAL,2)
        for k in range(4):
            x=-L/2+100+k*200; a,b=sorted((s*(half-4),s*(half+50))); box(n,(x-24,a,0),(x+24,b,126),STONE,6); a,b=sorted((s*(half-7),s*(half-3))); box(n,(x-3,a,34),(x+3,b,96),GLOW,0)
            for d in (-68,-46,46,68): a,b=sorted((s*(half+16),s*(half+28))); box(n,(x+d-5,a,20),(x+d+5,b,88),METAL,1)
        a,b=sorted((s*(half+20),s*(half+52))); box(n,(-L/2,a,-150),(L/2,b,-4),STONE,8)
        for x in (-300,-100,100,300): a,b=sorted((s*(half-90),s*(half+66))); box(n,(x-30,a,-210),(x+30,b,-60),STONE,12,.8)
    for x in (-200,200): box(n,(x-34,-half,-190),(x+34,half,-52),METAL,6)

def rail_end():
    """closes the edge where the narrow walkway opens into the chamber, on the +Y side"""
    n='Cathedral_RailEnd'
    box(n,(-22,300,-6),(22,644,24),STONE,5); box(n,(-18,300,98),(18,644,114),STONE,5); box(n,(-12,310,84),(12,640,92),METAL,2)
    for y in (330,620): box(n,(-27,y-24,0),(27,y+24,126),STONE,6)
    for y in range(376,590,24): box(n,(-6,y-5,20),(6,y+5,88),METAL,1)

def station_floor():
    """8 m of worn tiles. Z=0 is the authored slab the player walks on."""
    n='Station_Floor'; g=random.Random(31); T=100
    for i in range(8):
        for k in range(14):
            x,y=-400+i*T,-700+k*T; r=g.random()
            if r<.055:        # gone, only grit left
                for _ in range(4): s=g.choice((4,6,9)); chunk(n,g,s,(x+g.uniform(10,90),y+g.uniform(10,90),s*.2),PANEL)
                continue
            warn=k in (3,10); z=1.6+g.uniform(0,.9); tilt=(g.uniform(-.5,.5),g.uniform(-.5,.5),g.uniform(-.4,.4)) if r<.75 else (g.uniform(-2,2),g.uniform(-2,2),g.uniform(-2.5,2.5))
            box(n,(x+1.2,y+1.2,-5),(x+T-1.2,y+T-1.2,z),LAMPED if warn else (PANEL if r<.8 else STONE),1.6,1.,tilt)
            if warn: [box(n,(x+14+a*24-4,y+14,z-.4),(x+14+a*24+4,y+86,z+.9),PANEL,0) for a in range(4)]
    for y in (-150,150): box(n,(-400,y-5,-4),(400,y+5,3.2),METAL,1)      # drain covers along the way through
    for _ in range(60): s=g.choice((3,4,5,7,10,15)); chunk(n,g,s,(g.uniform(-395,395),g.uniform(-690,690),2+s*.2),g.choice((PANEL,STONE,METAL)))
    for _ in range(26):       # paper and thin sheet, lying almost flat
        x,y=g.uniform(-380,380),g.uniform(-680,680); w,h=g.choice(((10,15),(15,21),(24,34),(40,26))); box(n,(x,y,2.8),(x+w,y+h,3.2),PAPER,0,1.,(g.uniform(-2,2),g.uniform(-2,2),g.uniform(0,180)))
    for _ in range(3):        # what people left behind
        x,y=g.uniform(-340,340),g.choice((-1,1))*g.uniform(360,620); a=g.uniform(0,180); box(n,(x-30,y-19,3),(x+30,y+19,27),STONE,5,.94,(0,0,a)); bar(n,(x-8,y,27),(x-8,y,33),1.5,METAL,5); bar(n,(x+8,y,27),(x+8,y,33),1.5,METAL,5); bar(n,(x-8,y,33),(x+8,y,33),1.8,METAL,5)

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

# What people used the station for. Everything stands on Z=0; what belongs on a wall is modelled for
# the +Y side, its face towards -Y.
def bench():
    n='Station_Bench'; W=150
    for x in (-120,0,120):
        box(n,(x-4,-30,0),(x+4,30,5),METAL,1.5); box(n,(x-4,-5,4),(x+4,5,40),METAL,1.5); box(n,(x-3,-27,36),(x+3,27,42),METAL,1.5); box(n,(x-3,20,40),(x+3,27,92),METAL,1.5,1.,(-10,0,0))
    for y in (-24,-13,-2,9,20): box(n,(-W,y-4.4,42),(W,y+4.4,45.4),PANEL,1.2)
    for z,y in ((56,27.5),(67,29.5),(78,31.5),(89,33.5)): box(n,(-W,y-1.8,z-4.4),(W,y+1.8,z+4.4),PANEL,1.2,1.,(-10,0,0))
    for x in (-148,-60,60,148): box(n,(x-2.4,-26,60),(x+2.4,22,63),METAL,1); box(n,(x-2.4,-26,44),(x+2.4,-22,62),METAL,1)

def ticket_machine():
    n='Station_TicketMachine'
    box(n,(-46,-36,0),(46,36,10),METAL,2); box(n,(-44,-34,8),(44,34,206),PANEL,5); box(n,(-47,-38,198),(47,36,222),METAL,3)
    box(n,(-38,-36.5,112),(38,-30,178),METAL,2); box(n,(-33,-37.4,118),(33,-35,172),LAMP,0)           # the screen
    for k in range(4): box(n,(-30,-38,124+k*12),(30-(k*13)%27,-36.8,129+k*12),METAL,0)
    box(n,(-38,-37,70),(-4,-30,102),METAL,2); box(n,(4,-37,70),(38,-30,102),METAL,2); box(n,(-30,-38,84),(-12,-36,87),LAMP,0)
    for i in range(3):
        for k in range(4): box(n,(10+i*8,-39,74+k*6.5),(15.5+i*8,-36,78.5+k*6.5),PANEL,.6)
    box(n,(-34,-42,38),(34,-30,60),METAL,3); box(n,(-28,-43,42),(28,-38,54),STONE,1); letters(n,'TICKETS',12,2,(0,-39,204),LAMP)

def ticket_gate():
    n='Station_TicketGate'       # one lane of the barrier, 90 cm to the next
    box(n,(-70,-13,0),(70,13,8),METAL,2); box(n,(-66,-11,6),(66,11,96),PANEL,4); box(n,(-72,-14,94),(72,14,104),METAL,4)
    for s in (-1,1): box(n,(s*52-13,-9,103.4),(s*52+13,9,105.4),LAMP,0); box(n,(s*66.6-1,-7,60),(s*66.6+1,7,84),LAMP,0)
    box(n,(-20,10,30),(20,34,92),METAL,2,1.,(0,0,0)); box(n,(-24,-15,22),(24,-9,96),METAL,2)

def route_map():
    n='Station_RouteMap'; W,H=190,104      # hangs on a wall, Z=0 is its lower edge
    box(n,(-W,-9,0),(W,3,2*H),METAL,3); box(n,(-W+9,-11,9),(W-9,-7,2*H-34),STONE,1); box(n,(-W+9,-11,2*H-28),(W-9,-7,2*H-9),PANEL,1)
    letters(n,'EREBUS TRANSIT   ROUTE MAP',11,1.6,(W-18,-11.4,2*H-24),METAL,'LEFT')
    g=random.Random(77); P=lambda x,z:Vector((x,-11.6,z))
    lines=[[(-168,40),(-90,40),(-40,90),(40,90),(96,146),(168,146)],[(-168,120),(-104,120),(-60,76),(10,76),(60,26),(168,26)],[(-130,160),(-130,96),(-86,52),(-86,18)],[(-20,164),(-20,112),(34,58),(34,16)],[(120,166),(120,84),(76,40),(-10,40),(-52,18)],[(-168,82),(-20,82),(24,126),(168,126)]]
    for k,line in enumerate(lines):
        for (x0,z0),(x1,z1) in zip(line,line[1:]):
            d=Vector((x1-x0,0,z1-z0)); m=int(d.length//24); bar(n,P(x0,z0),P(x1,z1),1.5 if k<2 else 1.,LAMP if k in (0,3) else PAPER,6)
            for i in range(m+1):
                c=P(x0,z0)+d*((i+g.uniform(.2,.6))/(m+1)); box(n,(c.x-2.3,-13.4,c.z-2.3),(c.x+2.3,-11,c.z+2.3),PAPER,.8)
    for k in range(9): box(n,(-W+16,-11.8,20+k*15),(-W+16+g.uniform(16,34),-10.6,24+k*15),PAPER,0)
    for s in (-1,1): bar(n,(s*150,-24,2*H+14),(s*150,0,2*H+2),2,METAL,6)
    box(n,(-166,-30,2*H+9),(166,-20,2*H+17),METAL,2); box(n,(-160,-28,2*H+7),(160,-22,2*H+10),LAMP,0)

def name_wall():
    n='Station_NameWall'; W=196            # also on a wall
    for z,h in ((0,64),(76,86),(174,118)):
        box(n,(-W,-7,z),(W,3,z+h),METAL,3); box(n,(-W+5,-12,z+5),(W-5,-6,z+h-5),STONE,2)
    letters(n,'EREBUS',74,5,(0,-13.5,174+24),PAPER); letters(n,'TRANSIT STATION',29,4,(0,-13.5,76+29),PAPER); letters(n,'NORTH LINE',24,3,(-20,-13,21),PAPER)
    for k in range(5): box(n,(W-30-k*15,-13.4,18),(W-22-k*15,-11.6,46),LAMP,0,1.,(0,28,0))
    for z in (70,168): box(n,(-W,-15,z-3),(W,2,z+3),METAL,1.5)

def luggage():
    n='Station_Luggage'
    def case(x,y,yaw,w,d,h,mat,tip=False):
        a=math.radians(yaw); R=lambda u,v:(x+u*math.cos(a)-v*math.sin(a),y+u*math.sin(a)+v*math.cos(a))
        if tip: w,d,h=w,h,d
        c=R(0,0); box(n,(c[0]-w/2,c[1]-d/2,3),(c[0]+w/2,c[1]+d/2,3+h),mat,5,1.,(0,0,yaw))
        for u in (-w*.3,w*.3): c=R(u,0); box(n,(c[0]-2.4,c[1]-d/2-1,2.5),(c[0]+2.4,c[1]+d/2+1,3.8+h),METAL,.8,1.,(0,0,yaw))
        if not tip:
            for u in (-9,9): p=R(u,d*.3); bar(n,(p[0],p[1],h),(p[0],p[1],h+34),1.1,METAL,6)
            p,q=R(-10,d*.3),R(10,d*.3); bar(n,(p[0],p[1],h+34),(q[0],q[1],h+34),1.7,METAL,6)
            for u in (-w*.36,w*.36): p=R(u,0); bar(n,(p[0],p[1]-4,2.6),(p[0],p[1]+4,2.6),2.6,METAL,8)
    case(0,0,12,46,26,70,STONE); case(62,-18,-38,40,24,58,LAMPED); case(-74,34,64,66,28,46,PANEL,True); case(20,-78,-8,58,22,40,STONE,True)
    g=random.Random(5)
    bm=bmesh.new(); bmesh.ops.create_icosphere(bm,subdivisions=2,radius=1.)
    for v in bm.verts: v.co=Vector((v.co.x*34,v.co.y*17,max(-.72,v.co.z)*16*(1+.18*math.sin(v.co.x*6))))
    add(n,bm,LAMPED,Matrix.Translation((-58,-52,14)))
    for _ in range(9): x,y=g.uniform(-60,70),g.uniform(-130,-70); box(n,(x,y,.4),(x+g.uniform(16,38),y+g.uniform(12,30),2.6),g.choice((PAPER,STONE,PAPER)),.6,1.,(g.uniform(-3,3),g.uniform(-3,3),g.uniform(0,180)))

bench(); ticket_machine(); ticket_gate(); route_map(); name_wall(); luggage()
pier(); wall(); vault(); slab(); endwall('Cathedral_Front',380,1000); endwall('Cathedral_End',670,900); stair(); deck('Cathedral_Deck',300,5); deck('Cathedral_DeckWide',600,8); rail_end(); station_floor(); station_roof(); station_portal()
objs=export('halls.json.gz','/Game/Ashes/Environment/Halls',SLOTS)
if not ARGS: sys.exit(0)

which=ARGS[1] if len(ARGS)>1 else 'cathedral'
P=Preview(objs,[((.105,.108,.115),.9),((.085,.088,.094),.6,.6),((.45,.75,1.),.5,0,3. if which=='station' else 9.),((.165,.168,.166),.85),((1.,.5,.16),.5,0,14.),((.3,.2,.05),.9),((.235,.238,.236),.9)])
if which=='cathedral':
    for k in range(7):
        x=14200+900*k
        for s in (-1,1): P.put('Cathedral_Pier',(x,s*1050,790),0 if s>0 else 180); P.put('Cathedral_Wall',(x+450,s*1240,790),0 if s>0 else 180)
        P.put('Cathedral_Vault',(x,0,790))
    P.put('Cathedral_End',(19950,0,790)); P.put('Cathedral_Front',(13950,0,790),180)
    for x,y,z in ((15350,430,3500),(16700,-470,3300),(17950,480,3700)): P.put('Cathedral_HangingSlab',(x,y,z))
    for k in range(4): P.put('Cathedral_Deck',(14400+800*k,0,790),180*(k%2)); P.put('Cathedral_DeckWide',(17600+800*k,0,790),180*(k%2))
    for a in (0,180): P.put('Cathedral_RailEnd',(17185,0,790),a)
    for k in range(6): P.lamp((14650+900*k,0,3300),4.e7,(.55,.75,1.),200)
    cam,aim,size=(14500,-60,960),(19950,0,2050),(560,700)
elif which=='approach':
    P.put('Cathedral_Stair',(11400,0,-50)); P.put('Cathedral_Front',(13950,0,790),180); P.slab((9000,-4000,-60),(11450,4000,-50),0)
    for s in (-1,1): P.put('Cathedral_Pier',(14200,s*1050,790),0 if s>0 else 180); P.slab((13900,s*1050-300,790),(14500,s*1050+300,9000),0)
    for x in (14700,15900): P.lamp((x,0,2600),6.e7,(.55,.75,1.),200)
    P.sun(-32,-160,4.,(1.,.89,.76)); cam,aim,size=(10700,-90,130),(13950,0,900),(620,460)
else:
    for k in range(5): P.put('Station_Roof',(2550+800*k,0,0)); P.lamp((2550+800*k,0,840),9.e6,(1.,.62,.3),100)
    for k in range(5): P.put('Station_Floor',(2550+800*k,0,-22),180*(k%2))
    P.put('Station_Portal',(2150,0,0)); P.put('Station_Portal',(6150,0,0),180); P.slab((-500,-3000,-60),(7000,3000,-50),3)
    for s in (-1,1): P.slab((2150,s*780-40,-50),(6150,s*780+40,600),3)
    cam,aim=((2350,-120,115),(5200,60,360)) if len(ARGS)<3 else ((300,-150,120),(2400,0,520)); size=(760,428)
P.render(os.path.join(ARGS[0],which+('2' if len(ARGS)>2 else '')+'.png'),cam,aim,size)
