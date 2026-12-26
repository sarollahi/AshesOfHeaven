"""Paints Erebus from orbit for the opening and the end of the chapter: whole, on fire and burnt out.

    blender -b --factory-startup -P Scripts/art/PaintErebus.py -- OUTPUT [width]

Only Blender's own Python with numpy is needed; nothing is rendered by Blender. The three pictures show the
same planet from the same place, so the game can let one eat its way into the other (AHStoryShapes.cpp, which
repeats MIDDLE and RADIUS). Everything is worked out in linear light and turned into a picture at the end; 2048 wide takes about 25 minutes and 3 GB.
"""
import math,os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
from glow import blur,save
ARGS=sys.argv[sys.argv.index('--')+1:]; OUT=ARGS[0]; WIDE=int(ARGS[1]) if len(ARGS)>1 else 2048
W=WIDE*2; H=W*9//16                                      # worked out twice as large, for soft edges and small lights
MIDDLE=(.62*16/9,1.62); RADIUS=1.30                      # in heights of the picture, Y down
SUN=np.array([.80,.47,-.44],np.float32); SUN/=np.linalg.norm(SUN)
HEART=np.array([-.36,.80,.48],np.float32); HEART/=np.linalg.norm(HEART)   # the Cathedral, where the fire begins
F=np.float32

y,x=np.mgrid[0:H,0:W].astype(F); x=(x+.5)/H; y=(y+.5)/H
nx=(x-MIDDLE[0])/RADIUS; ny=-(y-MIDDLE[1])/RADIUS; r=np.sqrt(nx*nx+ny*ny); on=r<1
nz=np.sqrt(np.maximum(0,1-r*r)); rows=np.where(on)
g=np.stack([nx,ny,nz],-1)[rows]                          # places on the planet, only those that are seen
rng=np.random.default_rng(9); PERM=rng.permutation(256).astype(np.int32); PERM=np.concatenate([PERM,PERM]); GRAD=rng.normal(size=(256,3)).astype(F); GRAD/=np.linalg.norm(GRAD,axis=1,keepdims=True)
def noise(p):
    i=np.floor(p).astype(np.int32); f=p-i; i&=255; u=f*f*f*(f*(f*6-15)+10); out=np.zeros(len(p),F)
    for c in range(8):
        d=np.array([c&1,c>>1&1,c>>2&1]); q=GRAD[PERM[PERM[PERM[(i[:,0]+d[0])&255]+((i[:,1]+d[1])&255)]+((i[:,2]+d[2])&255)]]
        w=np.where(d,u,1-u).prod(1); out+=w*((f-d)*q).sum(1)
    return out.astype(F)*1.5
def fbm(p,o,gain=.5,ridge=False):
    s=np.zeros(len(p),F); a=1.; t=0.
    for k in range(o):
        n=noise(p*(2.03**k)+k*17.3); s+=a*((1-np.abs(n)*2)**2 if ridge else n); t+=a; a*=gain
    return s/t
def step(a,b,v): v=np.clip((v-a)/(b-a),0,1); return v*v*(3-2*v)
def full(v,back=0.):
    o=np.full((H,W),back,F); o[rows]=v; return o
def mix(a,b,t): return a+(b-a)*t[...,None]
C=lambda *c: np.array(c,F)

# --- the ground -------------------------------------------------------------------------------------------
turn=.7; R=np.array([[math.cos(turn),0,-math.sin(turn)],[0,1,0],[math.sin(turn),0,math.cos(turn)]],F); G=g@R.T
warp=np.stack([fbm(G*1.6+s,4) for s in (3.,31.,57.)],-1)
land=fbm(G*2.3+warp*.45+11,11,.55); hills=fbm(G*6.5+warp*.5+71,9,.54,True); height=land*.75+(hills-.55)*.32
shade=full(height); dy,dx=np.gradient(shade); k=H*.026
bump=np.stack([nx-dx*k,ny+dy*k,nz],-1); bump/=np.maximum(1e-6,np.linalg.norm(bump,axis=-1,keepdims=True)); bump=bump[rows]
stone=mix(np.broadcast_to(C(.030,.032,.036),(len(G),3)),C(.215,.150,.098),step(-.30,.10,height)); stone=mix(stone,C(.42,.35,.28),step(.10,.42,height)); stone=mix(stone,C(.10,.055,.035),step(.55,.85,hills)*.7)
stone*=(1+.55*fbm(G*38,4))[...,None]

# --- the clouds -------------------------------------------------------------------------------------------
band=G*np.array([1.5,2.9,1.5],F); swirl=np.stack([fbm(band*.9+s,5) for s in (101.,133.,177.)],-1)
raw=fbm(band*1.25+swirl*1.9+7,11,.58); cloud=step(-.10,.34,raw)*(.30+.70*step(-.30,.16,fbm(G*1.1+201,3)))
cl=full(cloud); sx,sy=int(round(SUN[0]*H*.006)),int(round(-SUN[1]*H*.006)); shadow=np.roll(cl,(-sy,-sx),(0,1))[rows]
cy,cx=np.gradient(full(raw)); cb=np.stack([nx-cx*H*.035,ny+cy*H*.035,nz],-1); cb/=np.maximum(1e-6,np.linalg.norm(cb,axis=-1,keepdims=True)); cb=cb[rows]

# --- light ------------------------------------------------------------------------------------------------
sun=g@SUN; day=step(-.10,.30,sun); low=C(1.,.56,.28); high=C(1.,.93,.84)
glow=mix(np.broadcast_to(low,(len(G),3)),high,step(.0,.42,sun))*2.7
lit=np.maximum(0,bump@SUN)*step(-.06,.10,sun); litc=(np.maximum(0,cb@SUN)*.75+.25*np.maximum(0,sun+.05))*step(-.10,.10,sun)
rim=(1-g[:,2])
def air(fire):
    """what the air adds inside the disc, and the shine outside of it"""
    lg=step(-.45,.75,(nx*SUN[0]+ny*SUN[1])/np.maximum(r,1e-6)); c=mix(np.broadcast_to(C(.10,.20,.36),(H,W,3)),C(.62,.66,.70),lg**2); c=mix(c,C(1.,.60,.30),np.exp(-((lg-.42)/.16)**2)*.6)
    s=.05+1.15*lg**1.6
    if fire: c=mix(c,C(1.15,.30,.075),np.full((H,W),fire,F)); s=np.maximum(s*.8,.55*fire)
    out=np.where(on,0,np.exp(-np.maximum(0,r-1)/.0075)*.62+np.exp(-np.maximum(0,r-1)/.034)*.055)
    ins=np.where(on,.46*np.exp(-nz/.11)+.075*np.exp(-nz/.42),0)
    return c*(s*(out+ins))[...,None]
def stars():
    im=np.zeros((H,W,3),F); q=np.random.default_rng(4); n=int(2600*(WIDE/2048)**2)
    for _ in range(n):
        px,py=q.integers(2,W-4),q.integers(2,H-4); m=.02+.9*q.random()**9; t=q.random(); c=C(1.,.82+.1*t,.66+.4*t)*m
        im[py:py+2,px:px+2]+=c
        if m>.25: im[py-2:py+4,px:px+2]+=c*.22; im[py:py+2,px-2:px+4]+=c*.22
    p=np.stack([x*1.3,y*1.3,np.zeros_like(x)],-1).reshape(-1,3).astype(F); dust=np.clip(fbm(p+5,6).reshape(H,W)+.15-np.abs((y-.35)-(x-.8)*.35)*.9,0,1); im+=dust[...,None]*C(.020,.022,.030)
    return im*np.clip((r-1.004)/.03,0,1)[...,None]
SPACE=stars()

# --- the colony: towns on the dark side, roads between them ---------------------------------------------------
q=np.random.default_rng(21); towns=[]
for t in range(17):
    a=t/16; X=-.60+.62*a+.07*(q.random()-.5); Y=.655+.125*math.sin(a*5.2)+.13*(q.random()-.5); towns.append(np.array([X,Y,math.sqrt(max(.02,1-X*X-Y*Y))],F))
town=np.zeros(len(g),F)
for t,c in enumerate(towns): d=np.linalg.norm(g-c/np.linalg.norm(c),axis=1); s=.006+.017*q.random()**1.6; town+=np.exp(-(d/s)**1.1)*(.5+.6*q.random())
road=np.zeros(len(g),F)
for a,b in list(zip(towns,towns[1:]))+[(towns[3],towns[7]),(towns[8],towns[12])]:
    e=b-a; t=np.clip(((g-a)@e)/(e@e),0,1); d=np.linalg.norm(g-(a+t[:,None]*e)-warp*.012,axis=1); road=np.maximum(road,np.exp(-(d/.0016)**2))
# streets run on a grid that is turned a little in every quarter; blocks of light and dark in between
u,v=G[:,0]*1.0+G[:,2]*.6,G[:,1]; an=np.floor(fbm(G*9,2)*5)*.5; cu,su=np.cos(an),np.sin(an); a,b=(u*cu-v*su)*120,(u*su+v*cu)*120; fine_a,fine_b=a*8.7,b*8.7
grid=np.maximum(np.exp(-(np.abs(a-np.round(a))/.10)**2),np.exp(-(np.abs(b-np.round(b))/.10)**2)); cell=PERM[(PERM[np.round(fine_a).astype(int)&255]+np.round(fine_b).astype(int))&255]/255.
town=np.minimum(town,1.15); lights=town*(.55+.75*grid)*step(.45,1.05,cell+town*.45)*(.55+.9*step(-.2,.3,fbm(G*60,3)))+road*.30*step(-.25,.2,fbm(G*120,2))
night=1-step(-.20,.06,sun); LIGHTS=(lights*night*(1-.70*cloud))[:,None]*mix(np.broadcast_to(C(1.,.50,.17),(len(G),3)),C(1.,.86,.66),step(.75,.98,cell))*1.7

def finish(col,name,fire,bloom):
    im=np.zeros((H,W,3),F); im[rows]=col; im+=air(fire)+SPACE*(1-.5*fire); im=im.reshape(H//2,2,WIDE,2,3).mean((1,3))
    im+=blur(im,WIDE/220)*bloom+blur(im,WIDE/48)*bloom*.55+blur(np.maximum(0,im-.6),WIDE/16)*.22
    # the sun itself is just behind the edge
    sx,sy=x[::2,::2],y[::2,::2]; d=np.sqrt((sx-(MIDDLE[0]+RADIUS*SUN[0]/np.hypot(*SUN[:2])))**2+(sy-(MIDDLE[1]-RADIUS*SUN[1]/np.hypot(*SUN[:2])))**2); im+=(np.exp(-d/.10)*.55+np.exp(-d/.34)*.10)[...,None]*C(1.,.80,.56)
    im*=1.12; im=im*(2.51*im+.03)/(im*(2.43*im+.59)+.14); im=np.clip(im,0,1)
    im=np.where(im<.0031308,im*12.92,1.055*im**(1/2.4)-.055); save(bpy,name,im,OUT)

base=stone*(lit*(1-.62*shadow))[:,None]*glow+stone*.0035*C(.6,.8,1.1)
white=C(.80,.81,.83)*(litc[:,None]*glow*.62)+C(.0016,.0022,.0032)
finish(mix(base,white,np.clip(cloud*1.05,0,.97))+LIGHTS,'Erebus',0.,.10)

# --- on fire ----------------------------------------------------------------------------------------------
crack=fbm(G*7+warp*2.4+301,10,.60,True); veins=step(.50,.92,crack); fine=fbm(G*30+warp*3+331,6,.6,True)
heat=np.clip(.30+.55*veins+.55*step(-.1,.35,land)*fine+.30*fbm(G*3+401,5),0,1.6)
hot=mix(np.broadcast_to(C(.16,.016,.003),(len(G),3)),C(1.05,.21,.026),np.clip(heat,0,1)**1.5); hot=mix(hot,C(3.4,1.75,.62),step(.74,1.36,heat+veins*.35))
veil=np.clip(cloud*.55,0,.6); finish(mix(hot,C(.62,.15,.030),veil)*(.80+.2*g[:,2:]),'ErebusFire',.50,.12)

# --- burnt out: a dark crust, veins that still glow, smoke lit from below ---------------------------------------
smoke=step(-.10,.42,fbm(band*1.0+swirl*2.3+warp+511,11,.58)); ember=(veins**1.6*(.35+.9*fine)*step(-.38,.12,fbm(G*2.1+601,5)))[:,None]*C(2.3,.42,.050)
crust=stone*.16*(lit[:,None]*glow+.01)+ember+C(.012,.0034,.0016)
near=blur(full(ember[:,0])[...,None],W/120)[...,0][rows]
soot=C(.115,.098,.088)*(litc[:,None]*glow*.75)+np.clip(near,0,1)[:,None]*C(.95,.20,.036)*.42+C(.0024,.0014,.0012)
finish(mix(crust,soot,np.clip(smoke*1.0,0,.93)),'ErebusBurnt',.60,.13)
