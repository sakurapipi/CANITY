"""CANITY 2.53. Blender 4.5. Build articulated models and export the native mesh library.
+X faces forward, +Z up. Origins are rotation pivots. The editor offsets collections
for inspection only. Color high byte tags emission, evolution markings and bags.
"""
import bpy,bmesh,math,random,struct
from mathutils import Vector as V,Matrix
from pathlib import Path
from math import sin,cos,pi
root=Path(__file__).resolve().parents[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(253)
out=bytearray(b'C3V1')
def pack(f,*a):out.extend(struct.pack('<'+f,*a))
def start(name):
 global coll,parts
 coll=bpy.data.collections.new(f'T{rank+1}_{name}')
 bpy.context.scene.collection.children.link(coll)
 parts={}
def joint(i,origin):
 global bm
 if i not in parts:parts[i]=(bmesh.new(),V(origin),[])
 bm=parts[i][0]
def shape(op,color,pos,scale,rot=None,**args):
 bm.verts.index_update()
 before=len(bm.faces)
 points=op(bm,**args)['verts']
 for v in points:
  p=V([v.co[k]*scale[k] for k in range(3)])
  v.co=(rot@p if rot else p)+V(pos)
 colors=next(ns for b,p,ns in parts.values() if b==bm)
 if color not in colors:colors.append(color)
 bm.faces.ensure_lookup_table()
 for f in list(bm.faces)[before:]:f.material_index=colors.index(color)
def oval(p,r,c,sub=1):
 shape(bmesh.ops.create_icosphere,c,p,r,subdivisions=sub,radius=1)
def cube(p,r,c):shape(bmesh.ops.create_cube,c,p,r,size=1)
def bone(a,b,r,t,c,n=7):
 a,b=V(a),V(b)
 shape(bmesh.ops.create_cone,c,(a+b)/2,(1,1,1),(b-a).to_track_quat('Z','Y').to_matrix(),
       cap_ends=True,cap_tris=False,segments=n,radius1=r,radius2=t,depth=(b-a).length)
materials={}
variants=root/'ArtSource'/'Variants'
variants.mkdir(exist_ok=True)
def archetype(idx):
 # Vary silhouettes at every stage, including when viewed in silhouette.
 if idx==1:
  joint(1,(0,0,0))
  for s in (-1,1):
   p=(.061,.144*s,.926+.045*s)
   oval(p,(.098,.083,.128),0x89665d,2)
   oval((.136,p[1],p[2]),(.048,.059,.093),void,2)
   for j in (-1,1):
    oval((.173,p[1]+j*.026,p[2]+.036),(.012,.014,.008),eye)
   for j in range(5):
    bone((.169,p[1]+(j-2)*.019,p[2]-.019),(.186,p[1]+(j-2)*.017,p[2]-.071),.008,0,ash,5)
 elif idx==2:
  joint(1,(0,0,0))
  bone((.19,0,.94),(.433,0,.795),.085,.002,0xc3b297,9)
  for s in (-1,1):
   for j in range(6):
    a=(.079,s*.079,1.006)
    b=(-.046,s*(.135+j*.037),1.245-j*.044)
    bone(a,b,.019,.001,ash,5)
  joint(0,(0,0,0))
  bone((.084,0,.785),(.152,0,.415),.047,.004,ivory)
 elif idx==3:
  joint(1,(0,0,0))
  for i in range(14):
   a=i*2*pi/14
   p=(.138,.092*sin(a),.968+.095*cos(a))
   q=(.106,.196*sin(a),.968+.192*cos(a))
   bone(p,q,.029,.009,0x396471,6)
   oval(q,(.013,.012,.012),0x173e4ff)
 elif idx==4:
  joint(1,(0,0,0))
  oval((.015,0,.975),(.163,.152,.173),0x46372f,2)
  for j in range(5):
   y=(j-2)*.035
   bone((.219,y,.963),(.193,y,.819),.023,.011,0x513f2c,5)
   oval((.222,y,.919),(.009,.016,.017),0xce9e54)
  joint(0,(0,0,0))
  for s in (-1,1):
   bone((-.222,s*.16,.83),(.109,s*.109,.756),.039,.024,0x755335)
   bone((.109,s*.109,.756),(.111,-s*.087,.512),.024,.023,0x775734)
   for k in range(6):
    oval((.139,s*(.163-.016*k),.673-.038*k),(.009,.021,.022),0x3b6854b)
   oval((-.121,s*.222,.441),(.14,.102,.163),0x3655148,2)
 elif idx==5:
  joint(1,(0,0,0))
  oval((.222,0,.899),(.124,.111,.067),0x615744,2)
  oval((.331,0,.906),(.031,.08,.035),0x251a1b)
  for s in (-1,1):
   bone((.24,.084*s,.892),(.338,.123*s,.997),.031,.001,ivory)
   bone((-.042,.079*s,1.023),(-.164,.18*s,1.209),.081,.001,0x6d7153)
   for k in range(7):
    bone((-.076,.081*s,.822-k*.043),(-.216,s*(.24-.016*k),.96-k*.039),.029,.004,0x353c2c)
 elif idx==8:
  joint(0,(0,0,0))
  oval((-.12,0,.334),(.194,.166,.181),0x993134,2)
  for j in range(4):
   oval((-.201+.056*j,0,.33),(.014,.167,.186),0x51242a)
  for s in (-1,1):
   bone((.131,s*.05,.214),(.379,s*.065,.052),.029,.008,0x624141)
   oval((-.098,s*.163,.356),(.045,.019,.046),0x1b97e3d)
def evolve(idx):
 archetype(idx)
 if not rank:return
 for s in [-1,1]:
  if idx<7:
   w=[.16,.21,.122,.155,.18,.135,.232][idx]
   joint(1,(0,0,0))
   a=(.066,s*.066,1.012)
   b=(-.029,s*(.113+.028*rank),1.11+.014*(idx%3))
   bone(a,b,.044,.021,ash)
   bone(b,(-.12,s*(.167+.037*rank),1.12+.05*rank),.024,0,tier)
   if rank>=2:
    joint(6+(s==1),(0,0,0))
    oval((-.012,s*(w+.048),.796),(.119,.106,.114),iron,2)
    for k in range(3+idx%3):
     a=(-.05+.032*k,s*(w+.077),.85)
     b=(a[0]-.063,s*(w+.21),.923+.064*cos(k))
     bone(a,b,.031,.003,ivory if k else tier)
   if rank==3:
    joint(0,(0,0,0))
    for k in range(6):
     a=(-.08,s*.079,.60+k*.041)
     b=(-.238,s*(w+.16+.115*cos(k*.65+idx)),.55+.122*k)
     bone(a,b,.043,.018,blood)
     bone(b,(b[0]+.164,b[1]*1.21,b[2]+.073),.019,0,ash)
     oval(b,(.021,.025,.024),tier)
    joint(1,(0,0,0))
    for k in range(3):
     oval((.184-.028*k,.083*s,1.03+.017*k),(.027,.026,.03),void)
     oval((.203-.028*k,.095*s,1.038+.017*k),(.012,.014,.013),eye)
  else:
   joint(1 if idx==9 else 0,(0,0,0))
   z=.57 if idx==9 else .305
   for k in range(2*rank):
    a=(-.159+k*.051,s*.098,z)
    b=(a[0]-.068,s*(.17+.035*rank),z+.047*rank+.038*cos(k))
    bone(a,b,.03,.003,tier if k%2 else ivory)
   if rank>=2:
    for k in range(4):
     joint(2+k+(4 if s==-1 else 0),(0,0,0))
     b=((.125-k*.092)*1.9,.296*s,.335-.013*(k%2))
     bone(b,(b[0],b[1]*1.32,b[2]+.04*rank),.035,0,ash)
   if rank==3:
    joint(0,(0,0,0))
    bone((.191,.082*s,.174),(.289,.178*s,.104),.045,.023,blood)
    bone((.289,.178*s,.104),(.394,.066*s,.168),.025,0,ivory)
def save(index):
 evolve(index)
 index+=10*rank
 pack('II',index,len(parts))
 count=0
 for i,(mesh,pivot,colors) in parts.items():
  bmesh.ops.triangulate(mesh,faces=list(mesh.faces))
  mesh.normal_update()
  mesh.verts.index_update()
  pack('IIIIfff',i,len(mesh.verts),len(mesh.faces),0,*pivot)
  for v in mesh.verts:
   v.co-=pivot
   pack('fff',*v.co)
  for f in mesh.faces:
   pack('HHHHI',*[v.index for v in f.verts],0,colors[f.material_index])
  data=bpy.data.meshes.new(coll.name+'_'+str(i))
  mesh.to_mesh(data);mesh.free()
  for c in colors:
   if c not in materials:
    m=materials[c]=bpy.data.materials.new('%08X'%c)
    m.diffuse_color=tuple(((c>>s&255)/255)**2.2 for s in (16,8,0))+(1,)
   data.materials.append(materials[c])
  ob=bpy.data.objects.new(data.name,data)
  coll.objects.link(ob)
  ob.location=pivot
  count+=len(data.polygons)
 scene=bpy.data.scenes.new(coll.name)
 scene.collection.children.link(coll)
 bpy.data.libraries.write(str(variants/(coll.name+'.blend')),{scene},fake_user=True,compress=True)
 bpy.data.scenes.remove(scene)
 for ob in coll.objects:ob.location+=V((index%10*1.55,rank*1.6,0))
 print(coll.name,count,'triangles')
ash=0x9f9784
ivory=0xd3c9a7
void=0x140f16
blood=0x661c22
steel=0x545359
iron=0x252932
rust=0x834735
eye=0x1fa3e16
tier=0x27bb7f3
def walker(idx):
 start(['Listener','Choir','Needle','Photophage','Gleaner','Rummager','Gatekeeper'][idx])
 skin=[0x877361,0x97747a,0x777680,0x70989e,0x876950,0x7a8967,0x69696b][idx]
 light=[eye,eye,eye,0x17ae5ff,0x1f5bb68,0x1b6ea5a,0x18edfff][idx]
 w=[.16,.21,.122,.155,.18,.135,.232][idx]
 joint(0,(0,0,.52))
 oval((0,0,.47),(.111,w*.78,.136),iron,2)
 bone((.005,0,.48),(-.03,0,.78),.081,w,skin,10)
 oval((-.02,0,.736),(.122,w,.142),skin,2)
 oval((.066,0,.67),(.056,w*.69,.137),0x3b1617,2)
 for i in range(5):
  bone((.097,.033,.777),(.101,-.047,.644-i*.018),.006,.009,0x62272b)
 for k in range(7):
  z=.51+k*.056
  oval((-.114,0,z),(.045,.032,.033),ash)
  if k>2:bone((-.11,0,z),(-.19-.014*k,0,z+.07),.029,0,ivory)
 for s in (-1,1):
  for j in range(6):
   z=.57+j*.042
   a=(-.06,s*w*.71,z+.02);b=(.044,s*w*(.81+.03*j),z);c=(.139,s*.021,z-.024)
   bone(a,b,.014,.019,ash);bone(b,c,.019,.005,ivory)
  bone((0,s*w,.75),(.01,s*(w+.075),.81),.075,.056,skin)
  bone((-.07,s*.071,.81),(.1,s*.041,.941),.049,.024,skin)
  for j in range(4):oval((-.07,s*w*.86,.77-j*.044),(.022,.019,.012),tier)
 # Torn shoulder mantle and asymmetrical strips hanging below the pelvis.
 cloth=[0x332b27,0x4a2025,0x292835,0x253346,0x4d3c30,0x394333,0x22252e][idx]
 for k in range(17):
  a=2*pi*k/17
  u,v=cos(a),sin(a)
  hem=.45-random.uniform(.07,.31)
  startp=(.101*u,w*.73*v,.551)
  q=(.149*u,w*.94*v,hem)
  bone(startp,q,.036,.017,cloth if k%3 else 0x382e2a,5)
  if k%2==0:bone(q,(q[0]+.024*u,q[1]+.035*v,hem-.084),.016,0,cloth,5)
 for s in [-1,1]:
  for i in range(7):
   y=s*(w*.61+i*.017)
   a=(-.081,y,.828-i*.009)
   bone(a,(-.15-.02*i,y+s*.043,.52+.13*sin(i*2)),.037,.005,cloth,5)
  for k in range(8):
   a=(.125,s*(.046+.007*k),.616+k*.025)
   b=(.013,s*(w+.017),.616+k*.025)
   bone(a,b,.008,.015,0x45211b if k%2 else 0x624735,6)
 if idx==1:
  for i in range(5):
   oval((.012,-.212,.86-.045*i),(.11,.09,.104),0x522932,2)
   oval((.109,-.238,.86-.045*i),(.017,.034,.018),eye)
 if idx==2:
  for i in range(10):
   a=2*pi*i/10
   bone((-.09,.10*sin(a),.8),(-.25,.39*sin(a),.727+.47*cos(a)),.022,0,0xa59379)
 if idx==4:
  oval((-.207,0,.62),(.18,.221,.287),0x3a48062,2)
  for k in range(4):oval((-.207,0,.46+k*.094),(.185,.224,.022),0x463c37)
 if idx==6:
  for s in (-1,1):
   cube((.096,s*.094,.72),(.092,.161,.25),steel)
   for j in range(4):cube((.148,s*.094,.64+j*.045),(.015,.127,.018),iron)
 joint(1,(.04,0,.852))
 oval((.089,0,.953),(.115,.105,.145),skin,2)
 oval((.174,0,.961),(.058,.11,.103),void,2)
 oval((.166,0,.862),(.069,.079,.054),blood)
 for s in (-1,1):
  oval((.196,.057*s,.991),(.032,.051,.053),void)
  oval((.224,.057*s,.992),(.014,.018,.009),light,2)
  bone((.129,.108*s,1.046),(.225,.035*s,1.008),.026,.012,ash)
  for j in range(4):
   y=s*(.008+j*.016)
   bone((.219-j*.004,y,.94),(.222-j*.004,y,.89+.005*(j%2)),.009,0,ivory,5)
   bone((.215-j*.004,y,.858),(.219-j*.004,y,.885+.005*(j%2)),.008,0,ivory,5)
  if idx in (0,1,2):
   for j in range(3+idx):
    bone((.07,s*.087,1+j*.009),(-.015-j*.027,s*(.215+j*.017),1.055+j*.036),.027,.005,skin)
   oval((.105,s*.116,.969),(.064,.031,.091),blood,2)
  if idx==3:
   for j in range(5):
    bone((.067,s*.082,.905+j*.031),(-.151,s*.161,.872+j*.056),.019,.003,light if j==2 else ash)
  if idx==5:
   bone((.154,s*.073,.943),(.285,s*.033,.817),.037,.007,ivory)
 for j in range(21):
  t=2*pi*j/21
  p=(.064+.122*cos(t),.101*sin(t),1.035)
  if cos(t)>.62:continue
  q=(p[0]-.041,p[1]*1.09,.894-random.random()*.135)
  bone(p,q,.016,.004,cloth,5)
  bone(q,(q[0]-.041,q[1]*1.2,q[2]-.14*random.random()),.005,.0005,cloth,4)
 for s in (-1,1):
  for k in range(5):
   bone((.094,.061*s,1.052),(.184,.092*s,.984+k*.012),.013,.006,skin,5)
  for k in range(3):
   bone((.203,.035*s,.87),(.2-k*.021,.051*s,.799-k*.027),.007,.001,0x491817,5)
 if idx==6:
  cube((.184,0,.974),(.102,.249,.185),iron)
  for k in range(6):cube((.239,-.086+k*.034,.97),(.014,.012,.125),steel)
  cube((.249,0,.998),(.013,.174,.014),light)
 if idx==3:
  oval((.221,0,.966),(.029,.054,.054),light,2)
  oval((.248,0,.966),(.009,.014,.044),void)
 for k,s in enumerate((-1,1)):
  hip=(0,s*.077,.475);knee=(.068,s*.111,.276);ankle=(-.032,s*.118,.067)
  joint(2+k,hip);bone(hip,knee,.077,.04,skin);oval(knee,(.049,.048,.05),ash)
  joint(4+k,knee);bone(knee,ankle,.047,.026,skin)
  oval((.022,s*.118,.039),(.094,.043,.038),iron)
  for j in range(3):bone((.071,s*(.097+j*.021),.038),(.157-j*.012,s*(.097+j*.021),.012),.014,.003,ivory)
  shoulder=(0,s*(w+.019),.773);elbow=(-.064,s*(w+.094),.51);hand=(.074,s*(w+.113),.269)
  joint(6+k,shoulder)
  oval(shoulder,(.083,.082,.088),steel if idx==6 else skin,2)
  bone(shoulder,elbow,.054,.033,skin);oval(elbow,(.038,.04,.044),blood)
  joint(8+k,elbow)
  bone(elbow,hand,.044,.025,skin)
  bone(V(elbow)+V((.034,0,0)),hand,.018,.011,ivory)
  for j in range(4):
   p=V(hand).lerp(V(elbow),.27+j*.079)
   bone(p,p+V((-.04,s*.052,.055)),.016,.001,0x776d59)
  oval(hand,(.039,.046,.059),skin)
  for j in range(4):
   p=(.09+j*.012,s*(w+.08+j*.022),.254)
   q=(.12+j*.009,s*(w+.1+j*.024),.122+j*.012)
   bone(p,q,.013,.007,ash,5);bone(q,(.19,q[1],q[2]-.025),.009,0,void,5)
 save(idx)
for rank in range(4):
 tier=0x2000000 | [0x79cdf2,0xa99aff,0xf0c45a,0xf12b1c][rank]
 for i in range(7):walker(i)
 for idx,name in [(7,'Loom'),(8,'Siphon'),(9,'Latch')]:
  start(name)
  joint(0,(0,0,.21))
  oval((-.09,0,.225),(.171,.156,.154),iron if idx==7 else blood,2)
  oval((.104,0,.204),(.147,.128,.122),0x584846,2)
  for j in range(5):oval((-.205+j*.057,0,.255),(.019,.144,.139),ash if j%2 else iron)
  for s in (-1,1):
   for k in range(4):
    oval((.23-.017*k,s*(.022+k*.024),.232+.016*(k%2)),(.019,.016,.016),eye)
   bone((.189,.071*s,.17),(.295,.063*s,.113),.03,.003,ivory)
  for k in range(8):
   s=1 if k<4 else -1
   x=.125-(k%4)*.092
   joint(2+k,(x,.081*s,.212))
   a=(x,.081*s,.212);b=(x*1.9,.296*s,.335-.013*(k%2));c=(x*2.04,.401*s,.016)
   bone(a,b,.033,.02,ash)
   oval(b,(.026,.029,.024),tier)
   bone(b,c,.022,.004,iron)
  if idx==8:
   joint(0,(0,0,0));bone((.185,0,.131),(.385,0,.022),.043,.014,tier)
  if idx==9:
   joint(0,(0,0,0));cube((0,0,.307),(.42,.481,.191),rust)
   cube((0,0,.439),(.416,.472,.115),void)
   joint(1,(-.19,0,.47));cube((0,0,.535),(.46,.488,.111),0x966835)
   for s in [-1,1]:
    cube((0,s*.161,.582),(.469,.034,.041),ivory)
    for j in range(5):bone((.213,s*(.019+.039*j),.492),(.231,s*(.019+.039*j),.387),.019,0,ivory)
  save(idx)
bpy.context.preferences.filepaths.save_version=0
(root/'res'/'depth.c3v').write_bytes(out)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ArtSource'/'Depth.blend'),compress=True)


# Normalize each library to a full, independently openable editor file.
for path in sorted(variants.glob("T[1-4]_*.blend")):
 bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
 assert bpy.context.scene.name==path.stem and len(bpy.context.scene.objects)>=9
 for screen in bpy.data.screens:
  for area in screen.areas:
   if area.type=='VIEW_3D':
    area.spaces.active.region_3d.view_distance=2.6
    area.spaces.active.region_3d.view_location=(0,0,.55)
    area.spaces.active.shading.color_type='MATERIAL'
 bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
