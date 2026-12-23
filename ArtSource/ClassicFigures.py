"""Local art restoration for the 2.53 C3V1 pipeline, +X forward.
Shape language: v2.5.2 sprite_evolved_models.c, v2.5.1 sprite_actors.c.
No sprite pixels are used. Geometry, animation pivots and state-colour tags
are in the same format as the released native 3D game.
"""
ink=0x1a262c; dark=0x303c40; iron=0x566261; plate=0x899287
paper=0xbbb997; edge=0xc5c4a9; cloth=0x465453; dull=0x6b746c
ochre=0x9f865b; rust=0x805b48; void=0x080f14
lamp=0x1c9caaa; cold=0x19cc7c4; ember=0x1ce7662
names=['Listener','Choir','Needle','Photophage','Gleaner','Rummager','Gatekeeper','Loom','Siphon','Latch']
def rod(a,b,r,c=iron,n=7): bone(a,b,r,r,c,n)
def line(pts,r,c=iron):
 for a,b in zip(pts,pts[1:]): rod(a,b,r,c,6)
def shell(p,r,c=plate): oval(p,r,c,2)
def contour(zs,col,n=10):
 # tapered elliptical fabric/plate, hand-cut hem, genuine closed surface
 vs=[]
 for x,y,z,rx,ry,fray in zs:
  vs.append([bm.verts.new((x+rx*cos(2*pi*k/n),y+ry*sin(2*pi*k/n),z+fray*(.5+.5*cos(k*2.39)))) for k in range(n)])
 cs=next(a for b,p,a in parts.values() if b is bm)
 if col not in cs: cs.append(col)
 def face(v):
  f=bm.faces.new(v); f.material_index=cs.index(col)
 for low,hi in zip(vs,vs[1:]):
  for k in range(n): face((low[k],low[(k+1)%n],hi[(k+1)%n],hi[k]))
 face(vs[-1]);face(tuple(reversed(vs[0])))
def mask(x,y,z,h,w,blind=False):
 shell((x,y,z),(.074,w,h),plate)
 shell((x+.056,y,z-.004),(.030,w*.82,h*.87),dull if blind else ink)
 if blind:
  for s in (-1,1):
   yy=y+w*.41*s
   rod((x+.082,yy-.015,z+.017),(x+.084,yy+.015,z+.039),.0044,edge)
   rod((x+.084,yy+.015,z+.017),(x+.082,yy-.015,z+.039),.0044,edge)
  shell((x+.077,y,z-h*.37),(.017,w*.62,h*.38),void)
  for i in range(5):
   yy=y+w*(i-2)*.18
   bone((x+.089,yy,z-h*.16),(x+.092,yy,z-h*(.30+i%2*.06)),.0038,.001,ochre,5)
def strap(z,y,r,w=0.02):
 cube((.092,y,z),(.016,r,w),paper)
def ringx(x,y,z,ry,rz,r,c):
 pts=[(x,y+ry*cos(j*pi/8),z+rz*sin(j*pi/8)) for j in range(17)]
 line(pts,r,c)
def cable(p,side,size,length):
 x,y,z=p
 line([p,(x-.022,y+side*size*.65,z+.022),(x-.048,y+side*size,z-.04),(x-.021,y+side*size*1.08,z-length*.72),(x+.013,y+side*size*.89,z-length)],.007,ochre)
def shoulder_arm(k,s,w,sh,ho,wa,idx):
 sx=-.03 if idx in (1,5) else 0
 side=w+.015
 elbow=(.045 if idx in (1,4) else -.017,s*(side+.074),sh-(sh-wa)*.52)
 hand=(.084,s*(side+.09),wa)
 if idx==4 and s==-1: elbow=(.08,-.25,sh-.12);hand=(.17,-.27,sh-.13)
 if idx==6 and s==1: elbow=(.018,.285,sh-.18);hand=(.055,.34,sh-.30)
 shoulder=(sx,s*side,sh)
 joint(6+k,shoulder)
 shell(shoulder,(.058+(.034 if idx==6 else 0),.056,.060),iron)
 rod(shoulder,elbow,.024,dull)
 bone(V(shoulder).lerp(V(elbow),.16),V(shoulder).lerp(V(elbow),.68),.044,.034,plate)
 joint(8+k,elbow);shell(elbow,(.032,.034,.031),ochre);rod(elbow,hand,.019,dark)
 bone(V(elbow).lerp(V(hand),.14),V(elbow).lerp(V(hand),.68),.035,.023,iron)
 shell(hand,(.028,.025,.034),dull)
 for j in range(3):
  q=(hand[0]+.009*j,hand[1]+s*(j-1)*.014,hand[2]-.016)
  line([q,(q[0]+.012,q[1]+s*.006,q[2]-.034),(q[0]+.026,q[1],q[2]-.043-rank*.004)],.0065,paper)
def leg(k,s,w,hip,idx):
 a=(0,s*w*.47,hip); b=(.048,s*w*.64,hip*.53);foot=(-.03,s*w*.74,.048)
 if idx==1: b=(.12,s*w*.81,hip*.57)
 joint(2+k,a);shell(a,(.046,.041,.039),iron);rod(a,b,.026,dark)
 bone(V(a).lerp(V(b),.2),V(a).lerp(V(b),.72),.036,.027,dull)
 joint(4+k,b);shell(b,(.045,.046,.036),ochre);rod(b,foot,.019,ink)
 bone(V(b).lerp(V(foot),.06),V(b).lerp(V(foot),.65),.036,.023,plate)
 shell((.008,foot[1],.033),(.073,.034,.024),dark)
def cage(w,sh,hip,idx):
 x=-.015;mid=(sh+hip)*.5
 bone((x,0,hip),(x,0,sh),.036,.047,ink)
 shell((x,0,hip),(.076,w*.65,.054),dark)
 # negative space between ribs stays open, no reddened generic torso
 for j in range(5):
  t=(j+.5)/5; z=hip+(sh-hip)*(.15+.75*t);rw=w*(.61+.35*t)
  for s in (-1,1):
   line([(-.054,s*.02,z+.02),(-.042,s*rw,z+.025),(.048,s*rw,z),(.089,s*.034,z-.023)],.016 if j<4 else .022,plate if j%2==0 else dull)
 for s in (-1,1):
  rod((.087,s*.033,hip+.04),(.088,s*.048,sh-.015),.009,ochre)
  rod((-.05,s*w*.55,hip+.045),(-.064,s*w*.69,sh),.013,dark)
 shell((-.032,0,sh-.003),(.082,w,.047),iron)
 if rank>=1:
  cable((-.056,w*.70,sh-.01),1,.070+.025*rank,.13+.05*rank)
 if rank>=2:
  for j in range(rank+1):
   z=hip+.055+j*.045
   line([(.072,-.02,z),(.097,-w*.81,z-.02),(.114,-w*(.98+.10*rank),z-.054)],.010,paper)
 if rank==3:
  for s in (-1,1):
   cable((-.07,s*w*.75,sh+.005),s,.114,.28+.035*s)
   line([(-.063,s*w,sh),(-.11,s*(w+.061),sh+.073),(-.08,s*(w+.09),sh+.089)],.012,iron)
def mantle(idx,w,sh,hip):
 # v2.52 ChestCage explicitly covers the struts at stages I/II.
 # By III the left plate has torn loose; IV exposes the cage and tether.
 z0=hip+.034; z1=sh-.018;h=z1-z0
 def panel(side,width,low,high,drift=0,tilt=0):
  cy=side*(w-width*.50);x=.118+drift
  pts=[(x-.017,cy-width*.51,high-.016),(x,cy-width*.40,high),
       (x,cy+width*.44,high-.006),(x-.014,cy+width*.53,high-.025),
       (x+.003,cy+width*.43+tilt,low+.013),(x+.009,cy-width*.43+tilt,low)]
  cs=next(a for b,p,a in parts.values() if b is bm)
  def f(v,c):
   if c not in cs:cs.append(c)
   face=bm.faces.new(v);face.material_index=cs.index(c)
  vs=[bm.verts.new(q) for q in pts];back=[bm.verts.new((q[0]-.016,q[1],q[2])) for q in pts]
  f(tuple(reversed(vs)),plate);f(back,ink)
  for j in range(6):f((vs[j],vs[(j+1)%6],back[(j+1)%6],back[j]),dull)
  line([pts[0],pts[1],pts[2],pts[3]],.0046,edge)
  for k in range(3):
   z=low+(high-low)*(.22+k*.25)
   line([(x+.003,cy-width*.33,z),(x+.009,cy+width*.26,z+.011)],.0028,dull)
  for k in (-1,1):shell((x+.009,cy+k*width*.29,high-.022),(.005,.007,.007),ochre)
  cube((x+.013,cy+(width*.13),low+.034),(.005,min(.035,width*.48),.013),paper)
 if rank==1:
  # Localized failure of a single plate leaves the other side recognizably original.
  panel(1,w*.93,z0+.018,z1)
  panel(-1,w*.31,z0+h*.58,z1-.011,.003,-.012)
  return
 if rank>=2:
  # Only a residual edge survives on advanced bodies: broad areas are reauthored
  # as each specimen's own cast, sick lens, torn lining, or acoustic membrane.
  panel(1,w*(.28 if rank==2 else .18),z0+h*.59,z1-.031,.004,.012)
  return
 # The classic pair remains identical in tier I.
 for sign in (-1,1):panel(sign,w*.93,z0,z1,0)

def tallrobe(w,sh,hem,slim):
 n=12
 contour([(-.018,0,hem,.11,w*1.19,.030),(-.012,0,hem+.16,.092,w*1.06,0),(-.035,0,sh-.13,.082,w*.67,0),(-.025,0,sh,.068,w*.82,0)],cloth,n)
 for j in range(9):
  a=pi*(j-4)/9
  y=w*.98*sin(a);x=.112*cos(a)-.018
  z=hem+.026+.013*(j%3)
  line([(.059*cos(a)-.018,y*.61,sh-.035),(.091*cos(a)-.013,y*.83,(sh+hem)*.5),(x,y,z)],.0055,dull if j%3 else paper)
  if rank>=2 and j%2==0:bone((x,y,z+.14),(x+.014,y*1.16,z-.022*(j%3)),.022,.003,dark,5)
def human(idx):
 global parts
 w,sh,hip,hz,headH,headW,handZ=[
  (.145,.780,.435,.962,.113,.073,.32),(.23,.555,.287,.735,.105,.093,.21),
  (.087,.812,.49,1.227,.093,.055,.30),(.126,.778,.432,1.02,.103,.07,.32),
  (.157,.713,.398,.889,.083,.063,.29),(.108,.824,.466,1.050,.091,.063,.36),
  (.205,.776,.458,1.015,.118,.087,.40)][idx]
 start(names[idx]);joint(0,(0,0,hip));cage(w,sh,hip,idx);mantle(idx,w,sh,hip)
 if idx in [5,6]:tallrobe(w,.66 if idx==6 else .73,.035 if idx==6 else .042,idx==5)
 for k,s in enumerate((-1,1)):
  leg(k,s,w,hip,idx);shoulder_arm(k,s,w,sh,hz,handZ,idx)
 joint(1,(.018,0,sh+.029))
 rod((-.002,0,sh),(.018,0,hz-headH*.66),.020,plate)
 if idx==2:
  for j in range(6):shell((.011,0,sh+.05+j*.054),(.03,.039,.012),ochre)
 if idx<=2:
  x=.096 if idx==1 else .036; mask(x,0,hz,headH,headW,True)
  if idx==1:
   joint(0,(0,0,hip));shell((-.09,0,sh+.01),(.15,.167,.106),iron)
   for s in [-1,1]:bone((-.10,s*.16,sh+.038),(-.14,s*.23,sh-.016),.03,.012,dull)
  if rank:
   joint(1,(.018,0,sh+.029))
   for s in (-1,1):
    cable((x,s*headW,hz+.034),s,.014+.002*rank,.026+.004*rank)
    if rank>=2:rod((x,s*headW,hz),(x,s*(headW+.02+.009*rank),hz+.024),.007,paper)
 elif idx==3:
  mask(.055,0,hz,headH,headW)
  for j,(y,z) in enumerate([(-.029,.022),(.029,.022),(0,.061),(0,-.024)]):
   if j>=2 and rank<j:continue
   ringx(.135,y,hz+z,.019,.022,.004,ochre);shell((.140,y,hz+z),(.010,.015,.017),cold)
  if rank: cable((-.008,.051,hz+.085),1,.045+.02*rank,.15)
 elif idx==4:
  mask(.04,0,hz,headH,headW);shell((.122,0,hz+.012),(.011,.026,.029),cold)
  joint(8,(0,0,0));# The salvaged search dish faces the player obliquely; never an edge-on tray.
  center=V((.13,-.302,sh-.060))
  def dish(a,rad=1):
   return center+V((.071*sin(a)*rad,.164*cos(a)*rad,.076*sin(a)*rad))
  for jj in range(16):
   a=jj*pi/8;b=(jj+1)*pi/8
   line([dish(a),dish(b)],.010,edge)
   shape(bmesh.ops.create_icosphere,0x3928e7b,center,(.005,.006,.006),subdivisions=1,radius=1) if jj==0 else None
   cs=next(cs for mb,_,cs in parts.values() if mb is bm);cc=0x3928e7b if jj%3 else dull
   if cc not in cs:cs.append(cc)
   face=bm.faces.new([bm.verts.new(center+V((-.016,0,0))),bm.verts.new(dish(a)),bm.verts.new(dish(b))]);face.material_index=cs.index(cc)
   if jj%2==0:rod(center+V((.005,0,0)),dish(a,.91),.0025,ochre)
  for j in range(12):
   a=j*pi/6;b=(j+1)*pi/6
   shell(dish(a),(.005,.007,.005),paper)
  if rank>=2:
   for j in range(2+rank):rod((.08+.025*j,-.43,sh-.066),(.071+.025*j,-.44,sh-.11-.015*(j%2)),.005,ochre)
 elif idx==5:
  mask(.031,0,hz,headH,headW)
  for j in range(3):cube((.116,0,hz+.036-j*.031),(.013,.086,.008),paper)
  if rank>=2:line([(.124,.019,hz+.071),(.127,-.008,hz-.035),(.104,-.018,sh+.04)],.006,rust)
 else:
  contour([(.055,0,hz-.119,.03,.018,0),(.029,0,hz-.042,.075,.080,0),(.021,0,hz+.055,.094,.094,0),(.006,0,hz+.137,.008,.004,0)],plate,6)
  for j in range(3):cube((.114,0,hz+.037-j*.022),(.015,.081-j*.005,.010),cold)
  joint(9,(0,0,0));lx,ly=.075,.34
  rod((lx,ly,.062),(lx,ly,1.07),.010,dull)
  shell((lx,ly,.924),(.053,.050,.084),0x1d4b481)
  for s in (-1,1):line([(lx,ly+s*.023,.82),(lx,ly+s*.058,.90),(lx,ly+s*.052,.984),(lx,ly+s*.016,1.025)],.007,ink)
  if rank>=1:cable((lx,ly,.99),1,.045+.018*rank,.16)
  if rank>=2:
   joint(1,(.018,0,sh+.029))
   line([(.072,-.059,hz+.077),(.109,-.024,hz+.041),(.111,-.040,hz+.018)],.005,ink)
 metamorph(idx)
 if idx in (4,6):
  # Match the classic frontal character sheet: salvage dish on viewer left,
  # gate lantern on viewer right. Swap L/R joint IDs as well as coordinates:
  # the animation channel still owns its physical limb.
  mirrored={}
  for i,(mesh,pivot,colors) in parts.items():
   pivot.y=-pivot.y
   for v in mesh.verts:v.co.y=-v.co.y
   bmesh.ops.reverse_faces(mesh,faces=list(mesh.faces))
   mirrored[(i^1) if i>=2 else i]=(mesh,pivot,colors)
  parts=mirrored
 save(idx)
def arthropod(idx):
 start(names[idx])
 if idx==7:
  joint(0,(0,0,.193))
  if rank==0: shell((-.072,0,.215),(.226,.182,.153),iron)
  else:
   # The creature's original whole dorsal shield really splits. The gap is
   # not a painted stripe: the spine and tendon can be seen between lobes.
   a=(.014,.048,.088)[rank-1]
   shell((-.073,0,.184),(.194,.103,.069),crease)
   shell((-.081,.068+a*.25,.222),(.216,.102,.135),iron)
   shell((-.099-a*.57,-.077-a*.75,.223+a*.51),(.202,.105,.119-a*.21),bark)
   for n in range(3):
    x=-.183+.086*n
    skin([(x,.073,.251),(x-.018,.037,.291),(x+.015,-.031,.285+a*.31),(x-.016,-.082-a*.50,.28+a*.34)],
         [.009,.014,.010,.009],[.007,.009,.007,.008],wax,n,6)
  for j in range(5):
   x=-.213+j*.075
   # transverse metal slats across the back, a hallmark of the paper specimen
   if rank<2:line([(x,-.146,.245),(x,-.087,.328),(x,0,.359),(x,.092,.327),(x,.148,.243)],.011,plate if j%2 else ochre)
   else:
    line([(x,-.188,.254),(x-.015,-.139,.332),(x-.026,-.069,.363+.016*rank)],.011,plate if j%2 else ochre)
    if rank==2 or j%2:line([(x,.043,.349),(x,.112,.318),(x,.155,.246)],.011,plate)
  joint(1,(.105,0,.184));shell((.146,0,.174),(.119,.115,.072),plate)
  for j in range(5):shell((.245,-.069+j*.034,.186+(j%2)*.012),(.012,.011,.010),ember)
  for s in (-1,1):line([(.192,s*.053,.151),(.254,s*.078,.083),(.298,s*.096,.106)],.012,ochre)
  for k in range(8):
   s=1 if k<4 else -1;x=.143-(k%4)*.092;a=(x,s*.099,.179);b=(x*1.77,s*(.291+.024*(k%4)),.337-.019*(k%4));c=(x*2.3+.026,s*(.435-.019*(k%4)),.013)
   joint(2+k,a);bone(a,b,.025,.021,dull);oval(b,(.031,.031,.033),plate);bone(b,c,.019,.007,ink)
   if rank>=2:bone(b,(b[0]+.026,b[1]+s*.052,b[2]+.049),.020,.002,ochre)
  joint(0,(0,0,.193))
  for j in range(rank):
   cable((-.065+j*.046,.157,.28),1,.038+j*.016,.092+.022*j)
   if rank==3:line([(-.18+j*.11,-.13,.27),(-.2+j*.11,-.21,.30),(-.235+j*.11,-.254,.362)],.007,paper)
 elif idx==8:
  joint(0,(0,0,.113))
  for j in range(11):
   t=j/10;x=.15-.45*t;y=.044*sin(t*pi*1.4);z=.156-.070*t;w=.082-.042*t
   shell((x,y,z),(.035,w,w*.83),plate if j%3==0 else 0x4f6664)
   for s in (-1,1):
    # Pale parapodia are small bristles, never spider legs.
    joint(2+(j%4)+(0 if s>0 else 4),(x,y+s*w*.65,z))
    line([(x,y+s*w*.75,z),(x-.013,y+s*(w+.019+.003*rank),z-.017),(x-.024,y+s*(w+.011),z-.029)],.0055,dull)
    joint(0,(0,0,.113))
  joint(1,(.131,0,.135));shell((.185,0,.149),(.083,.085,.084),dark)
  ringx(.251,0,.151,.056,.056,.012,plate);shell((.247,0,.15),(.019,.047,.051),void)
  for j in range(8):
   a=2*pi*j/8
   bone((.262,.047*cos(a),.15+.047*sin(a)),(.265,.028*cos(a),.15+.028*sin(a)),.006,.001,paper,5)
  for s in (-1,1):line([(.197,.047*s,.21),(.184,.083*s,.265),(.152,.105*s,.282+.02*rank)],.006,cold)
  joint(0,(0,0,.113))
  for j in range(rank):
   x=.04-.087*j
   for s in (-1,1):line([(x,.044*s,.177),(x-.028,.092*s,.192),(x-.05,.128*s,.215+.02*j)],.007,ochre)
 else:
  joint(0,(0,0,.232))
  if rank<3:cube((0,0,.222),(.392,.429,.215),0x655f50)
  else:
   cube((-.066,0,.220),(.255,.421,.21),0x655f50)
   cube((.126,.059,.196),(.134,.288,.157),0x655f50)
   skin([(.057,-.155,.198),(.091,-.182,.216),(.129,-.184,.247),(.145,-.154,.271)],
        [.039,.055,.046,.028],[.030,.046,.040,.025],bruised,2)
  for j in range(5):cube((.201,0,.137+j*.038),(.013,.401,.009),dull)
  shell((.169,0,.372),(.038,.193,.100),void)
  for s in (-1,1):
   rod((.177,.175*s,.326),(.194,.171*s,.438),.014,dull)
  rod((.18,-.178,.461),(.18,.178,.461),.015,iron)
  for s in (-1,1):
   cube((0,s*.193,.191),(.415,.028,.206),iron)
   for x in [-.155,.154]:shell((x,s*.212,.21),(.017,.011,.017),ochre)
  joint(1,(-.174,0,.363))
  # Raised, slatted lid on the rear hinge, not another spider abdomen.
  for j in range(7):
   z=.364+.037*j;x=-.163+.026*j
   mat=plate if j in (0,6) else 0x776c56
   if rank<2: cube((x,0,z),(.056,.432,.048),mat)
   else:
    # Missing/deformed pieces reveal air through the actual hinged lid.
    scar=.030 if rank==2 else .067
    cube((x,(.218+scar)*.5,z),(.05,.218-scar,.045),mat)
    if rank==2 or j in (0,1,4,6):
     cube((x-.022*j/6,-(.215+scar+.026*(j%3))*.48,z+scar*.22*j/6),(.049,.215-scar-.012*(j%3),.043),mat)
    if j in (2,4,6):hook((x,.046,z),(x+.024,.013,z-.014),(x+.059,-.016,z-.042),.017,wax)
  for s in (-1,1):
   rod((-.163,.187*s,.359),(.012,.187*s,.618),.016,iron)
   shell((.038,.129*s,.577),(.014,.017,.013),ember)
  for j in range(10):
   y=-.155+.034*j
   bone((.172,y,.315),(.236,y,.372-.006*(j%3)),.009,.001,paper,6)
   bone((.168,y,.461),(.226,y,.408+.006*(j%3)),.009,.001,ochre,6)
  for k in range(8):
   s=1 if k<4 else -1;j=k%4;x=(-.118 if j>1 else .134)+.015*(j%2)
   a=(x,s*.146,.158);joint(2+k,a)
   b=(x+.022,s*(.197+(j%2)*.015),.097)
   line([a,b,(x+.052,s*(.228+.013*rank),.021)],.013 if j%2 else .009,iron)
  joint(0,(0,0,.232))
  for j in range(rank):
   for s in (-1,1):
    z=.17+j*.044
    line([(.105,.208*s,z),(.142,.25*s,z+.042),(.191,.258*s,z+.024)],.008,ochre)
   cable((-.10+j*.069,-.191,.304),-1,.043+.012*j,.097+.02*j)
 metamorph(idx)
 save(idx)
stages = root / 'ArtSource' / 'HorrorMetamorphosis.py'
exec(compile(stages.read_text(encoding='utf-8'), str(stages), 'exec'), globals())
for rank in range(4):
 for idx in range(7):human(idx)
 for idx in range(7,10):arthropod(idx)
