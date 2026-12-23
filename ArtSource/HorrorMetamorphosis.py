"""Ten separate silhouettes; stages are authored in local bind space, +X forward.
A smooth continuous warp is applied to ALL geometry AND its pivots, keeping every
existing joint and animation channel. Stage I never enters this recipe.
Non-gory material vocabulary: weathered hide, hollow dark fabric, bleached horn.
"""

hide=0x777663; crease=0x373e39; chalk=0xabaa8e; bark=0x505a50; bruised=0x69604e
hollow=0x142427; frost=0xa6ada2; wax=0x8b846a
def bind(j): joint(j,parts[j][1])
def choose(a,b,c):return (a,b,c)[rank-1]
def lim(x):return min(1.,max(0.,x))
def smooth(v):v=lim(v);return v*v*(3-2*v)
def bend(p,id):
 x,y,z=p
 stage=(.42,.72,1.)[rank-1]
 if id<7:
  # Deform *about* a midsagittal plane, not by shearing the entire
  # creature against it. Paired shoulders/hips stay level in bind pose.
  hip=(.435,.287,.49,.432,.398,.466,.458)[id]
  shoulder=(.78,.555,.812,.778,.713,.824,.776)[id]
  t=smooth((z-hip)/(shoulder-hip));head=smooth((z-shoulder)/.18)
  # Small sagittal posture differences: proud helmet, gathered listener,
  # short compressed bellows. The narrow neck does not turn into a hook.
  gather=(.035,.078,.009,.017,.023,.033,.011)[id]
  compression=(.018,.053,.012,.022,.032,.026,.012)[id]
  x=x+stage*(gather*t+(.014 if id==1 else .004)*head)
  z=z-stage*(compression*t+(.016 if id==1 else .003)*head)
  # Retain the clear shoulder/forearm gap. The carrier props stay aligned
  # with their joint: this continuous map is shared by vertices and pivots.
  y*=1+stage*t*((.016,.064,-.018,.011,.025,-.021,.048)[id])*(1-.50*head)
  return x,y,z
 if id==7:
  # Bilateral shell settling. Never deform the distal warning legs.
  body=smooth((.24-abs(y))/.16); rear=smooth((.10-x)/.37)
  return x,y,z+stage*.034*rear*body*smooth(z/.16)
 if id==8:
  # Shortened annuli still coil around the original long body axis.
  tail=smooth((.16-x)/.45)
  return x+.018*stage*tail,y*(1-.17*stage*tail),z+.014*stage*tail
 # Splayed sections in the lid supply its decayed silhouette. Racking the
 # entire hinge made the teeth appear attached to a diagonally falling box.
 h=smooth((z-.30)/.27)
 return x-.018*stage*h,y,z-.011*stage*h
def morph_mesh(id):
 for mesh,pv,_ in parts.values():
  old=tuple(pv);pv[:]=bend(old,id)
  for v in mesh.verts:v.co=bend(v.co,id)
# Closed irregular tapered sweep. Unlike a pile of cones the edge, back and
# interior meet at a continuous surface; panels show a true split/hollow.
def skin(path,width,depth,color,seed=0,sides=8):
 pp=list(map(V,path));rings=[];cs=next(cols for m,_,cols in parts.values() if m is bm)
 if color not in cs:cs.append(color)
 def face(v):
  f=bm.faces.new(v); f.material_index=cs.index(color)
 for i,(p,w,h) in enumerate(zip(pp,width,depth)):
  tangent=(pp[min(i+1,len(pp)-1)]-pp[max(0,i-1)]).normalized()
  no=V((1,0,0)) if abs(tangent.x)<.84 else V((0,1,0))
  across=tangent.cross(no).normalized();outward=tangent.cross(across).normalized()
  vs=[]
  for j in range(sides):
   a=2*pi*j/sides
   f=1+.095*sin(j*2.7+i*1.13+seed)+.054*sin(j*4.19-i*.7+seed*.83)
   vs.append(bm.verts.new(p+across*(w*f*cos(a))+outward*(h*f*sin(a))))
  rings.append(vs)
 face(tuple(reversed(rings[0])))
 for a,b in zip(rings,rings[1:]):
  for k in range(sides):face((a[k],a[(k+1)%sides],b[(k+1)%sides],b[k]))
 face(rings[-1])
def shred(p,end,w,c,seed,sag=.018):
 p=V(p);e=V(end);d=e-p
 pts=[p,p+d*.23+V((sag,0,.01)),p+d*.59+V((sag*1.27,.014*sin(seed),.012)),p+d*.80+V((-.009,-.013*cos(seed),-.003)),e]
 skin(pts,[w*.35,w,w*.79,w*.37,.002],[w*.25,w*.36,w*.28,w*.16,.001],c,seed,7)
def hook(a,b,c,r,mat=chalk):
 skin([a,b,c],[r*.7,r,.001],[r*.46,r*.52,.001],mat,2,7)
def veil(rail,ends,belly,col,seed=0,holes=()):
 """A load-bearing, double-sided folded membrane. Rail=sewn edge, ends=frayed.
 Empty cells expose underlying silhouette/shadow; wrinkle amplitude is geometric."""
 cs=next(cols for m,_,cols in parts.values() if m is bm)
 for c in (col,crease):
  if c not in cs:cs.append(c)
 n=len(rail);N=5;vs={}
 for k in range(n):
  a,b=V(rail[k]),V(ends[k])
  for j in range(N+1):
   t=j/N
   for back in (0,1):
    p=a.lerp(b,t);p.x+=belly*sin(t*pi)+.012*cos(k*2.37+seed)*(t*.66+.34)-.006*back;p.y+=.009*sin(k*2.13+t*3+seed)*sin(t*pi)
    vs[k,j,back]=bm.verts.new(p)
 def panel(v,c):
  f=bm.faces.new(v);f.material_index=cs.index(c)
 for k in range(n-1):
  for j in range(N):
   if (k,j) in holes: continue
   for b,c in [(0,col),(1,crease)]:
    inds=[(k,j),(k+1,j),(k+1,j+1),(k,j+1)]
    if b:inds.reverse()
    panel([vs[i,h,b] for i,h in inds],c)
   for adj,a,d in [((k-1,j),(k,j),(k,j+1)),((k+1,j),(k+1,j+1),(k+1,j)),((k,j-1),(k+1,j),(k,j)),((k,j+1),(k,j+1),(k+1,j+1))]:
    if adj in holes or not (0<=adj[0]<n-1 and 0<=adj[1]<N):
     panel([vs[*a,0],vs[*d,0],vs[*d,1],vs[*a,1]],crease)


def corridor_read(idx):
 # Make distant head-on views tell the same story as 3/4 and side portraits.
 if idx==7:
  bind(1)
  q=choose(.085,.120,.154)
  veil([(.138,-.070,.195),(.168,-.084,.216),(.196,-.074,.215),(.218,-.054,.205)],
       [(.188,-.094,.172+q*.41),(.203,-.096-q*.53,.205+q*.73),(.245,-.089-q*.55,.205+q),(.263,-.072,.215+q*.65)],
       .008,hide,6)
  if rank>=2:
   hook((.204,.077,.174),(.258,.114,.114),(.294,.143,.154),.026,wax)
  if rank==3:
   veil([(.146,.06,.174),(.172,.073,.192),(.188,.063,.205)],
        [(.209,.102,.235),(.228,.151,.255),(.275,.092,.246)],.021,bark,1)
 elif idx==8:
  bind(1)
  # Not radial sun rays: a torn lip unrolls to only ONE side of the sucker,
  # becoming an open perforated hood. The original central sucker stays open.
  q=choose(.024,.071,.104)
  veil([(.208,.013,.213),(.229,.052,.208),(.245,.068,.185),(.251,.069,.155),(.24,.062,.126)],
       [(.233,.037,.231+q*.30),(.267,.086+q*.49,.237+q*.48),(.286,.090+q,.209+q*.26),(.293,.099+q,.163),(.278,.084+q*.66,.113)],
       .016, wax,7,[(1,3)] if rank==3 else ())
  if rank>=2:
   shred((.21,-.068,.159),(.23,-.119-.027*(rank-2),.075),.029,bruised,9)
  if rank==3:
   funnel(.27,.112,.221,.023,.034,.032,bark)
 elif idx==4:
  bind(8)
  # The dish handle and elbow stay intact while the far side of the collector
  # turns upwards; raised rim can be seen from straight down a corridor.
  geom=parts[8][0];q=choose(.045,.085,.110)
  for v in geom.verts:
   x,y,z=v.co
   m=smooth((-.214-y)/.13)*smooth((z-.49)/.10)
   v.co.z+=q*m*(.70+.30*sin(18*x));v.co.x+=q*.22*m

decay_script=root/'ArtSource'/'MaterialDecay.py'
exec(compile(decay_script.read_text(encoding='utf8'),str(decay_script),'exec'),globals())

def metamorph(idx):
 if not rank:return
 # Start with the original identity. Keep one primary material failure and
 # its native backing instead of stacking three silhouette treatments over it.
 # The spider's empty shell and parasite's lip are functional landmarks.
 if idx in (4,7,8):corridor_read(idx)
 decay_specimen(idx)
 focal_repair(idx)
 morph_mesh(idx)
 if idx==7:
  # The broken asymmetric breast case hangs lower, but the web-casting front
  # limbs still hinge inside the original thorax, not from the hanging skin.
  # Re-seat each anchor in the hard shell and blend only the first section
  # of its coxa. Knees/toes remain planted and all six walking legs keep their
  # actual morphed sockets. Both rigid display paths consume this same bind.
  for j in (2,6):
   limb,pivot,_=parts[j]
   delta=max(0.,.181-pivot.z)
   for v in limb.verts:
    d=((v.co.x-pivot.x)**2+(v.co.y-pivot.y)**2)**.5
    v.co.z+=delta*(1-smooth(d/.15))
   pivot.z+=delta
