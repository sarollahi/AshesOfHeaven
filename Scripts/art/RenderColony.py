"""Renders the colony by night three times from the same place: lit, dark, and dark with fires.

    blender -b --factory-startup -P Scripts/art/RenderColony.py -- OUTPUT lit|dark|fire [width] [samples]

The game lets one picture take over from the other, district by district (AHStoryPainter.cpp). For that it has
to know which piece of ground a point of the picture shows: the line "ground" that is printed is repeated there.
One unit is 100 m; the city lies around the origin and is seen from the south.
"""
import os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from modelkit import *
import numpy as np
from glow import blur,save
ARGS=sys.argv[sys.argv.index('--')+1:]; OUT=ARGS[0]; KIND=ARGS[1]; W=int(ARGS[2]) if len(ARGS)>2 else 2048; SAMPLES=int(ARGS[3]) if len(ARGS)>3 else 48
SC=bpy.context.scene; [bpy.data.objects.remove(o) for o in list(SC.objects)]
g=np.random.default_rng(12)
EYE=Vector((-1.5,-17.5,6.4)); AIM=Vector((1.0,6.,0)); LENS=30.
cam=bpy.data.cameras.new('c'); cam.sensor_width=36; cam.lens=LENS; cam.clip_end=1e4; co=bpy.data.objects.new('c',cam); SC.collection.objects.link(co); SC.camera=co; co.location=EYE; co.rotation_euler=(AIM-EYE).to_track_quat('-Z','Y').to_euler()
f=(AIM-EYE).normalized(); rt=f.cross(Vector((0,0,1))).normalized(); up=rt.cross(f); t=18/LENS
print('ground eye=%.4f,%.4f,%.4f forward=%.5f,%.5f,%.5f right=%.5f,%.5f,%.5f up=%.5f,%.5f,%.5f tan=%.5f'%(*EYE,*f,*rt,*up,t))

# --- buildings: every block of the street grid gets a few, taller towards the middle of a district -----------------
P=[];Q=[];UV=[];RND=[]
def slab(x0,y0,x1,y1,z0,z1,seed):
    n=len(P); P.extend([(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)])
    for a,b,w,o in ((0,1,x1-x0,0),(1,2,y1-y0,31),(2,3,x1-x0,57),(3,0,y1-y0,83)): Q.append((n+a,n+b,n+b+4,n+a+4)); UV.extend([(o,z0),(o+w,z0),(o+w,z1),(o,z1)]); RND.append(seed)
    Q.append((n+4,n+5,n+6,n+7)); UV.extend([(0,0)]*4); RND.append(-1.)
STEP=.92; CX=[(x,y) for x in np.arange(-19,20,4.6) for y in np.arange(-14,42,5.2)]; CX=np.array(CX)+g.uniform(-1,1,(len(CX),2))
for bx in np.arange(-24,24,STEP):
    for by in np.arange(-15,46,STEP):
        d=np.hypot(*(CX-(bx,by)).T).min(); dense=math.exp(-(d/2.1)**2); far=by>22
        if g.random()<.05: continue                                                       # squares and yards
        n=1 if far and g.random()<.6 else 2; s=(STEP-.17)/n
        for i in range(n):
            for j in range(n):
                if g.random()<.10: continue
                x0,y0=bx+i*s+.012,by+j*s+.012; w,h=s*g.uniform(.72,.97),s*g.uniform(.72,.97); z=.10+.30*g.random()**2+dense*1.35*g.random()**1.6+(1.9*g.random()+.4 if g.random()<.035+.10*dense else 0); seed=float(g.random())
                slab(x0,y0,x0+w,y0+h,0,z,seed)
                if z>.55:
                    k=g.uniform(.10,.24); z2=z+z*g.uniform(.10,.42); slab(x0+w*k,y0+h*k,x0+w*(1-k),y0+h*(1-k),z,z2,seed)
                    if g.random()<.4: m=.012; slab(x0+w*.5-m,y0+h*.5-m,x0+w*.5+m,y0+h*.5+m,z2,z2+g.uniform(.15,.5),-1.)
                else:
                    for _ in range(g.integers(0,4)): u,v,r=g.uniform(.1,.75),g.uniform(.1,.75),g.uniform(.05,.16)*w; slab(x0+w*u,y0+h*v,x0+w*u+r,y0+h*v+r*g.uniform(.6,1.8),z,z+g.uniform(.02,.06),-1.)
me=bpy.data.meshes.new('city'); me.from_pydata(P,[],Q); lay=me.uv_layers.new(name='UVMap'); lay.data.foreach_set('uv',np.array(UV,np.float32).ravel()); at=me.attributes.new('rnd','FLOAT','FACE'); at.data.foreach_set('value',np.array(RND,np.float32)); city=bpy.data.objects.new('city',me); SC.collection.objects.link(city); print('faces',len(Q))
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,20,0)); land=bpy.context.object

def nodes(m): m.use_nodes=True; return m.node_tree.nodes,m.node_tree.links
class G:
    """a little algebra with shader nodes"""
    def __init__(s,m): s.N,s.L=nodes(m)
    def m(s,op,a,b=None,c=None):
        n=s.N.new('ShaderNodeMath'); n.operation=op
        for i,v in enumerate((a,b,c)):
            if v is None: continue
            if hasattr(v,'links') or hasattr(v,'is_linked'): s.L.new(v,n.inputs[i])
            else: n.inputs[i].default_value=v
        return n.outputs[0]
    def noise(s,v,scale,detail=4):
        n=s.N.new('ShaderNodeTexNoise'); n.inputs['Scale'].default_value=scale; n.inputs['Detail'].default_value=detail; s.L.new(v,n.inputs['Vector']); return n.outputs[0]
    def white(s,a,b,c):
        k=s.N.new('ShaderNodeCombineXYZ'); [s.L.new(v,k.inputs[i]) if hasattr(v,'is_linked') else setattr(k.inputs[i],'default_value',v) for i,v in enumerate((a,b,c))]; w=s.N.new('ShaderNodeTexWhiteNoise'); s.L.new(k.outputs[0],w.inputs[0]); return w.outputs[0],w.outputs[1]
    def ramp(s,v,a,b): n=s.N.new('ShaderNodeMapRange'); s.L.new(v,n.inputs[0]); n.inputs[1].default_value=a; n.inputs[2].default_value=b; return n.outputs[0]
LIT=KIND=='lit'
# walls with windows
m=bpy.data.materials.new('wall'); e=G(m); N,L=e.N,e.L; p=N['Principled BSDF']; uv=N.new('ShaderNodeSeparateXYZ'); tc=N.new('ShaderNodeTexCoord'); L.new(tc.outputs['UV'],uv.inputs[0]); a=N.new('ShaderNodeAttribute'); a.attribute_name='rnd'; seed=a.outputs['Fac']
cw,ch=.030,.034; cu,cv=e.m('DIVIDE',uv.outputs[0],cw),e.m('DIVIDE',uv.outputs[1],ch); iu,iv=e.m('FLOOR',cu),e.m('FLOOR',cv); fu,fv=e.m('FRACT',cu),e.m('FRACT',cv)
pane=e.m('MULTIPLY',e.m('MULTIPLY',e.m('GREATER_THAN',fu,.22),e.m('LESS_THAN',fu,.78)),e.m('MULTIPLY',e.m('GREATER_THAN',fv,.30),e.m('LESS_THAN',fv,.78))); wall=e.m('GREATER_THAN',seed,-.5)
w1,wc=e.white(iu,iv,e.m('MULTIPLY',seed,977.)); f1,_=e.white(3.3,iv,e.m('MULTIPLY',seed,541.)); share=e.m('ADD',.03,e.m('MULTIPLY',seed,.20)); on=e.m('LESS_THAN',w1,e.m('ADD',share,e.m('MULTIPLY',e.m('GREATER_THAN',f1,.95),.5)))
geo=N.new('ShaderNodeNewGeometry'); base=N.new('ShaderNodeMix'); base.data_type='RGBA'; base.inputs[6].default_value=(.055,.060,.068,1); base.inputs[7].default_value=(.16,.155,.15,1); L.new(e.m('FRACT',e.m('MULTIPLY',seed,37.)),base.inputs[0]); L.new(base.outputs[2],p.inputs['Base Color']); p.inputs['Roughness'].default_value=.75
if LIT:
    col=N.new('ShaderNodeValToRGB'); R=col.color_ramp; R.elements[0].color=(1,.50,.18,1); R.elements[1].color=(.80,.90,1.,1); R.elements[1].position=1.; q=R.elements.new(.62); q.color=(1,.70,.38,1); L.new(e.m('FRACT',e.m('MULTIPLY',w1,71.)),col.inputs[0]); L.new(col.outputs[0],p.inputs['Emission Color'])
    L.new(e.m('MULTIPLY',e.m('MULTIPLY',e.m('MULTIPLY',pane,wall),on),e.m('ADD',.25,e.m('MULTIPLY',e.m('POWER',e.m('FRACT',e.m('MULTIPLY',w1,193.)),3.),2.6))),p.inputs['Emission Strength'])
city.data.materials.append(m)
# streets: lamps along both sides, traffic between them; without power only the wet ground is left
m=bpy.data.materials.new('street'); e=G(m); N,L=e.N,e.L; p=N['Principled BSDF']; tc=N.new('ShaderNodeTexCoord'); wp=N.new('ShaderNodeNewGeometry').outputs['Position']; s=N.new('ShaderNodeSeparateXYZ'); L.new(wp,s.inputs[0]); X,Y=s.outputs[0],s.outputs[1]
def road(u,v,o):
    """a street runs along v wherever u is just before a block"""
    q=e.m('FRACT',e.m('DIVIDE',e.m('SUBTRACT',u,o),STEP)); d=e.m('MULTIPLY',q,STEP); mid=STEP-.085; off=e.m('ABSOLUTE',e.m('SUBTRACT',d,mid)); idx=e.m('FLOOR',e.m('DIVIDE',e.m('SUBTRACT',u,o),STEP)); big=e.m('LESS_THAN',e.m('FRACT',e.m('MULTIPLY',idx,.2)),.1)
    lamp=e.m('MULTIPLY',e.m('LESS_THAN',e.m('ABSOLUTE',e.m('SUBTRACT',off,.055)),.011),e.m('LESS_THAN',e.m('FRACT',e.m('DIVIDE',v,.17)),.12))
    cell=e.m('FLOOR',e.m('DIVIDE',v,.075)); r,_=e.white(cell,idx,o); car=e.m('MULTIPLY',e.m('LESS_THAN',e.m('ABSOLUTE',e.m('SUBTRACT',off,.022)),.008),e.m('LESS_THAN',r,e.m('ADD',.07,e.m('MULTIPLY',big,.42)))); car=e.m('MULTIPLY',car,e.m('LESS_THAN',e.m('FRACT',e.m('DIVIDE',v,.075)),.45))
    side=e.m('GREATER_THAN',d,mid); return lamp,car,side,e.m('LESS_THAN',off,.075),big
lx,cx,sx,rx,bx=road(X,Y,-24.); ly,cy,sy,ry,by=road(Y,X,-15.)
wet=e.ramp(e.noise(wp,1.6,6),.42,.60); L.new(e.m('SUBTRACT',.85,e.m('MULTIPLY',wet,.55)),p.inputs['Roughness']); p.inputs['Base Color'].default_value=(.035,.036,.040,1)
if LIT:
    glow=e.m('MULTIPLY',e.m('MAXIMUM',rx,ry),.05); lampy=e.m('ADD',e.m('MULTIPLY',e.m('MAXIMUM',lx,ly),7.),glow); cars=e.m('MULTIPLY',e.m('MAXIMUM',cx,cy),4.)
    c1=N.new('ShaderNodeMix'); c1.data_type='RGBA'; c1.inputs[6].default_value=(1,.16,.06,1); c1.inputs[7].default_value=(1,.92,.78,1); L.new(e.m('MAXIMUM',e.m('MULTIPLY',cx,sx),e.m('MULTIPLY',cy,sy)),c1.inputs[0]); c2=N.new('ShaderNodeMix'); c2.data_type='RGBA'; c2.inputs[6].default_value=(1,.56,.22,1); L.new(c1.outputs[2],c2.inputs[7]); L.new(e.m('MAXIMUM',cx,cy),c2.inputs[0]); L.new(c2.outputs[2],p.inputs['Emission Color']); L.new(e.m('ADD',lampy,cars),p.inputs['Emission Strength'])
land.data.materials.append(m)
def lamp(x,y,z,e,c,size):
    l=bpy.data.lights.new('l','POINT'); l.energy=e; l.color=c; l.shadow_soft_size=size; o=bpy.data.objects.new('l',l); o.location=(x,y,z); SC.collection.objects.link(o)
if KIND=='fire':
    m=bpy.data.materials.new('flame'); N,L=nodes(m); p=N['Principled BSDF']; p.inputs['Base Color'].default_value=(0,0,0,1); p.inputs['Emission Color'].default_value=(1,.30,.05,1); p.inputs['Emission Strength'].default_value=7
    q=np.random.default_rng(40)
    FP,FF=[],[]
    for _ in range(150):
        x,y=q.uniform(-24,24),q.uniform(-10,42); z=q.uniform(.1,.6); s=q.uniform(.04,.11)*(1+max(0,y)*.02); lamp(x,y,z+s*3,q.uniform(14,120),(1.,.25,.06),.2)
        for k in range(9):                                                             # tongues: thin, pointed above, leaning a little
            r=s*q.uniform(.12,.42); u,v,w=x+q.normal()*s*1.6,y+q.normal()*s*1.6,z+q.uniform(-.1,.1); h=r*q.uniform(2.,6.); n=len(FP); FP.extend([(u+r*math.cos(t*1.0472),v+r*math.sin(t*1.0472),w+h*.25) for t in range(6)]+[(u,v,w),(u+q.normal()*r*.8,v,w+h)]); FF.extend([(n+t,n+(t+1)%6,n+7) for t in range(6)]+[(n+(t+1)%6,n+t,n+6) for t in range(6)])
    me=bpy.data.meshes.new('flames'); me.from_pydata(FP,[],FF); me.materials.append(m); SC.collection.objects.link(bpy.data.objects.new('flames',me))
# haze over everything: thicker with distance and near the ground, coloured by what lights it. As a shader, not as
# a volume, because it is the same in every sample and so costs nothing
def haze(m,color,strength,density,streets):
    e=G(m); N,L=e.N,e.L; out=N['Material Output']; had=out.inputs[0].links[0].from_socket; far=N.new('ShaderNodeCameraData').outputs['View Distance']; z=N.new('ShaderNodeSeparateXYZ'); L.new(N.new('ShaderNodeNewGeometry').outputs['Position'],z.inputs[0]); z=z.outputs[2]
    low=e.m('EXPONENT',e.m('MULTIPLY',e.m('MAXIMUM',z,0.),-.75)); t=e.m('SUBTRACT',1.,e.m('EXPONENT',e.m('MULTIPLY',e.m('MULTIPLY',e.m('MAXIMUM',e.m('SUBTRACT',far,9.),0.),-density),e.m('ADD',.45,e.m('MULTIPLY',low,.55)))))
    air=N.new('ShaderNodeEmission'); air.inputs[0].default_value=(*color,1); L.new(e.m('MULTIPLY',e.m('ADD',.35,e.m('MULTIPLY',low,.65)),strength),air.inputs[1])
    mix=N.new('ShaderNodeMixShader'); L.new(t,mix.inputs[0]); L.new(had,mix.inputs[1]); L.new(air.outputs[0],mix.inputs[2]); last=mix.outputs[0]
    if streets:                                                                       # light from the street below climbs up the walls
        up=N.new('ShaderNodeEmission'); up.inputs[0].default_value=(*streets,1); L.new(e.m('MULTIPLY',e.m('EXPONENT',e.m('MULTIPLY',e.m('MAXIMUM',z,0.),-7.)),e.m('MULTIPLY',e.m('SUBTRACT',1.,t),.055)),up.inputs[1]); add=N.new('ShaderNodeAddShader'); L.new(last,add.inputs[0]); L.new(up.outputs[0],add.inputs[1]); last=add.outputs[0]
    L.new(last,out.inputs[0])
AIR={'lit':((1.,.60,.34),.040),'dark':((.30,.48,.80),.022),'fire':((1.,.24,.08),.034)}[KIND]
haze(city.data.materials[0],*AIR,.040,(1.,.52,.22) if LIT else None); haze(land.data.materials[0],*AIR,.040,None)
l=bpy.data.lights.new('moon','SUN'); l.energy=.10 if LIT else .55; l.color=(.55,.72,1.); l.angle=.03; o=bpy.data.objects.new('moon',l); o.rotation_euler=(-Vector((-.55,.62,.62))).to_track_quat('-Z','Y').to_euler(); SC.collection.objects.link(o)
SC.world=bpy.data.worlds.new('w'); SC.world.use_nodes=True; b=SC.world.node_tree.nodes['Background']; b.inputs[0].default_value=(.030,.045,.075,1); b.inputs[1].default_value=.22
n=SC.world.node_tree; tc=n.nodes.new('ShaderNodeTexCoord'); sz=n.nodes.new('ShaderNodeSeparateXYZ'); n.links.new(tc.outputs['Generated'],sz.inputs[0]); rp=n.nodes.new('ShaderNodeValToRGB'); n.links.new(sz.outputs[2],rp.inputs[0]); rp.color_ramp.elements[0].color=(*[c*AIR[1]*4. for c in AIR[0]],1); rp.color_ramp.elements[1].position=.062; rp.color_ramp.elements[1].color=(.006,.009,.017,1); n.links.new(rp.outputs[0],b.inputs[0]); b.inputs[1].default_value=.25
SC.render.engine='CYCLES'; SC.cycles.samples=SAMPLES; SC.cycles.use_denoising=True; SC.cycles.max_bounces=3; SC.cycles.volume_bounces=0; SC.cycles.sample_clamp_indirect=2.; SC.render.threads_mode='FIXED'; SC.render.threads=3; SC.cycles.seed=3
SC.render.resolution_x=W; SC.render.resolution_y=W*9//16; SC.view_settings.view_transform='AgX'; SC.view_settings.look='AgX - Medium High Contrast'; SC.view_settings.exposure=1.25; SC.render.image_settings.file_format='PNG'
NAME='Colony'+KIND.capitalize(); SC.render.filepath=os.path.join(OUT,NAME+'.png'); bpy.ops.render.render(write_still=True)
# light spreads in the lens
i=bpy.data.images.load(SC.render.filepath); px=np.empty(W*(W*9//16)*4,np.float32); i.pixels.foreach_get(px); im=px.reshape(W*9//16,W,4)[::-1,:,:3]; hot=np.maximum(0,im-.45)
im=1-(1-im)*(1-np.clip(blur(hot,W/320)*.55+blur(hot,W/90)*.60+blur(hot,W/26)*.55,0,1)); 
if LIT: t=np.clip(im.mean(-1,keepdims=True)/.55,0,1)**.8; im=im*((1-t)*np.array([.74,.86,1.06])+t*np.array([1.06,1.,.90]))*(.80+.30*t)
save(bpy,NAME,im,OUT); os.remove(SC.render.filepath)
