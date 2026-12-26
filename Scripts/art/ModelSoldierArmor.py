"""Models the soldiers' field armour around the mannequin body.

    blender -b --factory-startup -P Scripts/art/ModelSoldierArmor.py [-- preview folder] [Quinn]

Writes Scripts/art/soldier_armor.json.gz, which Scripts/AuthorModelledMeshes.py turns into engine
assets. The body surface and joints are read from the uncooked mannequin, so plates follow it.
+Y is forward, +X is the body's left, and units are centimetres.
"""
import bpy,bmesh,gzip,json,math,os,struct,sys
import numpy as np
from mathutils import Matrix,Quaternion,Vector
from mathutils.bvhtree import BVHTree
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..'))
ARGS=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
MESHES=os.path.join(ROOT,'Content','Characters','Mannequins','Meshes')

def read_body(name):
    """Vertices and triangles of the most detailed level, from its 136-byte editor vertices."""
    d=np.fromfile(os.path.join(MESHES,name+'.uasset'),np.uint8); runs=[]
    for a in range(4):
        f=d[a:a+(len(d)-a)//4*4].view('<f4'); L=len(f)-16
        with np.errstate(all='ignore'):
            unit=lambda k:np.abs(f[k:L+k]**2+f[k+1:L+k+1]**2+f[k+2:L+k+2]**2-1)<2e-2
            m=(np.abs(f[:L])<120)&(np.abs(f[1:L+1])<120)&(f[2:L+2]>-5)&(f[2:L+2]<200)&unit(3)&unit(6)&unit(9)
        i=np.nonzero(m)[0]
        for r in (np.split(i,np.nonzero(np.diff(i)>200)[0]+1) if len(i) else []):
            if len(r)<200: continue
            k,o=0,int(r[0])
            while o+k*34+12<len(f):
                x=f[o+k*34:o+k*34+12]
                if not np.isfinite(x).all() or np.abs(x[:3]).max()>200 or any(abs((x[j:j+3]**2).sum()-1)>.05 for j in(3,6,9)): break
                k+=1
            runs.append((a+o*4,k,f[o:o+k*34].reshape(k,34)[:,:3].astype(float)))
    runs.sort(key=lambda r:r[0])
    for n in (1,2,3):   # the first level is one to three sections, then its triangle list
        nv=sum(r[1] for r in runs[:n]); end=runs[n-1][0]+runs[n-1][1]*136
        for o in range(end,min(end+60000,len(d)-4)):
            c=int(d[o:o+4].view('<u4')[0])
            if c%3==0 and nv<c<nv*12 and o+4+c*4<len(d):
                x=np.frombuffer(d[o+4:o+4+c*4].tobytes(),'<u4')
                if x.max()==nv-1: return np.vstack([r[2] for r in runs[:n]]),x.reshape(-1,3).astype(int)
    raise SystemExit('no body surface found in '+name)

def read_joints(name):
    data=open(os.path.join(MESHES,name+'.uasset'),'rb').read(); table=[]; pos=0
    while pos<min(len(data),200000)-8:
        run,p=[],pos
        while p<len(data)-4:
            n,=struct.unpack_from('<i',data,p)
            if not 2<=n<=256: break
            raw=data[p+4:p+4+n]
            if raw[-1]!=0 or not all(32<=c<127 for c in raw[:-1]): break
            run.append(raw[:-1].decode()); p+=8+n
        if len(run)>len(table): table=run
        pos=p if len(run)>3 else pos+1
    for p in range(len(data)-24):
        n,=struct.unpack_from('<i',data,p)
        if not 5<=n<=400: continue
        q,bones=p+4,[]
        for i in range(n):
            if q+16>len(data): break
            idx,num,parent,ln=struct.unpack_from('<iiii',data,q)
            if not 0<=idx<len(table) or not -1<=parent<max(i,1) or (i==0)!=(parent==-1) or not 0<=ln<=128: break
            q+=16+ln; bones.append((table[idx]+('_%d'%(num-1) if num else ''),parent))
        if len(bones)!=n or struct.unpack_from('<i',data,q)[0]!=n: continue
        out={}; world=[]
        for i,(bone,parent) in enumerate(bones):
            t=struct.unpack_from('<10d',data,q+4+80*i)
            m=Matrix.Translation(t[4:7])@Quaternion((t[3],t[0],t[1],t[2])).to_matrix().to_4x4()
            world.append(m if parent<0 else world[parent]@m); out[bone]=world[-1]
        return out
    raise SystemExit('no skeleton found in '+name)

BV,BT=read_body('SKM_Manny_Simple'); BT=BT[:,[0,2,1]]
REF=read_joints('SKM_Manny_Simple'); J={n:m.to_translation() for n,m in REF.items()}
TREE=BVHTree.FromPolygons([tuple(map(float,v)) for v in BV],[tuple(map(int,t)) for t in BT])
PLATE,TRIM,GLASS,CLOTH=0,1,2,3
PARTS={}   # piece -> (bone, [bmesh])

def surf(o,d,far=40.):
    """distance from o along d to the outside of the body"""
    d=d.normalized(); h=TREE.ray_cast(o+d*far,-d,far)
    return far-h[3] if h[0] is not None else None

class Wrap:
    """A plate wrapped around an axis from A to B, following the body underneath it."""
    def __init__(s,A,B,front):
        s.A,s.B=A,B; s.z=(B-A).normalized(); s.x=(front-s.z*front.dot(s.z)).normalized(); s.y=s.z.cross(s.x)
    def radius(s,t,a):
        o=s.A.lerp(s.B,t); d=s.x*math.cos(a)+s.y*math.sin(a); return surf(o,d)
    def plate(s,t0,t1,a0,a1,gap=1.0,thick=.9,mat=PLATE,nt=9,na=17,puff=0.,shape=None,smooth=6,bev=.35,maxr=None):
        ts=np.linspace(t0,t1,nt); As=np.radians(np.linspace(a0,a1,na)); R=np.full((nt,na),np.nan)
        for i,t in enumerate(ts):
            for j,a in enumerate(As):
                r=s.radius(t,a)
                if r is not None and (maxr is None or r<maxr): R[i,j]=r
        R=np.where(np.isnan(R),np.nanmedian(R),R)
        top=R.copy()
        for _ in range(2):   # stand clear of every bump nearby
            p=np.pad(top,1,mode='edge'); top=np.max([p[1:-1,1:-1],p[:-2,1:-1],p[2:,1:-1],p[1:-1,:-2],p[1:-1,2:]],axis=0)
        for _ in range(smooth):
            p=np.pad(top,1,mode='edge'); top=(p[1:-1,1:-1]*2+p[:-2,1:-1]+p[2:,1:-1]+p[1:-1,:-2]+p[1:-1,2:])/6
        top=np.maximum(top,R+.3)+gap
        bm=bmesh.new(); g=[]
        for i,t in enumerate(ts):
            row=[]
            for j,a in enumerate(As):
                v=(j/(na-1))*2-1; u=(i/(nt-1))*2-1; aa,tt=a,t
                if shape:
                    f0,f1=shape(v); tt=t0+(t1-t0)*(f0+(f1-f0)*(u+1)/2)
                r=top[i,j]+puff*(1-u*u)*(1-v*v)
                row.append(bm.verts.new(s.A.lerp(s.B,tt)+(s.x*math.cos(aa)+s.y*math.sin(aa))*r))
            g.append(row)
        for i in range(nt-1):
            for j in range(na-1): bm.faces.new((g[i][j],g[i][j+1],g[i+1][j+1],g[i+1][j]))
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        c=s.A.lerp(s.B,(t0+t1)/2); f=bm.faces[:] ; 
        if sum(1 if (x.calc_center_median()-c).dot(x.normal)>0 else -1 for x in f)<0: bmesh.ops.reverse_faces(bm,faces=f)
        r=bmesh.ops.solidify(bm,geom=bm.faces[:],thickness=thick)
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        e=[x for x in bm.edges if len(x.link_faces)==2 and x.calc_face_angle(0)>math.radians(50)]
        if bev: bmesh.ops.bevel(bm,geom=e,offset=min(bev,thick*.45),segments=2,profile=.6,affect='EDGES',clamp_overlap=True)
        for x in bm.faces: x.material_index=mat
        return bm

def box(c,sz,mat=PLATE,bev=.4,rot=None,taper=None):
    bm=bmesh.new(); bmesh.ops.create_cube(bm,size=1.)
    for v in bm.verts:
        k=1.
        if taper and v.co.z>0: k=taper
        v.co=Vector((v.co.x*sz[0]*k,v.co.y*sz[1]*k,v.co.z*sz[2]))
    if bev: bmesh.ops.bevel(bm,geom=bm.edges[:],offset=bev,segments=2,profile=.6,affect='EDGES',clamp_overlap=True)
    if rot is not None:
        from mathutils import Euler
        bm.transform(Euler([math.radians(a) for a in rot]).to_matrix().to_4x4())
    bmesh.ops.translate(bm,vec=Vector(c),verts=bm.verts)
    for f in bm.faces: f.material_index=mat
    return bm
def tube(a,b_,r,mat=TRIM,seg=14,r2=None,bev=.2):
    a,b_=Vector(a),Vector(b_); bm=bmesh.new(); bmesh.ops.create_cone(bm,cap_ends=True,segments=seg,radius1=r,radius2=r if r2 is None else r2,depth=(b_-a).length)
    if bev:
        e=[x for x in bm.edges if len(x.link_faces)==2 and x.calc_face_angle(0)>math.radians(60)]; bmesh.ops.bevel(bm,geom=e,offset=bev,segments=2,affect='EDGES',clamp_overlap=True)
    bm.transform((b_-a).to_track_quat('Z','Y').to_matrix().to_4x4()); bmesh.ops.translate(bm,vec=(a+b_)/2,verts=bm.verts)
    for f in bm.faces: f.material_index=mat
    return bm
def add(name,bone,*bms): PARTS.setdefault(name,(bone,[]))[1].extend(bms)

def helmet():
    C=Vector((0,1.2,169.5)); nu,nv=40,22
    def r(az,el):   # az 0 = forward
        d=Vector((math.sin(az)*math.cos(el),math.cos(az)*math.cos(el),math.sin(el)))
        s_=surf(C,d) or 9.
        ax,ay,az_=10.6,13.4,12.8
        e=1/math.sqrt((d.x/ax)**2+(d.y/ay)**2+(d.z/az_)**2)
        return d,max(e,s_+1.0)
    def shell(keep,extra,thick,mat,bev=.3):
        bm=bmesh.new(); g={}
        for i in range(nu+1):
            for j in range(nv+1):
                a=(i/nu*2-1)*math.pi; e=math.radians(-48+j/nv*138)
                d,k=r(a,e); g[i,j]=(d,k,a,e)
        V={}
        def vert(i,j):
            i%=nu
            if j==nv: i=0
            if (i,j) not in V: d,k,a,e=g[i,j]; V[i,j]=bm.verts.new(C+d*(k+extra(a,e)))
            return V[i,j]
        for i in range(nu):
            for j in range(nv):
                a=(g[i,j][2]+g[i+1,j][2])/2; e=(g[i,j][3]+g[i,j+1][3])/2
                if keep(a,e):
                    q=[]; [q.append(x) for x in(vert(i,j),vert(i,j+1),vert(i+1,j+1),vert(i+1,j)) if x not in q]
                    if len(q)>2: bm.faces.new(q)
        for v in [v for v in bm.verts if not v.link_faces]: bm.verts.remove(v)
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        if sum(1 if (f.calc_center_median()-C).dot(f.normal)>0 else -1 for f in bm.faces)<0: bmesh.ops.reverse_faces(bm,faces=bm.faces[:])
        bmesh.ops.solidify(bm,geom=bm.faces[:],thickness=thick); bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        ed=[x for x in bm.edges if len(x.link_faces)==2 and x.calc_face_angle(0)>math.radians(60)]
        bmesh.ops.bevel(bm,geom=ed,offset=bev,segments=2,affect='EDGES',clamp_overlap=True)
        for f in bm.faces: f.material_index=mat
        return bm
    D=math.degrees
    visor=lambda a,e: abs(D(a))<62 and -14<D(e)<21
    dome=lambda a,e: not visor(a,e) and not (abs(D(a))<62 and D(e)<=-14) and D(e)>-34
    jaw=lambda a,e: abs(D(a))<74 and -40<D(e)<-13
    add('Helmet','head',shell(dome,lambda a,e:0.,1.1,PLATE),
        shell(visor,lambda a,e:-.9,.5,GLASS,.1),
        shell(jaw,lambda a,e:.5+.9*max(0,math.cos(a*1.2)),1.1,PLATE),
        shell(lambda a,e: abs(D(a))<68 and 19<D(e)<31,lambda a,e:.8,1.2,TRIM))
    for s in(1,-1):
        add('Helmet','head',tube((s*10.4,-.5,168.5),(s*12.6,-.5,168.5),3.4,TRIM,18,3.0),tube((s*12.5,-.5,168.5),(s*13.0,-.5,168.5),1.7,PLATE,14),
            box((s*6.3,10.6,160.8),(2.6,4.2,3.0),TRIM,.4,(0,0,-s*28)))
    add('Helmet','head',box((0,-2,182.0),(3.4,17,1.6),TRIM,.5,(3,0,0)),tube((12.,-3.5,171),(12.6,-6.5,186),.35,TRIM,8,.2,0))

def torso():
    A,B=Vector((0,1.5,108)),Vector((0,1.0,150)); F=Vector((0,1,0)); w=Wrap(A,B,F)
    T=lambda z:(z-108)/42
    add('Chest','spine_05',
        w.plate(T(124.5),T(146),-66,66,.7,1.6,PLATE,11,25,.9,lambda v:(.0+.18*v*v,1-.30*max(0,abs(v)-.45)/.55*1.0),10,.6,24),
        w.plate(T(128),T(140),-30,-5,2.3,.9,PLATE,6,8,.2,None,10,.4,24),w.plate(T(128),T(140),5,30,2.3,.9,PLATE,6,8,.2,None,10,.4,24),
        w.plate(T(123),T(125.6),-50,50,1.4,1.5,TRIM,4,21,0,None,10,.4,24))
    add('Back','spine_05',w.plate(T(122),T(147),112,248,.7,1.4,PLATE,11,25,.4,lambda v:(.10*v*v,1-.2*v*v),10,.5,24))
    add('Chest','spine_05',box((-7.5,18.0,127.0),(5,2.6,6),CLOTH,.5,(-6,0,0)),box((-1.8,18.6,127.0),(5,2.6,6),CLOTH,.5,(-6,0,0)),box((3.9,18.6,127.0),(5,2.6,6),CLOTH,.5,(-6,0,0)),
        box((8.2,16.2,139),(1.2,1.2,4.6),TRIM,.25,(0,0,-10)),tube((8.2,16.8,137.4),(8.2,18.0,137.4),.7,GLASS,12,.6,.1))
    # pack
    add('Pack','spine_05',box((0,-20.5,134),(25,9.5,26),PLATE,1.6),box((0,-26.2,137),(17,3.6,15),TRIM,.8),box((0,-26.0,126.5),(20,3.0,4),TRIM,.6),
        tube((-9.5,-25.4,122),(-9.5,-25.4,145),2.3,TRIM,16,None,.5),tube((9.5,-25.4,122),(9.5,-25.4,145),2.3,TRIM,16,None,.5),
        box((0,-20.5,148.4),(18,7,4.0),CLOTH,1.2),tube((10.2,-19,146),(10.8,-21,168),.35,TRIM,8,.18,0),box((0,-28.2,139.5),(5,.6,1.6),GLASS,.2))
    for s in(1,-1): add('Pack','spine_05',box((s*9.2,-1.5,151.6),(3.6,19,1.3),CLOTH,.4,(6,-s*9,0)))
    a=Wrap(Vector((0,2.6,96)),Vector((0,3.4,122)),F); U=lambda z:(z-96)/26
    for k,(z0,z1) in enumerate(((116.4,121.6),(110.8,116.6),(105.4,111.0))): add('Abdomen','spine_02',a.plate(U(z0),U(z1),-48+k*3,48-k*3,.5+.25*k,1.0,PLATE,5,17,.3,lambda v:(.25*v*v,1.),8,.35,22))
    add('Belt','pelvis',a.plate(U(98.2),U(102.6),0,360,.5,1.0,CLOTH,4,41,0,None,8,.3,21))
    for ang,sx,sz in((-62,6,8),(-88,5,9),(62,6,8),(88,5,9),(150,8,7),(210,8,7),(-30,4.4,6),(30,4.4,6)):
        r=a.radius(U(100),math.radians(ang)) or 15; d=a.x*math.cos(math.radians(ang))+a.y*math.sin(math.radians(ang)); p=Vector((0,2.7,98.5))+d*(r+2.9)
        add('Belt','pelvis',box(p,(sx,3.6,sz),CLOTH,.6,(0,0,math.degrees(math.atan2(d.y,d.x))-90)))
    add('Belt','pelvis',a.plate(U(94.0),U(100.0),-17,17,1.2,1.0,PLATE,5,9,.3,lambda v:(.5*v*v,1.),6,.35,21))

def limbs():
    F=Vector((0,1,0))
    for s,S in((1,'L'),(-1,'R')):
        q=lambda n:Vector((s*J[n+'_l'].x,J[n+'_l'].y,J[n+'_l'].z)); b_=lambda n:n+('_l' if s>0 else '_r')
        ua,la,ha,th,ca,fo=map(q,('upperarm','lowerarm','hand','thigh','calf','foot')); out=Vector((s,0,.35))
        w=Wrap(ua-(la-ua)*.12,la,out)
        add('Shoulder'+S,b_('upperarm'),w.plate(-.12,.42,-82,82,1.5,1.5,PLATE,10,19,1.3,lambda v:(.22*v*v,1-.32*v*v),12,.55,13),w.plate(.36,.56,-62,62,1.0,1.1,TRIM,5,15,.3,lambda v:(0,1-.3*v*v),10,.4,12),
            w.plate(.02,.20,-20,20,3.6,.7,TRIM,4,7,0,None,12,.3,13))
        w=Wrap(la,ha,Vector((s*.75,-.65,.25)))
        add('Forearm'+S,b_('lowerarm'),w.plate(.12,.86,-98,98,.6,1.0,PLATE,9,19,.35,lambda v:(.10*v*v,1-.10*v*v),8,.4,9),w.plate(.30,.66,-28,28,1.7,.8,TRIM,5,7,.1,None,8,.3,9),w.plate(-.06,.12,-55,55,1.4,1.2,PLATE,5,11,.8,lambda v:(.3*v*v,1.),8,.45,9))
        w=Wrap(ca,th,Vector((s*.62,.8,0)))
        add('Thigh'+S,b_('thigh'),w.plate(.24,.74,-72,72,.7,1.1,PLATE,9,17,.6,lambda v:(.10*v*v,1-.22*v*v),10,.45,14),w.plate(.60,.66,-88,88,1.2,.7,CLOTH,3,17,0,None,10,.2,14))
        o=w.A.lerp(w.B,.5); r=w.radius(.5,0) or 9; add('Thigh'+S,b_('thigh'),box(o+w.x*(r+3.0),(6.5,3.2,11),CLOTH,.6,(0,0,math.degrees(math.atan2(w.x.y,w.x.x))-90)))
        w=Wrap(fo,ca,F)
        add('Shin'+S,b_('calf'),w.plate(.10,.84,-78,78,.6,1.0,PLATE,11,17,.6,lambda v:(.10*v*v,1-.16*v*v),10,.45,11),w.plate(.22,.70,-14,14,1.9,.8,TRIM,7,7,.2,None,10,.3,11),
            w.plate(.86,1.10,-62,62,1.5,1.4,PLATE,7,13,1.4,lambda v:(.18*v*v,1-.18*v*v),8,.55,11))
        # boot: a tall sole and a toe cap
        x=s*15.0
        add('Boot'+S,b_('foot'),box((s*14.6,3.6,1.1),(10.4,28.5,2.6),TRIM,.7,(0,0,-s*8)),box((s*15.9,13.2,4.3),(9.6,8.6,5.2),PLATE,1.7,(-10,0,-s*8)))
        w=Wrap(Vector((s*14.1,-1,3)),Vector((s*13.6,-.6,17)),F); add('Boot'+S,b_('foot'),w.plate(.45,1.0,-100,260,.6,.8,CLOTH,5,25,0,None,6,.3,11))
helmet(); torso(); limbs()

out={}; tris=0
me_all=[]
for n,(bone,bms) in PARTS.items():
    bm=bmesh.new()
    for x in bms:
        m=bpy.data.meshes.new('t'); x.to_mesh(m); bm.from_mesh(m); x.free()
    bmesh.ops.triangulate(bm,faces=bm.faces[:]); bm.verts.index_update(); bm.normal_update()
    home=REF[bone].inverted()   # stored in the space of the bone that carries the piece
    out[n]=dict(bone=bone,v=[[round(c,2) for c in home@v.co] for v in bm.verts],t=[[v.index for v in f.verts] for f in bm.faces],m=[f.material_index for f in bm.faces]); tris+=len(bm.faces)
    m=bpy.data.meshes.new(n); bm.to_mesh(m); o=bpy.data.objects.new(n,m); bpy.context.collection.objects.link(o); me_all.append(o); bm.free()
with open(os.path.join(ROOT,'Scripts','art','soldier_armor.json.gz'),'wb') as f: f.write(gzip.compress(json.dumps(dict(folder='/Game/Ashes/Characters/Soldier',prefix='SM_Soldier_',slots=[[s,'/Game/Ashes/Materials/M_HumanMetal'] for s in ('Plate','Trim','Visor','Cloth')],pieces=out),separators=(',',':')).encode(),9,mtime=0))
print('PIECES',len(out),'TRIS',tris)
if not ARGS: sys.exit(0)
HERE=os.path.join(ARGS[0],'')
if len(ARGS)>1:   # the same pieces on the other body
    BV,BT=read_body('SKM_%s_Simple'%ARGS[1]); BT=BT[:,[0,2,1]]; other=read_joints('SKM_%s_Simple'%ARGS[1])
    for o in me_all: o.matrix_world=other[out[o.name]['bone']]@REF[out[o.name]['bone']].inverted()
# ---- preview
S=bpy.context.scene
for o in list(S.objects):
    if o not in me_all: bpy.data.objects.remove(o)
def mat(n,c,rough,metal=0.,em=0):
    m=bpy.data.materials.new(n); m.use_nodes=True; p=m.node_tree.nodes['Principled BSDF']; p.inputs['Base Color'].default_value=(*c,1); p.inputs['Roughness'].default_value=rough; p.inputs['Metallic'].default_value=metal
    if em: p.inputs['Emission Color'].default_value=(*c,1); p.inputs['Emission Strength'].default_value=em
    return m
M=[mat('plate',(.085,.095,.075),.5,.25),mat('trim',(.03,.032,.035),.45,.5),mat('glass',(.75,.32,.06),.12,.9),mat('cloth',(.07,.055,.038),.9)]
for o in me_all:
    for m in M: o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth=True
    o.data.set_sharp_from_angle(angle=math.radians(35))
m=bpy.data.meshes.new('body'); m.from_pydata([tuple(map(float,v)) for v in BV],[],[tuple(map(int,t)) for t in BT]); m.update(); o=bpy.data.objects.new('body',m); o.data.materials.append(mat('suit',(.035,.036,.038),.8)); [setattr(p,'use_smooth',True) for p in m.polygons]; S.collection.objects.link(o)
bpy.ops.mesh.primitive_plane_add(size=900,location=(0,0,0)); bpy.context.object.data.materials.append(mat('g',(.12,.12,.12),.9))
def light(loc,e,size,c): 
    l=bpy.data.lights.new('l','AREA'); l.energy=e; l.size=size; l.color=c; o=bpy.data.objects.new('l',l); o.location=loc; o.rotation_euler=(Vector((0,0,100))-Vector(loc)).to_track_quat('-Z','Y').to_euler(); S.collection.objects.link(o)
light((260,260,330),9.e5,120,(1,.93,.82)); light((-300,60,220),2.2e5,220,(.6,.75,1)); light((40,-330,300),6e5,120,(.8,.9,1))
S.world=bpy.data.worlds.new('w'); S.world.use_nodes=True; S.world.node_tree.nodes['Background'].inputs[0].default_value=(.10,.12,.15,1)
S.render.engine='CYCLES'; S.cycles.samples=14; S.cycles.use_denoising=True; S.render.threads_mode='FIXED'; S.render.threads=3; S.render.resolution_x=430; S.render.resolution_y=760
S.view_settings.view_transform='AgX'
cam=bpy.data.cameras.new('c'); cam.lens=70; co=bpy.data.objects.new('c',cam); S.collection.objects.link(co); S.camera=co
import time
for k,p in enumerate(((150,430,150),(-230,-400,170))):
    co.location=p; co.rotation_euler=(Vector((0,0,92))-Vector(p)).to_track_quat('-Z','Y').to_euler(); S.render.filepath=HERE+'view%d.png'%k; t=time.time(); bpy.ops.render.render(write_still=True); print('render',time.time()-t)
