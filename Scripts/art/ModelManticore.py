"""Models Ivo's armoured carrier: hull, turret, gun and one wheel.

    blender -b --factory-startup -P Scripts/art/ModelManticore.py [-- preview folder]

Writes Scripts/art/manticore.json.gz for Scripts/AuthorModelledMeshes.py. X is forward, the hull stands
on Z 0 and is 600 long; turret, gun and wheel have their own turning points as origin. "Half the armor
is missing": the left side shows its ribs and burned plates where the right side still has its armour.
"""
import os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import *
import random
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
PAINT,DARK,RUBBER,BURNED,RUST,LAMP,GLASS=range(7)
SLOTS=[['Paint',INST+'MI_Erebus_Steel_Olive'],['Dark',INST+'MI_Erebus_Steel_Dark'],['Rubber',INST+'MI_Erebus_Rubber'],['Burned',INST+'MI_Erebus_Steel_Scorched'],['Rust',INST+'MI_Erebus_Rust'],['Lamp',INST+'MI_FireGlow_Orange'],['Glass',INST+'MI_Erebus_Glass_Damaged']]
HULL,TURRET,GUN,WHEEL='Manticore_Hull','Manticore_Turret','Manticore_Gun','Manticore_Wheel'

def loft(n,rings,mat,bev=3.,caps=True):
    """joins rings of equally many points"""
    bm=bmesh.new(); V=[[bm.verts.new(p) for p in r] for r in rings]; K=len(rings[0])
    for a,b in zip(V,V[1:]):
        for i in range(K): bm.faces.new((a[i],a[(i+1)%K],b[(i+1)%K],b[i]))
    if caps: bm.faces.new(V[0]); bm.faces.new(V[-1])
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bevel(bm,bev,18); add(n,bm,mat)
def plate(n,corners,t,mat,bev=1.2):
    """a flat plate of thickness t standing out from four or more corners"""
    c=[Vector(p) for p in corners]; k=(c[1]-c[0]).cross(c[2]-c[0]).normalized()*t; loft(n,[c,[p+k for p in c]],mat,bev)
def bolts(n,a,b,count,out,mat=DARK,r=1.9):
    a,b,out=Vector(a),Vector(b),Vector(out)
    for i in range(count): p=a.lerp(b,(i+.5)/count); bar(n,p,p+out,r,mat,6)

# Lower hull: a boat shape with a sharp nose, seen in cross-sections from back to front.
def section(x,wb,wm,wt,zb,zm,zt): return [(x,-wb,zb),(x,wb,zb),(x,wm,zm),(x,wt,zt),(x,-wt,zt),(x,-wm,zm)]
loft(HULL,[section(-292,58,88,74,72,112,168),section(-270,64,96,80,58,110,182),section(120,64,96,80,56,110,182),section(206,60,92,70,64,112,160),section(296,40,62,52,88,112,122)],PAINT,3.5)
# Sponsons over the wheels
for s in (-1,1):
    loft(HULL,[[(-280,s*78,118),(-280,s*122,118),(-280,s*122,132),(-280,s*100,166),(-280,s*76,166)],[(168,s*78,118),(168,s*122,118),(168,s*122,132),(168,s*100,166),(168,s*76,166)],[(236,s*70,112),(236,s*108,112),(236,s*108,118),(236,s*92,132),(236,s*68,132)]],PAINT if s<0 else BURNED,2.5)
    for x in (-186,-62,62,186):       # arches
        for k in range(8):
            a,b=[math.pi*(.04+.92*q/8) for q in (k,k+1)]; r=56
            plate(HULL,[(x+math.cos(a)*r,s*84,48+math.sin(a)*r*1.18),(x+math.cos(b)*r,s*84,48+math.sin(b)*r*1.18),(x+math.cos(b)*r,s*124,48+math.sin(b)*r*1.18),(x+math.cos(a)*r,s*124,48+math.sin(a)*r*1.18)],2.2,DARK,.6)
        bar(HULL,(x,s*50,48),(x,s*92,48),9,DARK,10); bar(HULL,(x-26,s*58,86),(x-6,s*78,52),4.5,DARK,8); bar(HULL,(x+26,s*58,86),(x+6,s*78,52),4.5,DARK,8)
# Right side: bolted armour blocks. Left side: two are left, the rest is ribs and burned skin.
g=random.Random(47)
for i in range(7):
    x0=-272+i*62; x1=x0+57
    for s in (-1,1):
        there=s<0 or i in (0,4)
        if there:
            loft(HULL,[[(x0,s*121,120),(x1,s*121,120),(x1,s*121,133),(x1-2,s*101,164),(x0+2,s*101,164),(x0,s*121,133)],[(x0+3,s*131,122),(x1-3,s*131,122),(x1-3,s*131,135),(x1-5,s*110,169),(x0+5,s*110,169),(x0+3,s*131,135)]],PAINT,1.5)
            for x in (x0+9,x1-9): bar(HULL,(x,s*130,128),(x,s*133.5,128),2.2,DARK,6); bar(HULL,(x,s*117,157),(x,s*120,159),2.2,DARK,6)
        else:
            for x in (x0+6,x1-6): plate(HULL,[(x-2.5,s*121,120),(x+2.5,s*121,120),(x+2.5,s*101,164),(x-2.5,s*101,164)],s*7,RUST,.8)
            bar(HULL,(x0+4,s*124,g.uniform(136,140)),(x1-4,s*124,g.uniform(134,142)),1.7,RUST,6)
            if i in (2,5): plate(HULL,[(x0+8,s*126,124),(x0+40,s*127,126),(x0+34,s*118,146),(x0+14,s*116,150)],s*2.4,BURNED,.5)
# Nose: glacis plates, tow hooks, lamps in cages, a wire cutter and a dozer edge
plate(HULL,[(214,-60,164),(290,-46,126),(290,46,126),(214,60,164)],4,PAINT,1.5)
bolts(HULL,(222,-54,162),(286,-43,130),6,(1.5,0,3)); bolts(HULL,(222,54,162),(286,43,130),6,(1.5,0,3))
for s in (-1,1):
    box(HULL,(286,s*30-7,92),(304,s*30+7,106),DARK,2); bar(HULL,(300,s*30-9,99),(300,s*30+9,99),3.4,DARK,8)
    box(HULL,(244,s*84-15,126),(266,s*84+15,152),DARK,3); bar(HULL,(258,s*84,139),(268,s*84,139),10.5,LAMP,16); bar(HULL,(250,s*84,139),(266.4,s*84,139),12.6,DARK,16)
    for k in (-6,0,6): bar(HULL,(271,s*84+k,127),(271,s*84+k,151),.9,DARK,5)
    bar(HULL,(270,s*56,138),(270,s*56,226),1.7,DARK,6)
for s in (-1,1): bar(HULL,(270,s*42,96),(298,s*46,80),4.5,DARK,8); bar(HULL,(262,s*42,74),(296,s*46,66),4.5,DARK,8)
loft(HULL,[[(286,-70,58),(286,70,58),(300,70,92),(300,-70,92)],[(296,-74,54),(296,74,54),(311,74,92),(311,-74,92)]],BURNED,1.5)
# Driver's hatch with periscopes, roof plates, vents and the engine deck
bar(HULL,(158,-34,172),(158,-34,186),25,PAINT,20); bar(HULL,(158,-34,186),(158,-34,190),21,DARK,20)
for a in (-42,0,42):
    c=math.radians(a); p=Vector((158+math.cos(c)*24,-34+math.sin(c)*24,188)); box(HULL,p-Vector((5,8,5)),p+Vector((5,8,7)),DARK,1.5,rot=(0,0,a)); box(HULL,p+Vector((4,-6,-2)),p+Vector((6.4,6,4)),GLASS,.5,rot=(0,0,a))
for x in (-250,-232,-214,-196,-178): box(HULL,(x,-62,181),(x+9,8,186),DARK,1.2,rot=(0,16,0))
box(HULL,(-262,-68,180),(-162,14,183),DARK,1.5)
box(HULL,(-256,28,181),(-168,66,205),PAINT,4,top=.94); box(HULL,(-250,34,205),(-174,60,209),DARK,2)       # stowage box
for x in (-240,-212,-184): bar(HULL,(x,27,186),(x,27,203),2,DARK,6)
for k in range(3): bar(HULL,(-150+k*3,-74,190+k*7),(-40,-74+k*2,190+k*7),4.2,RUST if k==1 else DARK,8)      # spare rods
bar(HULL,(-150,74,192),(60,74,192),7.5,BURNED,10); bar(HULL,(60,74,192),(84,74,200),6,BURNED,10)            # rolled canvas
for x in (-120,-60,0,44): bar(HULL,(x,74-9,190),(x,74+9,190),1.6,DARK,6)
for s in (-1,1):                                                                                            # exhausts
    bar(HULL,(-276,s*90,150),(-206,s*112,172),7,RUST,12); bar(HULL,(-300,s*84,143),(-276,s*90,150),5.5,DARK,12)
# Rear door and ladder rungs
plate(HULL,[(-291,-44,80),(-291,-44,158),(-291,44,158),(-291,44,80)],5,PAINT,2); bar(HULL,(-300,30,118),(-300,30,134),2,DARK,6)
for z in (88,108,128,148): bar(HULL,(-299,-62,z),(-299,-48,z),1.6,DARK,6)
for s in (-1,1): box(HULL,(-297,s*70-6,128),(-289,s*70+6,138),RUST,1); bar(HULL,(-298,s*70,133),(-299.5,s*70,133),4,LAMP,10)
bar(HULL,(-268,-62,184),(-286,-66,330),1.1,DARK,5); bar(HULL,(-268,-62,182),(-268,-62,194),3.4,DARK,8)      # whip aerial
box(HULL,(-20,-58,181),(110,58,186),DARK,2)                                                                 # turret ring seat

# Turret: low wedge with a bustle rack and smoke launchers. Origin: the ring's middle.
def t(x,w,z0,z1,w2): return [(x,-w,z0),(x,w,z0),(x,w2,z1),(x,-w2,z1)]
bar(TURRET,(0,0,-3),(0,0,6),56,DARK,28)
loft(TURRET,[t(-78,42,8,40,34),t(-56,54,5,48,42),t(24,56,5,48,40),t(72,34,9,34,22),t(84,20,13,28,14)],PAINT,2.5)
for s in (-1,1):
    if s<0: plate(TURRET,[(-50,s*56,8),(26,s*58,8),(24,s*43,47),(-50,s*45,47)],s*5,PAINT,1.4); bolts(TURRET,(-44,s*59,13),(20,s*61,13),5,(0,s*2.5,0))
    else: plate(TURRET,[(-50,s*57,10),(-16,s*58,10),(-20,s*45,44),(-50,s*46,46)],s*5,BURNED,1.2)
    for k in range(4): a=math.radians(28+k*13); p=Vector((30-k*8,s*50,30+k*2)); bar(TURRET,p,p+Vector((math.cos(a)*14,s*math.sin(a)*14,9)),4.3,DARK,10)
bar(TURRET,(-22,-20,46),(-22,-20,57),19,PAINT,20); bar(TURRET,(-22,-20,57),(-22,-20,60),16,DARK,20)
for k in range(8): a=k/8*6.283; p=Vector((-22+math.cos(a)*18.5,-20+math.sin(a)*18.5,55)); box(TURRET,p-Vector((2,4,3)),p+Vector((2,4,3)),GLASS,.6,rot=(0,0,math.degrees(a)))
box(TURRET,(6,12,46),(34,36,66),DARK,3); box(TURRET,(33,16,51),(35.6,32,62),GLASS,.8)                        # sight
for z in (16,30,42): bar(TURRET,(-112,-38,z),(-112,38,z),1.5,DARK,6); [bar(TURRET,(-112,s*38,z),(-74,s*38,z),1.5,DARK,6) for s in (-1,1)]
for y in (-38,-13,13,38): bar(TURRET,(-112,y,14),(-112,y,44),1.5,DARK,6)
box(TURRET,(-108,-34,15),(-82,-6,36),RUST,3); box(TURRET,(-108,0,15),(-82,32,33),PAINT,4)
# Gun: origin at the trunnion, points forward
box(GUN,(-8,-17,-13),(20,17,13),DARK,4,top=.86); bar(GUN,(18,0,0),(52,0,0),8.5,DARK,16); bar(GUN,(52,0,0),(196,0,0),4.6,DARK,14); bar(GUN,(96,0,0),(120,0,0),6.6,BURNED,14); bar(GUN,(192,0,0),(222,0,0),7.4,DARK,14)
for x in (199,207,215): box(GUN,(x-2,-8.4,-3),(x+2,8.4,3),BURNED,.4)
bar(GUN,(16,-13,3),(84,-13,3),2.2,DARK,8)
# Wheel: a big tyre with blocks; origin at the hub, axle along Y
def ring(r,y): return [(math.cos(k/28*6.283)*r,y,math.sin(k/28*6.283)*r) for k in range(28)]
loft(WHEEL,[ring(26,-15),ring(43,-16),ring(47.5,-11),ring(48.5,0),ring(47.5,11),ring(43,16),ring(26,15)],RUBBER,0,False)
for k in range(28):
    a=k/28*6.283
    for s in (-1,1): p=Vector((math.cos(a+s*.056)*48.6,s*7.2,math.sin(a+s*.056)*48.6)); box(WHEEL,p-Vector((3.1,7.4,2.6)),p+Vector((3.1,7.4,2.6)),RUBBER,.7,rot=(0,90-math.degrees(a+s*.056),0))
loft(WHEEL,[ring(27,-13),ring(24,-9),ring(20,-7),ring(20,7),ring(24,9),ring(27,13)],DARK,.8,False)
for s in (-1,1):
    bar(WHEEL,(0,s*2,0),(0,s*8,0),21,PAINT,24); bar(WHEEL,(0,s*7,0),(0,s*14,0),8,DARK,14)
    for k in range(8): a=k/8*6.283; bar(WHEEL,(math.cos(a)*14.5,s*7,math.sin(a)*14.5),(math.cos(a)*14.5,s*10.4,math.sin(a)*14.5),1.9,DARK,6)

objs=export('manticore.json.gz','/Game/Ashes/Vehicles/Manticore',SLOTS)
if not ARGS: sys.exit(0)
P=Preview(objs,[((.105,.115,.075),.62,.35),((.05,.052,.056),.5,.7),((.018,.018,.019),.9),((.05,.043,.038),.75,.4),((.12,.05,.024),.85,.2),((1,.55,.2),.4,0,6),((.02,.03,.035),.1,.3)])
def stand(x,y,yaw,aim=0):
    c,s=math.cos(math.radians(yaw)),math.sin(math.radians(yaw)); at=lambda a,b,z:(x+a*c-b*s,y+a*s+b*c,z)
    P.put(HULL,at(0,0,0),yaw); P.put(TURRET,at(45,0,188),yaw+aim); q=math.radians(aim); P.put(GUN,at(45+math.cos(q)*76,math.sin(q)*76,188+21),yaw+aim)
    for a in (-186,-62,62,186):
        for b in (-104,104): P.put(WHEEL,at(a,b,48.5),yaw)
stand(0,0,0,12); P.slab((-3000,-3000,-10),(3000,3000,0),P.mat((.16,.145,.125),.95)); P.sun(-30,-140,6.,(1.,.9,.78))
P.render(os.path.join(ARGS[0],'manticore0.png'),(760,-620,190),(20,0,110),(800,450),((.45,.55,.7),.7),35,24,.4)
P.render(os.path.join(ARGS[0],'manticore1.png'),(-640,640,300),(-10,0,110),(800,450),((.45,.55,.7),.9),35,24,.6)
