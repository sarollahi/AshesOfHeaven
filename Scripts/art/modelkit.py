"""What the scripts that model scenery share: simple solids, the exported file and a preview.

Every solid belongs to a named piece and one material slot. X runs along the street or hall, Z is up
and units are centimetres.
"""
import bpy,bmesh,gzip,json,math,os,sys
from mathutils import Euler,Matrix,Vector
ART=os.path.dirname(os.path.abspath(__file__))
INST='/Game/Ashes/Materials/Instances/'
PARTS={}

def add(name,bm,mat,at=None):
    for f in bm.faces: f.material_index=mat
    if at is not None: bm.transform(at)
    PARTS.setdefault(name,[]).append(bm)
def bevel(bm,w,ang=40):
    if w>0:
        e=[x for x in bm.edges if len(x.link_faces)==2 and x.calc_face_angle(0)>math.radians(ang)]
        bmesh.ops.bevel(bm,geom=e,offset=w,segments=1,affect='EDGES',clamp_overlap=True)
def box(name,lo,hi,mat=0,bev=4.,top=1.,rot=None):
    """top scales the upper end, for tapering"""
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1.); lo,hi=Vector(lo),Vector(hi); s=hi-lo
    for v in bm.verts:
        k=top if v.co.z>0 else 1.; v.co=Vector((v.co.x*s.x*k,v.co.y*s.y*k,v.co.z*s.z))
    bevel(bm,min(bev,min(s)*.3))
    m=Matrix.Translation((lo+hi)/2)
    if rot: m=m@Euler([math.radians(a) for a in rot]).to_matrix().to_4x4()
    add(name,bm,mat,m)
def bar(name,a,b,r,mat=1,seg=10):
    a,b=Vector(a),Vector(b); bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=seg,radius1=r,radius2=r,depth=(b-a).length)
    add(name,bm,mat,Matrix.Translation((a+b)/2)@(b-a).to_track_quat('Z','Y').to_matrix().to_4x4())
def strip(name,pts,x0,x1,t,mat=0,bev=0.):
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

def chunk(n,g,s,at,mat):
    """a broken stone about s across; g is the random source"""
    bm=bmesh.new()
    for _ in range(9): bm.verts.new((g.gauss(0,.55)*s,g.gauss(0,.55)*s,g.gauss(0,.38)*s))
    h=bmesh.ops.convex_hull(bm,input=bm.verts); bmesh.ops.delete(bm,geom=[v for v in h['geom_interior'] if isinstance(v,bmesh.types.BMVert)],context='VERTS'); bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    add(n,bm,mat,Matrix.Translation(at))

def letters(name,text,size,depth,at,mat,align='CENTER',up=0.):
    """Raised lettering on a face towards -Y, size tall. The game's Y axis is mirrored against
    Blender's, so the text runs towards -X here and reads correctly there."""
    c=bpy.data.curves.new('text','FONT'); c.body=text; c.size=size*1.38; c.extrude=depth/2; c.align_x=align; c.resolution_u=2; c.space_character=1.06
    o=bpy.data.objects.new('text',c); bpy.context.scene.collection.objects.link(o); bpy.context.view_layer.update()
    m=o.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh(); bm=bmesh.new(); bm.from_mesh(m); bpy.data.objects.remove(o)
    bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=.01)
    # x to -x, y to z, z to -y: one mirror, so the faces are turned back afterwards
    for v in bm.verts: v.co=Vector((-v.co.x,-v.co.z,v.co.y+up))
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces); add(name,bm,mat,Matrix.Translation(at))

def export(filename,folder,slots):
    """Writes every piece for Scripts/AuthorModelledMeshes.py and returns them as Blender meshes."""
    pieces={}; objs={}; total=0
    for n,bms in PARTS.items():
        bm=bmesh.new()
        for x in bms: m=bpy.data.meshes.new('t'); x.to_mesh(m); bm.from_mesh(m); x.free()
        bmesh.ops.triangulate(bm,faces=bm.faces[:]); bm.verts.index_update()
        pieces[n]=dict(v=[[round(c,1) for c in v.co] for v in bm.verts],t=[[v.index for v in f.verts] for f in bm.faces],m=[f.material_index for f in bm.faces]); total+=len(bm.faces); print(n,len(bm.faces))
        m=bpy.data.meshes.new(n); bm.to_mesh(m); objs[n]=m; bm.free()
    out=dict(folder=folder,prefix='SM_',slots=slots,pieces=pieces)
    with open(os.path.join(ART,filename),'wb') as f: f.write(gzip.compress(json.dumps(out,separators=(',',':')).encode(),9,mtime=0))
    print('TOTAL',total); return objs

class Preview:
    """A quick picture of the pieces with materials close to the ones in the game."""
    def __init__(self,objs,materials):
        self.scene=bpy.context.scene; self.objs=objs; [bpy.data.objects.remove(o) for o in list(self.scene.objects)]
        self.mats=[self.mat(*m) for m in materials]
        for m in objs.values(): [m.materials.append(x) for x in self.mats]
    def mat(self,c,r,metal=0.,em=0.):
        m=bpy.data.materials.new('m'); m.use_nodes=True; p=m.node_tree.nodes['Principled BSDF']; p.inputs['Base Color'].default_value=(*c,1); p.inputs['Roughness'].default_value=r; p.inputs['Metallic'].default_value=metal
        if em: p.inputs['Emission Color'].default_value=(*c,1); p.inputs['Emission Strength'].default_value=em
        return m
    def put(self,n,loc,yaw=0): o=bpy.data.objects.new(n,self.objs[n]); o.location=loc; o.rotation_euler=(0,0,math.radians(yaw)); self.scene.collection.objects.link(o)
    def slab(self,lo,hi,m):
        bpy.ops.mesh.primitive_cube_add(size=1,location=[(a+b)/2 for a,b in zip(lo,hi)]); o=bpy.context.object; o.scale=[b-a for a,b in zip(lo,hi)]; o.data.materials.append(self.mats[m] if isinstance(m,int) else m)
    def lamp(self,loc,e,c,size=60):
        l=bpy.data.lights.new('l','POINT'); l.energy=e; l.color=c; l.shadow_soft_size=size; o=bpy.data.objects.new('l',l); o.location=loc; self.scene.collection.objects.link(o)
    def sun(self,pitch,yaw,e,c):
        """pitch and yaw as the game gives them: the way the light travels"""
        p,y=math.radians(pitch),math.radians(yaw); d=Vector((math.cos(p)*math.cos(y),-math.cos(p)*math.sin(y),math.sin(p)))
        l=bpy.data.lights.new('s','SUN'); l.energy=e; l.color=c; l.angle=.01; o=bpy.data.objects.new('s',l); o.rotation_euler=d.to_track_quat('-Z','Y').to_euler(); self.scene.collection.objects.link(o)
    def render(self,path,cam,aim,size,sky=((.3,.36,.45),.35),lens=22,samples=20,exposure=0):
        S=self.scene; S.world=bpy.data.worlds.new('w'); S.world.use_nodes=True; bg=S.world.node_tree.nodes['Background']; bg.inputs[0].default_value=(*sky[0],1); bg.inputs[1].default_value=sky[1]
        S.render.engine='CYCLES'; S.cycles.samples=samples; S.cycles.use_denoising=True; S.cycles.max_bounces=4; S.render.threads_mode='FIXED'; S.render.threads=4; S.render.resolution_x,S.render.resolution_y=size; S.view_settings.view_transform='AgX'; S.view_settings.exposure=exposure
        c=bpy.data.cameras.new('c'); c.lens=lens; c.clip_end=1e6; o=bpy.data.objects.new('c',c); S.collection.objects.link(o); S.camera=o; o.location=cam; o.rotation_euler=(Vector(aim)-Vector(cam)).to_track_quat('-Z','Y').to_euler()
        S.render.filepath=path; bpy.ops.render.render(write_still=True)
