"""Renders the fleet over Erebus as one picture with a transparent sky, lit like PaintErebus.py lights the planet.

    blender -b --factory-startup -P Scripts/art/RenderFleet.py -- OUTPUT [width] [samples]
"""
import os,random,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import *
ARGS=sys.argv[sys.argv.index('--')+1:]; OUT=ARGS[0]; W=int(ARGS[1]) if len(ARGS)>1 else 2048; SAMPLES=int(ARGS[2]) if len(ARGS)>2 else 48
HULL,DARK,TRIM,GLOW,LIGHT=range(5); S='Ship'; g=random.Random(5)
def loft(rings,mat,bev=0.):
    bm=bmesh.new(); V=[[bm.verts.new(p) for p in r] for r in rings]; K=len(rings[0])
    for a,b in zip(V,V[1:]):
        for i in range(K): bm.faces.new((a[i],a[(i+1)%K],b[(i+1)%K],b[i]))
    bm.faces.new(V[0]); bm.faces.new(V[-1]); bmesh.ops.recalc_face_normals(bm,faces=bm.faces); bevel(bm,bev,14); add(S,bm,mat)
# The bow points along -X. Metres; 420 long.
def sec(x,w,top,bot,ch): return [(x,-w,ch),(x,-w*.55,top),(x,w*.55,top),(x,w,ch),(x,w*.92,-ch*.6),(x,w*.38,bot),(x,-w*.38,bot),(x,-w*.92,-ch*.6)]
loft([sec(-214,2.5,3,-3,1),sec(-190,8,8,-8,2.5),sec(-120,17,15,-15,4.5),sec(-40,24,20,-21,6),sec(60,29,23,-25,7),sec(130,31,24,-26,7),sec(150,28,22,-23,7)],HULL,.8)
loft([sec(150,24,18,-19,6),sec(176,25,19,-20,6),sec(192,22,17,-18,6)],DARK,.8)
for s in (-1,1):                                                                      # armour belts, long sponsons, radiators
    for k in range(9): x=-112+k*28; w=18+min(k,6)*1.7; box(S,(x,s*(w+1.2)-2.4,-8),(x+25,s*(w+1.2)+2.4,6.5),HULL if k%3 else DARK,.7,rot=(s*6,0,0))
    loft([[(x,s*a,z) for a,z in ((w0,-5),(w0+t,-4),(w0+t,4),(w0,6))] for x,w0,t in ((10,24,1),(40,26,14),(120,27,17),(158,25,13),(170,24,3))],HULL,.8)
    for k in range(6): box(S,(66+k*12,s*42-1.,-7.5),(75+k*12,s*43.4+1.,7.5),TRIM if k%2 else DARK,.2)
    bar(S,(-90,s*20.5,-1),(6,s*27.5,-1),1.1,TRIM,8)
for x,z0,l,w,h,m in ((20,21,96,12,7,HULL),(44,28,62,9.5,8,HULL),(62,36,34,7.5,9,DARK),(70,45,18,5.2,6,HULL),(-62,17,44,8,4,DARK),(104,24,38,14,5,DARK)): box(S,(x,-w,z0-3),(x+l,w,z0+h),m,1.1,top=.86)
box(S,(66,-13,46),(72,13,48.6),HULL,.5)
for y,h in ((-3,30),(0,42),(3.4,24)): bar(S,(82,y,48),(84,y,48+h),.5,TRIM,6); bar(S,(82,y-3,48+h*.7),(82,y+3,48+h*.7),.35,TRIM,5)
def gun(x,y,z,up,s=1.):
    box(S,(x-9*s,y-6*s,z-1),(x+8*s,y+6*s,z+up*5.5*s),DARK,1.,top=.8)
    for k in (-1,1): bar(S,(x-6*s,y+k*2.3*s,z+up*3*s),(x-31*s,y+k*2.3*s,z+up*4.6*s),.95*s,TRIM,8)
for x,z in ((-92,16.5),(-52,20.5),(-14,20.5)): gun(x,0,z,1)
for x in (-70,-10,50): gun(x,0,-18-(x>-40)*3-(x>20)*2-6,1,.8)
for x in (20,64,108):
    for s in (-1,1): gun(x,s*17,22,1,.55)
for y,z in ((-14,7),(14,7),(-14,-9),(14,-9),(0,-1)):                                   # engines
    bar(S,(188,y,z),(206,y,z),6.6,DARK,20); bar(S,(205,y,z),(206.6,y,z),5.6,GLOW,20)
for _ in range(520):                                                                 # small things all over the hull
    x=g.uniform(-150,182); w=min(29,24+x*.05) if x>-40 else 8+(x+190)*.107; s=g.choice((-1,1)); a=g.random(); l,d=g.uniform(1.5,9),g.uniform(.8,3.2)
    if a<.5: y=g.uniform(-w*.5,w*.5); z=(20 if x>-40 else 8+(x+190)*.08)+min(4,max(0,x*.03)); box(S,(x,y,z-1),(x+l,y+d,z+g.uniform(.6,2.4)),g.choice((HULL,DARK,DARK,TRIM)),.15)
    elif a<.85: z=g.uniform(-5,5); box(S,(x,s*(w-.5)-1.4,z),(x+l,s*(w-.5)+1.4,z+d*.7),g.choice((HULL,DARK,TRIM)),.15)
    else: z=-(20 if x>-40 else 8+(x+190)*.08)-min(4,max(0,x*.03)); y=g.uniform(-w*.35,w*.35); box(S,(x,y,z-g.uniform(.5,2)),(x+l,y+d,z+1),DARK,.15)
for _ in range(330):                                                                  # windows in rows
    x=round(g.uniform(-120,170)/1.6)*1.6; w=(24+min(5,x*.05)) if x>-40 else 8+(x+190)*.107; s=g.choice((-1,1)); z=g.choice((-6.2,-3.4,3.2,7.8)); y=w+3.75 if -8<z<6.4 and x>-112 and x<138 else w*(.92 if z<0 else .97)
    box(S,(x,s*y-.35,z),(x+.62,s*y+.35,z+.36),LIGHT,0.)
for z in (31,34,39,42): 
    for k in range(14):
        if g.random()<.62: x=50+k*3.6; w=9.6 if z<36 else 7.4; [box(S,(x,s*w-.6,z),(x+.9,s*w+.45,z+.42),LIGHT,0.) for s in (-1,1)] if (z<36 or 62<x<94) else None
for k in range(9): box(S,(69.4,-4.4+k,46.8),(70.1,-3.8+k,48.),LIGHT,0.)

bpy.data.objects.remove(bpy.data.objects['Cube']); [bpy.data.objects.remove(o) for o in list(bpy.context.scene.objects)]
bm=bmesh.new()
for x in PARTS[S]: m=bpy.data.meshes.new('t'); x.to_mesh(m); bm.from_mesh(m); x.free()
mesh=bpy.data.meshes.new(S); bm.to_mesh(mesh); bm.free(); print('faces',len(mesh.polygons))
def mat(c,rough,metal,em=None,k=0.):
    m=bpy.data.materials.new('m'); m.use_nodes=True; T=m.node_tree; N=T.nodes; p=N['Principled BSDF']; p.inputs['Base Color'].default_value=(*c,1); p.inputs['Roughness'].default_value=rough; p.inputs['Metallic'].default_value=metal
    if em: p.inputs['Emission Color'].default_value=(*em,1); p.inputs['Emission Strength'].default_value=k; return m
    # plates of slightly different paint, seams between them and streaks along the hull
    L=lambda x,y: T.links.new(x,y)
    at=N.new('ShaderNodeTexCoord'); sp=N.new('ShaderNodeSeparateXYZ'); L(at.outputs['Object'],sp.inputs[0]); ad=N.new('ShaderNodeMath'); ad.operation='MULTIPLY_ADD'; ad.inputs[1].default_value=1.31; L(sp.outputs[2],ad.inputs[0]); L(sp.outputs[1],ad.inputs[2]); fl=N.new('ShaderNodeCombineXYZ'); L(sp.outputs[0],fl.inputs[0]); L(ad.outputs[0],fl.inputs[1])
    def plates(w,h,seam):
        t=N.new('ShaderNodeTexBrick'); t.offset=.37; t.squash=.6; t.squash_frequency=3; L(fl.outputs[0],t.inputs['Vector']); [setattr(t.inputs[i],'default_value',v) for i,v in (('Scale',1.),('Brick Width',w),('Row Height',h),('Mortar Size',seam),('Mortar Smooth',.1),('Color1',(1.08,1.07,1.05,1)),('Color2',(.76,.78,.80,1)),('Mortar',(.16,.16,.16,1)))]; return t
    big,small=plates(13.,4.6,.10),plates(4.3,1.9,.045)
    n=N.new('ShaderNodeTexNoise'); n.inputs['Detail'].default_value=8; n.inputs['Scale'].default_value=1.; m2=N.new('ShaderNodeMapping'); m2.inputs['Scale'].default_value=(.025,.35,.35); L(at.outputs['Object'],m2.inputs[0]); L(m2.outputs[0],n.inputs['Vector']); r=N.new('ShaderNodeMapRange'); r.inputs[1].default_value=.30; r.inputs[2].default_value=.62; r.inputs[3].default_value=.72; r.inputs[4].default_value=1.12; L(n.outputs[0],r.inputs[0])
    def times(a,b):
        x=N.new('ShaderNodeMix'); x.data_type='RGBA'; x.blend_type='MULTIPLY'; x.inputs[0].default_value=1.; L(a,x.inputs[6])
        if hasattr(b,'default_value'): L(b,x.inputs[7])
        else: x.inputs[7].default_value=(*b,1)
        return x.outputs[2]
    L(times(times(times(big.outputs[0],small.outputs[0]),r.outputs[0]),c),p.inputs['Base Color'])
    b=N.new('ShaderNodeBump'); b.inputs['Distance'].default_value=.35; b.inputs['Strength'].default_value=.6; b.invert=True; L(big.outputs[1],b.inputs['Height']); L(b.outputs[0],p.inputs['Normal'])
    return m
for m in (mat((.30,.31,.32),.48,.55),mat((.075,.08,.085),.5,.6),mat((.36,.33,.29),.38,.85),mat((0,0,0),1,0,(.35,.68,1.),26.),mat((0,0,0),1,0,(1.,.70,.38),5.)): mesh.materials.append(m)
SC=bpy.context.scene
# X to the right, Y away, Z up; the picture is as wide as at the distance of the nearest ship 760 m.
cam=bpy.data.cameras.new('c'); cam.sensor_width=36; cam.lens=60; cam.clip_end=1e5; co=bpy.data.objects.new('c',cam); SC.collection.objects.link(co); SC.camera=co; co.rotation_euler=(math.radians(90),0,0)
def ship(u,v,dist,yaw,roll=0,pitch=0,scale=1.):
    """u, v: where in the picture, from 0 to 1"""
    w=dist*36/60; o=bpy.data.objects.new(S,mesh); o.location=((u-.5)*w,dist,(.5-v)*w*9/16); o.rotation_euler=Euler([math.radians(a) for a in (roll,pitch,yaw)]); o.scale=(scale,)*3; SC.collection.objects.link(o)
ship(.745,.250,1330,27,4,-1); ship(.560,.170,2700,23,-2); ship(.915,.150,3300,21,2); ship(.790,.112,5200,18); ship(.680,.075,7400,17); ship(.958,.262,6100,19); ship(.880,.070,9800,16)
def sun(d,e,c,a):
    l=bpy.data.lights.new('s','SUN'); l.energy=e; l.color=c; l.angle=a; o=bpy.data.objects.new('s',l); o.rotation_euler=(-Vector(d)).to_track_quat('-Z','Y').to_euler(); SC.collection.objects.link(o)
sun((.86,-.20,.46),5.2,(1.,.93,.84),.01); sun((.25,-.15,-1),.55,(1.,.72,.50),1.6); sun((-.6,-1.,.35),.16,(.55,.72,1.),1.2)
SC.world=bpy.data.worlds.new('w'); SC.world.use_nodes=True; SC.world.node_tree.nodes['Background'].inputs[1].default_value=0
SC.render.film_transparent=True; SC.render.engine='CYCLES'; SC.cycles.samples=SAMPLES; SC.cycles.use_denoising=True; SC.cycles.max_bounces=3; SC.render.threads_mode='FIXED'; SC.render.threads=3
SC.render.resolution_x=W; SC.render.resolution_y=W*9//16; SC.view_settings.view_transform='AgX'; SC.view_settings.look='AgX - Medium High Contrast'; SC.render.image_settings.file_format='PNG'; SC.render.image_settings.color_mode='RGBA'
SC.render.filepath=os.path.join(OUT,'ErebusFleet.png'); bpy.ops.render.render(write_still=True)
