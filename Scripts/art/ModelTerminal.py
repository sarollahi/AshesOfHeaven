"""Models the failsafe terminal in the Cathedral: a console like a lectern, with a leaning screen.

    blender -b --factory-startup -P Scripts/art/ModelTerminal.py [-- preview folder]

Writes Scripts/art/terminal.json.gz for Scripts/AuthorModelledMeshes.py. It stands on Z 0 and is used
from the side of -X. Its upper edge stays below a face, so that whoever stands at it can be seen from
behind it. The game puts the words on the screen: SCREEN is the middle of the glass, 84 x 48 and
leaning back by LEAN degrees (AHChapterTerminal.cpp repeats both).
"""
import os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import *
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
STONE,DARK,METAL,GLOW,GLASS,LAMP=range(6)
SLOTS=[['Stone',INST+'MI_CathedralMatter_Dark'],['Dark',INST+'MI_Erebus_Steel_Dark'],['Metal',INST+'MI_Erebus_Metal_Bare'],['Glow',INST+'MI_EmissiveGlyph_Cyan'],['Glass',INST+'MI_HumanArmor_Black'],['Lamp',INST+'MI_FireGlow_Orange']]
N='Failsafe_Terminal'; SCREEN=Vector((-6,0,113)); LEAN=48.
c,s=math.cos(math.radians(LEAN)),math.sin(math.radians(LEAN))
UP=Vector((c*0+s,0,c)); OUT=Vector((-c,0,s)); SIDE=Vector((0,1,0))         # along the glass, out of it, across it
def on(y,u,o): return SCREEN+SIDE*y+UP*u+OUT*o
def loft(rings,mat,bev=2.):
    bm=bmesh.new(); V=[[bm.verts.new(p) for p in r] for r in rings]; K=len(rings[0])
    for a,b in zip(V,V[1:]):
        for i in range(K): bm.faces.new((a[i],a[(i+1)%K],b[(i+1)%K],b[i]))
    bm.faces.new(V[0]); bm.faces.new(V[-1]); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bevel(bm,bev,18); add(N,bm,mat)
def panel(y0,y1,u0,u1,o0,o1,mat,bev=.8): loft([[on(y0,u0,o),on(y1,u0,o),on(y1,u1,o),on(y0,u1,o)] for o in (o0,o1)],mat,bev)
def prism(outline,y0,y1,mat,bev=2.): loft([[(x,y,z) for x,z in outline] for y in (y0,y1)],mat,bev)

# Two steps of stone with light in the gap between them
box(N,(-62,-104,0),(70,104,7),STONE,2.5); box(N,(-50,-92,8.6),(60,92,17),STONE,2.5); box(N,(-52,-94,6.4),(62,94,9.2),GLOW,.2)
# The body: a wedge that leans towards whoever uses it, between two heavy cheeks
prism([(-20,17),(44,17),(40,96),(28,133),(18,136),(-38,86),(-40,76),(-22,62)],-58,58,DARK,2.5)
for k in (-1,1):
    prism([(-30,17),(52,17),(50,60),(42,132),(26,146),(12,141),(-46,88),(-49,74),(-28,56)],k*58,k*76,STONE,3.5)
    prism([(-18,24),(40,24),(38,60),(32,122),(22,130),(-32,84),(-16,58)],k*76,k*79.5,DARK,1.5)
    # a line of light runs up each cheek
    P=[(-23,30),(-21,56),(-37,80),(-34,85),(16,131)]
    for a,b in zip(P,P[1:]): bar(N,(a[0],k*80.2,a[1]),(b[0],k*80.2,b[1]),1.1,GLOW,6)
    for q in (30,42,54): bar(N,(2,k*79,q),(26,k*79,q),1.8,METAL,6)
# Screen: frame, glass, bright rule at its lower edge, brackets at the corners
panel(-47,47,-29,30,-3,1.2,METAL,1.2); panel(-43.5,43.5,-25.5,26,1.0,2.2,GLASS,.4)
for y0,y1,u0,u1 in ((-45.6,45.6,26.6,28.2),(-45.6,45.6,-27.8,-26.4)): panel(y0,y1,u0,u1,1.,2.6,GLOW,.1)
for k in (-1,1):
    for u in (-28,25): panel(k*49-4,k*49+4,u-3,u+7,-3,4.2,DARK,1.)
# The desk under it: a shelf with keys, a guarded switch on the right and a hand rest
prism([(-60,82),(-36,86),(-34,80),(-40,70),(-58,76)],-56,56,DARK,1.5)
for r in range(3):
    for k in range(13): x=-57+r*6.6; z=83.4+r*1.1; box(N,(x,-46+k*4.7,z),(x+5,-42.2+k*4.7,z+1.8),METAL if (k+r)%5 else GLOW,.5,rot=(0,-9.5,0))
box(N,(-57,26,83),(-39,46,87.5),METAL,1.2,rot=(0,-9.5,0)); bar(N,(-48,36,87),(-48,36,91.5),5.5,LAMP,18); bar(N,(-48,36,86),(-48,36,89.2),7.2,DARK,18)
for y in (28,44): bar(N,(-42,y,87),(-52,y,97),1.1,METAL,6)
bar(N,(-52,28,97),(-52,44,97),1.1,METAL,6)
bar(N,(-64,-52,80),(-64,52,80),2.6,METAL,10); [bar(N,(-64,y,80),(-54,y,79),1.8,METAL,8) for y in (-48,0,48)]
# Its back: ribs, a door with vents, and cables that run into the floor
for y in (-50,-25,0,25,50): prism([(42,17),(49,17),(47,60),(38,120),(33,122),(36,96)],y-2.5,y+2.5,METAL,1.)
for y in (-37.5,-12.5,12.5,37.5):
    box(N,(40,y-9,26),(46,y+9,58),DARK,1.5)
    for z in (32,37,42,47,52): box(N,(45,y-7.5,z),(47.6,y+7.5,z+2.2),METAL,.4,rot=(0,24,0))
    bar(N,(43.5,y-6,76),(43.5,y+6,76),1.7,GLOW if abs(y)<20 else LAMP,8)
for k,y in enumerate((-31,-24,-6,4,21,30)):
    pts=[Vector((42,y,70-k%3*4)),Vector((60,y*1.06,62)),Vector((66,y*1.15,34)),Vector((72,y*1.3,8)),Vector((86,y*1.7,2.4)),Vector((118,y*2.1,2.2))]
    for a,b in zip(pts,pts[1:]): bar(N,a,b,2.2-(k%2)*.6,DARK if k%3 else STONE,8)
# Two short masts carry small lamps at the height of the hands
for k in (-1,1): bar(N,(30,k*67,140),(30,k*67,152),2.2,METAL,8); bar(N,(30,k*67,152),(30,k*67,158),3.4,GLOW,10); bar(N,(30,k*67,158),(30,k*67,160),2.6,METAL,8)

objs=export('terminal.json.gz','/Game/Ashes/Environment/Terminal',SLOTS)
if not ARGS: sys.exit(0)
P=Preview(objs,[((.045,.055,.062),.55),((.05,.052,.056),.45,.7),((.22,.23,.24),.4,.9),((.25,.85,1.),.4,0,5),((.006,.008,.01),.15),((1,.5,.18),.4,0,5)])
P.put(N,(0,0,0)); P.slab((-3000,-3000,-10),(3000,3000,0),P.mat((.05,.055,.06),.5))
P.lamp((-260,-200,320),2.2e6,(.75,.88,1.)); P.lamp((240,260,300),2.6e6,(.6,.8,1.)); P.lamp((-160,260,120),6e5,(1,.7,.4))
P.render(os.path.join(ARGS[0],'terminal0.png'),(-250,-120,165),(-4,0,84),(800,520),((.3,.4,.5),.25),32,24)
P.render(os.path.join(ARGS[0],'terminal1.png'),(250,150,150),(0,0,84),(800,520),((.3,.4,.5),.25),32,24)
