"""Authored stage II-IV sculpt and material breakup, in the classic pre-mirror bind pose.
+X forward, y across and z upwards. All geometry shares the existing joint IDs.
Age is conveyed by loss of intact surfaces as well as the distinct material left inside.
"""
from math import atan2
# outer skin/under-layer/pale flake/deep recess/transition; no universal red colour.
decay_colors=[
 (0xa3927f,0x584a51,0xd8c09b,0x24242a,0x917365),  # dry taut parchment
 (0xaa987e,0x6a6054,0xd5c798,0x292f30,0x876f60),  # waxy old bellows
 (0xa4aa94,0x67726a,0xd2cdb4,0x343c3e,0x998d7d), # bleached mineral cartilage
 (0x81a8ae,0x476571,0xc8d1bc,0x253137,0x978b7d), # etched lens, nicotine glaze
 (0x74877a,0x57645a,0xc0c3a2,0x2e4039,0x9a9070), # tarnished tin / lichen and silt
 (0x817f74,0x575856,0xc2bda3,0x292f37,0x998e77), # moth-eaten felt
 (0x7a9687,0x426d66,0xbdb58c,0x273c3c,0x9f8461), # oxide over brass
 (0x918f74,0x585d51,0xc2bd93,0x303b3a,0x9d8869), # discarded pale carapace
 (0x9d9b71,0x626c57,0xcac5a3,0x343d39,0x907958), # dried translucent layers
 (0xa38a62,0x705c48,0xc6af7d,0x352d2a,0x776d4f), # punky wood
]
def mixc(a,b,t):
 return sum(round(((a>>s)&255)*(1-t)+((b>>s)&255)*t)<<s for s in (16,8,0))
def surface(vs,col):
 cs=next(c for m,_,c in parts.values() if m is bm)
 if col not in cs:cs.append(col)
 f=bm.faces.new(tuple(vs));f.material_index=cs.index(col)
def nv(p):return bm.verts.new(V(p))
def stain_original(idx):
 pal=decay_colors[idx]
 # A contiguous erosion front, patterned per specimen. Tagged live eyes, lanterns,
 # tier marks and collector loot are NOT overpainted.
 for jointid,(m,p,cols) in parts.items():
  original=cols[:]
  for face in m.faces:
   c=original[face.material_index]
   if (c>>24)!=0 or c in (void,ink,hollow) or c==0x080f14:continue
   pt=face.calc_center_median();x,y,z=pt
   blot=sin(z*16.3+idx*.9+sin(y*10.1))*.35+sin(x*21.7-y*15.3+z*5.7)*.28+sin(29*y+13*z)*.21
   if blot<(.37,.07,-.20)[rank-1]:continue
   # Use a small set of stain values; never generate thousands of Blender materials.
   col=mixc(c,pal[1 if blot<.33 else (2 if blot>.59 else 4)],(.30,.43,.52)[rank-1]); col=(col&0xfefefe)
   if col not in cols:cols.append(col)
   face.material_index=cols.index(col)
def scallop(p,U,W,N,seed,pal,kind='socket',sectors=11):
 """Irregular recessed & layered material cross-section, not a red circle.
 Wide rift can open at one end or be sealed by a milked membrane."""
 p,U,W,N=map(V,(p,U,W,N))
 slopes={'socket':[(1.07,-.24),(.94,.40),(.72,.15),(.57,-.44),(.24,-.72)],
         'milky':[(1.07,-.12),(.97,.32),(.81,.05),(.62,.23),(.23,.59)],
         'slit':[(1.07,-.16),(.91,.29),(.76,.09),(.40,-.49),(.13,-.70)]}[kind]
 cols=([pal[0],pal[2],pal[1],pal[3]] if kind!='milky' else [pal[1],pal[2],pal[0],pal[2]])
 rr=[]
 for k,(r,h) in enumerate(slopes):
  row=[]
  for i in range(sectors):
   a=2*pi*i/sectors
   irregular=1+.14*sin(3*a+.7*seed)+.09*sin(5*a+seed)+.042*cos(2*a-seed*.7)
   shift=.07*sin(seed+2*a)*(1-r)
   depth=h+.10*sin(4*a+seed-k*.21)+.055*sin(7*a+seed*.73)
   row.append(nv(p+U*(r*irregular*cos(a)+shift)+W*(r*irregular*sin(a)-shift*.5)+N*depth))
  rr.append(row)
 for k,(lo,hi) in enumerate(zip(rr,rr[1:])):
  for i in range(sectors):
   j=(i+1)%sectors
   # A few dry scales catch light, but not a repeated manufactured bright ring.
   cc=cols[k];s=sin(i*2.5+seed+k*.7)
   if k in (0,1) and s>.48:cc=mixc(cc,pal[4],.55)
   if k==1 and s<-.48:cc=pal[1]
   surface((lo[i],lo[j],hi[j],hi[i]),cc)
 center=nv(p+N*(-.70 if kind!='milky' else .72)+U*.065)
 for i in range(sectors):surface((rr[-1][i],rr[-1][(i+1)%sectors],center),pal[3] if kind!='milky' else mixc(pal[0],pal[2],.72))
def frontwell(p,ry,rz,depth,seed,pal,kind='socket',tilt=0):
 scallop(p,(0,ry,tilt*ry),(.009,0,rz),(depth,0,0),seed,pal,kind)
def mottled(p,r,pal,seed,sc=9):
 """Soft, partly sunken growth, pinched on one side; no smooth marbles."""
 p=V(p);x,y,z=r;rows=[];lat=5
 for q in range(1,lat):
  a=-pi/2+q*pi/lat;ring=[]
  for i in range(sc):
   b=2*pi*i/sc;fold=1+.16*sin(b*3+seed+a*2)+.10*sin(2*b-2*a)
   ring.append(nv(p+V((x*cos(b)*cos(a)*fold,y*sin(b)*cos(a)*fold,z*(sin(a)+.06*sin(b*2+seed)*cos(a))))))
  rows.append(ring)
 low=nv(p+V((0,0,-z)));high=nv(p+V((0,0,z)))
 for i in range(sc):
  j=(i+1)%sc;surface((low,rows[0][j],rows[0][i]),pal[1]);surface((high,rows[-1][i],rows[-1][j]),pal[0])
 for k,(a,b) in enumerate(zip(rows,rows[1:])):
  for i in range(sc):
   j=(i+1)%sc;fc=(pal[1] if k==0 else pal[0]) if sin(i*1.1+k+seed)>.2 else pal[4]
   surface((a[i],a[j],b[j],b[i]),fc)
def shuck(rail,roots,seed,pal,holes=(),fray=.10,nz=5):
 """Double-sided, torn, thick-edged surface. Holes remove geometry, not alpha.
 Dark back, scattered exposed edges and a recessed fold all follow the same bone."""
 rail=list(map(V,rail));roots=list(map(V,roots));w=len(rail);nodes={}
 for i in range(w):
  for j in range(nz+1):
   v=j/nz;t=rail[i].lerp(roots[i],v)
   t.x+=.016*sin(i*1.9+seed)*sin(v*pi)+.009*sin(i*2.6+seed)*v
   t.y+=.010*cos(seed+i*2.1+v*2)*sin(v*pi)
   if j==nz:t.z+=fray*(.38+.59*sin(i*5.1+.37*seed))
   nodes[i,j,0]=nv(t);nodes[i,j,1]=nv(t-V((.007,0,0)))
 def cell(indices,col):surface([nodes[ix] for ix in indices],col)
 for i in range(w-1):
  for j in range(nz):
   if (i,j) in holes:continue
   a=(i,j);b=(i+1,j);c=(i+1,j+1);d=(i,j+1)
   fc=pal[0] if sin(i*1.7+seed*.8+j*.79)>.15 else pal[4]
   if sin(i*2.18+j*1.5+seed)<-.69:fc=pal[1]
   cell([(*a,0),(*b,0),(*c,0),(*d,0)],fc)
   cell([(*d,1),(*c,1),(*b,1),(*a,1)],pal[1])
   for neigh,a,b in [((i-1,j),d,a),((i+1,j),b,c),((i,j-1),a,b),((i,j+1),c,d)]:
    if neigh in holes or not(0<=neigh[0]<w-1 and 0<=neigh[1]<nz):
     cell([(*a,0),(*b,0),(*b,1),(*a,1)],pal[2] if (i+j)%3 else pal[4])
def cord(points,r,seed,pal):
 width=[r*(.86+.20*sin(i*1.4+seed)) for i in range(len(points))]
 skin(points,width,[x*.66 for x in width],pal[1],seed,6)
def ribs_under(p,w,h,pal,n=4):
 x,y,z=p
 for j in range(n):
  k=(j-(n-1)*.5)/max(1,n-1);q=z+h*k
  cord([(x,y-w*.91,q+.012),(x+.013,y-w*.33,q-.008),(x+.018,y+w*.41,q+.013),(x-.004,y+w*.89,q-.013)],w*.071,j,pal)
def ear_skin(P):
 bind(1)
 # The original stitched blind sockets stay in place. Hearing fabric desiccates
 # from temple, splits towards the cheek and finally opens into the shoulder.
 s=choose(.052,.077,.085);p=(.128,-.040,.977)
 frontwell(p,s,s*.97,.049,8,P,'slit',-.26)
 for j in range(choose(2,3,4)):
  t=j/max(1,rank);a=.47+t*1.1
  cord([(.126,-.05+s*cos(a),.975+s*sin(a)),(.116,-.08-.010*j,.93-.012*j),(.09,-.07-.013*j,.899-.016*j)],.0048,6+j,P)
 if rank>=2:
  bind(0)
  shuck([(.084,-.14,.752),(.130,-.112,.759),(.135,-.052,.759),(.13,-.004,.744),(.105,.023,.72)],
        [(.099,-.146,.543),(.149,-.098,.498),(.151,-.061,.523),(.126,-.009,.602),(.113,.014,.638)],2,P,[(1,3),(2,2)],.036)
  frontwell((.151,-.072,.658),.046,.078,.039,3,P,'slit')
 if rank==3:
  bind(8);shred((.065,-.239,.485),(.115,-.298,.291),.041,P[0],5)
  bind(1);shuck([(.075,-.022,1.019),(.100,-.055,1.005),(.101,-.085,.983)],[(.109,-.029,.899),(.147,-.079,.85),(.093,-.134,.836)],4,P,[(0,3)],.025)
def choir_rot(P):
 # The throat is a broken reed-bellows, not a second head: fenestrated cartilage
 # rising from a real dark opening, linked to a drying porous collar.
 bind(0)
 w=choose(.072,.124,.151)
 frontwell((.166,-.075,.548),w,w*.72,.065,3,P,'socket',.18)
 ribs_under((.159,-.079,.541),w*.65,w*.52,P,choose(3,4,3))
 for j in range(choose(2,4,5)):
  a=2.24+j*.55;rr=.055+.01*(j%2)
  p=(.124,-.078+w*.90*cos(a),.547+w*.79*sin(a))
  mottled(p,(.037,rr*.54,rr*.48),P,3+j)
 if rank>=2:
  bind(1);frontwell((.181,-.040,.698),.070,.044,.036,3,P,'slit')
 if rank==3:
  bind(0);shuck([(.099,.002,.607),(.149,.052,.594),(.157,.121,.577),(.081,.174,.557)],
                [(.137,.006,.458),(.16,.057,.417),(.15,.122,.411),(.091,.204,.467)],5,P,[(1,1),(1,3),(2,2)],.047)
def needle_rot(P):
 bind(1)
 # Sloughed calcified segments run along the neck. III/IV gaps expose the dark
 # gap between the true neck and its outer sheath.
 for j in range(choose(2,4,5)):
  z=.882+j*.067;side=-1 if j%3 else 1
  mottled((.030,side*.024,z),(.036,.038,.042),P,j+1)
  if j%2==0:frontwell((.061,side*.024,z),.019,.024,.021,2+j,P,'slit',.4*side)
 if rank>=2:
  shuck([(.020,-.046,1.14),(.041,-.020,1.166),(.056,.017,1.134),(.016,.042,1.143)],
        [(.058,-.080,.931),(.077,-.016,.879),(.062,.022,.923),(.029,.061,.992)],7,P,[(0,2),(1,3),(2,1)],.058)
 if rank==3:
  bind(0);frontwell((.129,.004,.744),.065,.082,.046,4,P,'slit',-.42)
  bind(1);shred((.017,-.045,1.149),(.068,-.100,.937),.032,P[2],2)
def lamp_rot(P):
 bind(1)
 # Alkaline blooms eat through the optical baffle; leave two glowing live eyes
 # and the action-state tint visible instead of painting every hole cyan.
 for j in range(choose(1,2,4)):
  y,z=[(-.073,1.079),(.064,1.032),(-.107,1.010),(.052,.976)][j]
  frontwell((.143,y,z),.033+(j%2)*.009,.040,.033,3+j,P,'milky')
 if rank>=2:
  shuck([(.073,-.091,1.09),(.081,-.040,1.121),(.075,.016,1.119),(.068,.057,1.092)],
        [(.091,-.121,.991),(.136,-.072,1.024),(.152,.007,1.048),(.113,.083,1.004)],5,P,[(1,2),(1,3),(2,2)],.014)
 if rank==3:
  bind(0);frontwell((.126,.066,.704),.075,.107,.051,1,P,'milky')
  for j in range(3):mottled((.131,.058+j*.026,.644+j*.025),(.024,.023,.021),P,j+4)
def collector_rot(P):
 bind(8)
 # The oblique salvaged dish fills with slate, lichen and delaminating tin.
 # Preserve its actual tagged contents; decay follows curved rim, never a backpack.
 for j in range(choose(3,5,7)):
  a=.6+j*.77;y=-.30+.123*cos(a);z=.67+.063*sin(a)
  mottled((.149+.025*sin(a),y,z),(.026,.026+.006*(j%2),.022),P,j)
 if rank>=2:
  frontwell((.169,-.307,.66),.093,.055,.043,5,P,'slit',.21)
  for j in range(3):cord([(.164,-.31,.65),(.175,-.36+.033*j,.63),(.151,-.38+.039*j,.595)],.007,j,P)
 if rank==3:
  bind(0)
  shuck([(.063,-.144,.722),(.112,-.102,.725),(.127,-.041,.72),(.108,.013,.71)],
        [(.104,-.162,.491),(.160,-.10,.467),(.172,-.05,.515),(.131,.013,.557)],9,P,[(0,2),(1,3),(2,1)],.026)
  bind(1);frontwell((.115,-.042,.884),.034,.045,.030,7,P,'milky')


def cloak_rot(P):
 bind(0)
 # A weathered field coat unweaves from top right to hem; cavities have depth
 # and reveal the empty space between robe and legs. Ragged seams are not spikes.
 y0=choose(-.06,-.093,-.12);top=choose(.706,.765,.80)
 pts=[(.086,y0-.032,top-.034),(.127,y0+.014,top),(.134,y0+.048,top-.014),(.13,y0+.091,top-.006),(.10,y0+.128,top-.035),(.082,y0+.162,top-.086)]
 bot=choose(.49,.29,.12)
 end=[(.102,y0-.083,bot+.084),(.17,y0-.014,bot+.028),(.142,y0+.048,bot-.014),(.154,y0+.121,bot+.10),(.105,y0+.164,bot+.023),(.069,y0+.188,bot+.128)]
 holes=[(1,2),(3,3)]+([(1,3),(2,1),(4,2),(2,4)] if rank>=2 else [])+([(2,2),(0,3),(4,4)] if rank==3 else [])
 shuck(pts,end,6,P,holes,.032,5)
 if rank>=2:
  bind(1)
  # Old slatted visor is still visible but the cover hangs like a partly empty hood.
  shuck([(.025,.068,1.076),(.067,.044,1.12),(.082,.008,1.137),(.075,-.041,1.119),(.016,-.069,1.082)],
        [(.099,.091,.945),(.128,.057,.971),(.143,.019,1.039),(.134,-.047,.952),(.085,-.106,.901)],4,P,[(2,2),(3,2)],.020)
 if rank==3:
  bind(0);frontwell((.147,-.032,.715),.050,.096,.057,3,P,'slit')
  for j in range(4):
   y=-.116+j*.049
   cord([(.116,y,.36),(.139,y-.01,.245),(.116,y+.009,.142)],.0048,j,P)
def warden_rot(P):
 bind(1)
 # A brass death mask delaminates. Finish is irregular carbonate bloom, the
 # lantern and central warning bars remain emissive. Avoid replacing it with a face.
 for j in range(choose(2,3,5)):
  y,z=[(-.046,1.067),(-.037,1.01),(.059,1.044),(.043,.995),(-.004,.953)][j]
  frontwell((.110,y,z),.024,.026,.023,j+2,P,'slit',.44)
 bind(0)
 shuck([(.069,-.154,.784),(.126,-.093,.788),(.15,-.019,.762),(.124,.058,.745)],
       [(.081,-.218,.639),(.154,-.126,choose(.64,.54,.43)),(.154,-.026,choose(.674,.572,.526)),(.132,.048,.641)],3,P,
       [(1,2)] if rank==1 else [(0,2),(1,1),(1,3),(2,3)],.014)
 if rank>=2:
  bind(9);cord([(.065,.313,.987),(.111,.30,.907),(.095,.319,.83),(.083,.342,.737)],.008,2,P)
 if rank==3:
  bind(1)
  shuck([(.085,-.077,1.096),(.108,-.045,1.097),(.094,-.012,1.075)],
        [(.159,-.105,.943),(.149,-.075,.903),(.144,-.016,.958)],8,P,[(1,2)],.021)
def loom_rot(P):
 bind(0)
 # Dry split chitin has a dusty backing, mould pockets and silk tacked across
 # the split. The intact red face row and both telegraph limbs are out of bounds.
 for j in range(choose(3,5,7)):
  x=-.185+(j%4)*.065;y=(-.085 if j<4 else .047)+.012*sin(j*2.4)
  z=.307+.025*sin(pi*(j%4)/3)
  p=(x,y,z)
  mottled(p,(.048,.042,.043+(j%2)*.016),P,1+j)
  scallop((x+.014,y,z+.022),(.033,0,.012),(0,.027,.008),(.016,0,.025),4+j,P,'socket',9)
 if rank>=2:
  bind(0)
  for j in range(choose(0,3,5)):
   x=-.172+j*.049
   cord([(x,-.145,.344),(x+.014,-.071,.323),(x+.031,.003,.298),(x+.024,.080,.300)],.0047,3+j,(P[0],P[2],P[2],P[3],P[4]))
 if rank==3:
  bind(1);frontwell((.244,-.075,.162),.027,.026,.021,4,P,'slit')
def parasite_rot(P):
 bind(0)
 # Old skin comes away from one side of consecutive segments, different in
 # thickness to its retained smaller bristles; no insect legs and no eye marks.
 n=choose(3,6,8)
 for j in range(n):
  x=.074-.044*j;y=.038*sin(j*.47);z=.16-.008*j
  scallop((x,y-.071,z+.013),(.026,0,.007),(.003,.007,.031),(.004,-.023,.015),j*.8,P,'slit',8)
 if rank>=2:
  shuck([(.109,-.036,.19),(.061,-.061,.195),(.012,-.064,.187),(-.047,-.050,.173)],
        [(.137,-.131,.118),(.056,-.15,.108),(.006,-.141,.13),(-.083,-.103,.134)],8,P,[(1,3),(2,2)],.014)
 if rank==3:
  bind(1)
  frontwell((.264,.043,.155),.041,.056,.033,17,P,'slit',.55)
  shred((.231,-.052,.211),(.249,-.135,.131),.043,P[2],7)
def latch_rot(P):
 bind(0)
 # The lower case is not biology. Grain separates into long slivers, the
 # damp knot is a literal void with chipped light edges. Inner mouth stays black.
 z=.225;w=choose(.052,.079,.109)
 frontwell((.210,-.074,z),w,choose(.025,.039,.055),.037,6,P,'slit',-.29)
 for j in range(choose(2,4,6)):
  y=.119-j*.048;zz=.212+.026*sin(j*3+3)
  shuck([(.214,y-.052,zz+.012),(.218,y+.006,zz+.022),(.205,y+.043,zz+.014)],
        [(.235,y-.069,zz-.009),(.236,y-.01,zz-.015),(.224,y+.034,zz-.006)],j*2,P,[],.006,3)
 if rank>=2:
  bind(1)
  shuck([(-.094,-.174,.492),(-.066,-.087,.527),(-.037,.001,.576),(-.018,.044,.586)],
        [(-.041,-.193,.405),(.009,-.112,.429),(.047,-.021,.475),(.057,.04,.487)],5,P,[(1,2),(1,3)],.031)
 if rank==3:
  bind(0)
  for j in range(3):mottled((.146,-.16-j*.016,.254+.032*j),(.039,.052-.007*j,.033),P,j+4)
def underside_cut(m,jointid,idx):
 """Remove specific pre-existing cover faces at higher stages, not eyes or
 support joints. These openings are backed by the original structure/liners."""
 if rank<2:return
 doomed=[];q=1 if rank==2 else 1.25
 for f in m.faces:
  if len(f.verts)<3:continue
  p=f.calc_center_median();x,y,z=p
  if idx==9 and jointid==0:
   # Front slats are long material boxes; fragmenting complete top edges
   # leaves see-through seams (the high tier IV body is already in pieces).
   if x>.190 and abs(z-.215)<.025*q and y<.092:doomed.append(f)
  if idx in (5,6) and jointid==0:
   # Cut strips out of the old pleated robe so the ragged outer cloth
   # does not sit on top of an invulnerable smooth metal cylinder.
   side=(-.02 if idx==5 else -.045)
   if x>.008 and y<side and .125<z<(.44 if rank==3 else .28) and sin(y*28+z*12)>.01:
    doomed.append(f)
 if doomed:bmesh.ops.delete(m,geom=doomed,context='FACES')
def husk(p,U,W,D,pal,seed=1,mode=0):
 """A broad peeling shell with a jagged *missing middle*. Open triangles leave a
 hole; pieces behind it follow the specimen's original spine, not a painted well."""
 p,U,W,D=map(V,(p,U,W,D)); n=14
 loops=[]
 for k,(s,h) in enumerate([(1.,-.25),(.9,.28),(.66,.06),(.48,-.39)]):
  ring=[]
  for i in range(n):
   a=2*pi*i/n;s1=1+.15*cos(3*a+seed)+.08*sin(5*a+.61*seed)
   ring.append(nv(p+U*(s*s1*cos(a))+W*(s*s1*sin(a))+D*(h+.14*sin(a*2+.71*seed))))
  loops.append(ring)
 for k,(lo,hi) in enumerate(zip(loops,loops[1:])):
  for i in range(n):
   # Missing wedges expose the actual chest. More edge disappears in IV.
   if k==2 and (i+seed)%6==0:continue
   if rank==3 and k>0 and (i+seed)%9==0:continue
   if mode==1 and i in (4,5) and k>0:continue
   j=(i+1)%n;cc=pal[[1,0,4][k]]
   if (i+2*seed+k)%5==0:cc=pal[2]
   surface((lo[i],lo[j],hi[j],hi[i]),cc)
def tube_cast(a,b,pal,s,wide,deep):
 # Empty sleeve, sockets below stay dark. Slice around circumference to expose
 # original internal bone. The curl changes with the progression stage.
 a,b=V(a),V(b);t=(b-a).normalized();u=t.cross(V((1,0,0))).normalized();v=u.cross(t).normalized()
 n=9;rows=[];rings=5
 for j in range(rings):
  z=j/(rings-1);ring=[]
  for i in range(n):
   ang=(i+.15*sin(s+z))*(2*pi/n)
   r=(.72+.45*sin(pi*z)+.19*sin(ang*3+s+z))
   fray=.12*(sin(i*4+s)+.4*cos(3*i)) if j==rings-1 else 0
   ring.append(nv(a.lerp(b,z+fray)+u*(wide*r*cos(ang))+v*(deep*r*sin(ang))))
  rows.append(ring)
 for j,(lo,hi) in enumerate(zip(rows,rows[1:])):
  for i in range(n):
   if (i+s)%n in (0,1) and j>=1:continue
   if rank==3 and j>=2 and (i+s)%n in (2,7):continue
   h=(i+1)%n;cc=pal[0 if sin(s+i*4+j*1.5)>.2 else 4]; surface((lo[i],lo[h],hi[h],hi[i]),cc)
   if j==rings-2 and (i+s)%3==1:
    inn=[nv(q.co+(a.lerp(b,.87)-q.co)*.12) for q in (hi[i],hi[h])]
    surface((hi[i],hi[h],inn[1],inn[0]),pal[2])
def failed_supports(idx,P):
 # For I there is no path here. For II, expose only one diseased region. For
 # late humanoids, old smooth limb armour becomes empty casts, broken sleeves
 # and dry dark backing, but remaining structure is still visibly their own.
 if idx>=7:return
 sh=[.78,.555,.812,.778,.713,.824,.776][idx]
 hip=[.435,.287,.49,.432,.398,.466,.458][idx]
 w=[.145,.23,.087,.126,.157,.108,.205][idx]
 if rank>=2:
  for ji in (6,7,8,9):
   if idx in (4,6) and ji in ((6,8) if idx==4 else (7,9)):continue
   if ji not in (6,8):continue
   s=-1 if ji%2==0 else 1
   bind(ji);p=parts[ji][1]
   if ji<=7:end=parts[ji+2][1]
   else:end=p+V((.044,.027*s,-(.17 if idx in (1,6) else .215)))
   tube_cast(p.lerp(end,.05),p.lerp(end,.92),P,idx+ji,.035 if ji>=8 else .049,.031 if ji>=8 else .038)
  bind(0)
 # Distinct primary mechanisms. Do not repeat an identical cavity for every class.
 if idx==0:
  bind(0);x=.142;y=-.055;z=sh-.091
  husk((x,y,z),(0,.094,-.017),(.026,.018,choose(.075,.117,.15)),(.050,0,0),P,5)
  if rank>=2:
   for j in range(3):shred((.112,-.12+j*.045,z-.014),(.129,-.133+j*.031,hip+(.002 if rank==2 else -.055)-.014*j),.025,P[4],j)
 elif idx==1:
  bind(1)
  # Matte, partly open speaking valve, markedly larger than the stitched eyes.
  husk((.179,-.009,.700),(0,choose(.055,.093,.105),-.010),(.02,.012,choose(.042,.058,.068)),(.058,0,0),P,8)
  bind(0)
  for j in range(choose(2,3,4)):
   y=-.129+j*.076;z=sh-.066+.013*sin(j)
   frontwell((.183,y,z),.028+.005*(j%2),.04-.004*(j%3),.056,j+10,P,'socket',.24)
 elif idx==2:
  bind(0)
  shuck([(.076,-.082,sh),(.119,-.037,sh-.009),(.12,-.003,sh-.021),(.094,.048,sh-.027)],
        [(.109,-.123,hip+.032),(.144,-.060,hip-.035),(.128,-.029,hip+.052),(.076,.035,hip+.12)],1,P,[(0,2),(2,2),(1,3)],.044)
  if rank==3:
   bind(1);husk((.112,-.017,1.185),(0,.051,.012),(.017,-.012,.072),(.043,0,0),P,2)
 elif idx==3:
  bind(0)
  # A pearlescent granular film runs from the optics to the failing power cell.
  mottled((.093,.057,sh-.089),(.080,.083,.102),P,13)
  frontwell((.157,.047,sh-.065),.066,.075,.052,4,P,'milky')
  for j in range(choose(2,3,5)):
   y=-.035+j*.028;z=sh-.158-.014*(j%2)
   frontwell((.140,y,z),.021,.027,.027,j+1,P,'slit')
 elif idx==4:
  bind(0)
  # Mould bridging dish forearm and torso, like corroded overlapping oyster lips.
  for j in range(choose(2,3,4)):
   y=-.131+j*.028;zz=sh-.055-j*.043
   shuck([(.078,y-.048,zz),(.133,y-.014,zz+.012),(.14,y+.044,zz-.012),(.096,y+.075,zz-.018)],
         [(.156,y-.061,zz-.045),(.169,y-.020,zz-.070),(.155,y+.031,zz-.082),(.118,y+.053,zz-.044)],5+j,P,[(1,2)] if j%2==0 else [],.010,3)
 elif idx==5:
  bind(1)
  # The rear of an apparently inhabited hood is now quite visibly empty. The
  # original bars are the only light across this shadow; no new eyes are added.
  P2=(P[0],P[1],P[2],0x101924,P[4])
  husk((.106,-.004,1.036),(0,choose(.058,.085,.104),.018),(.026,-.014,choose(.065,.111,.132)),(.045,0,0),P2,7)
 elif idx==6:
  bind(0)
  # Clerical vestment decays *beneath* the body of the iron armour, leaving its
  # buckles and crown, instead of another mouth on the breastplate.
  y=[-.167,-.102,-.039,.027,.099,.151]
  shuck([(.073+.069*sin(pi*j/5),v,sh-.051-.022*cos(j)) for j,v in enumerate(y)],
        [(.096+.062*sin(pi*j/5),v*1.12,hip+choose(.068,-.006,-.095)+.069*cos(j*2.72)) for j,v in enumerate(y)],
        12,P,[(1,2),(2,3),(3,2)]+([(1,3),(4,3),(2,4)] if rank==3 else []),.027)
def advanced_primitives(idx):
 # Severely affected humanoids no longer have identical undamaged metal
 # vambraces/tibiae peeking through their empty cracked sleeves. Remove only
 # the original forward-facing plate shell in chosen joints, leaving the pins,
 # struts, hands, feet, props, and the original leg contacts, untouched.
 if rank<2 or idx>=7:return
 for ji in (6,7,8,9):
  if idx in (4,6) and ji in ((6,8) if idx==4 else (7,9)):continue
  if ji not in (6,8):continue
  m,p,cols=parts[ji]
  d=[]
  for f in m.faces:
   if cols[f.material_index] not in (plate,iron):continue
   z=f.calc_center_median().z
   if p.z-.205<z<p.z-.055:d.append(f)
  if d:bmesh.ops.delete(m,geom=d,context='FACES')


def decay_specimen(idx):
 if rank==0:return
 advanced_primitives(idx)
 for j,(m,_,cols) in parts.items():underside_cut(m,j,idx)
 stain_original(idx)
 (ear_skin,choir_rot,needle_rot,lamp_rot,collector_rot,cloak_rot,warden_rot,loom_rot,parasite_rot,latch_rot)[idx](decay_colors[idx])

 failed_supports(idx,decay_colors[idx])

def focal_repair(idx):
 # A near-light read at the edge of one wound/lens/split, never a new
 # emissive gameplay signal. The opposite shoulder/side remains quiet.
 P=decay_colors[idx]
 # Each open groove has a recessed cast shadow and a single well-lit lip,
 # rather than bright noisy spots distributed over the entire body.
 # Point sequence follows a specific part in its original local space.
 sculpt=(
 (1,[(.120,.030,.999),(.124,.035,.980),(.125,.043,.967),(.116,.049,.953)]),
 (0,[(.149,-.086,.547),(.160,-.067,.530),(.161,-.041,.517),(.153,-.038,.498)]),
 (1,[(.042,-.023,1.135),(.044,-.015,1.109),(.042,-.028,1.081),(.040,-.018,1.048)]),
 (1,[(.123,-.056,1.066),(.133,-.048,1.054),(.129,-.049,1.035),(.137,-.038,1.025)]),
 (8,[(.164,-.301,.707),(.178,-.278,.696),(.179,-.267,.688),(.166,-.248,.673)]),
 (1,[(.108,-.031,1.100),(.125,-.019,1.070),(.119,-.027,1.044),(.110,-.044,1.017)]),
 (0,[(.101,.096,.726),(.116,.075,.707),(.114,.067,.676),(.122,.049,.659)]),
 (0,[(-.168,-.060,.274),(-.127,-.063,.287),(-.098,-.058,.279),(-.069,-.046,.273)]),
 (1,[(.251,.057,.174),(.253,.060,.159),(.257,.056,.148),(.251,.049,.131)]),
 (1,[(-.020,.104,.588),(-.033,.091,.574),(-.036,.068,.564),(-.059,.054,.543)]))
 ji,pts=sculpt[idx];bind(ji)
 run=list(map(V,pts[:rank+1]))
 w=(.0045,.006,.0075)[rank-1]*(.65 if idx in (2,8) else 1.)
 skin(run,[w*.45]+[w]*(len(run)-2)+[w*.32],[w*.47]*len(run),P[3],2,5)
 offset=V((.002,w*.8,.001)) if idx!=7 else V((0,w*.7,.002))
 skin([point+offset for point in run],[w*.24]+[w*.45]*(len(run)-2)+[w*.12],
      [w*.27]*len(run),mixc(P[2],P[0],.50),1,5)
