import sys
lod="--lod" in sys.argv
role=int(sys.argv[-1])
hero=['Survivor','Mason','Lumen','Ward'][role]

import bpy as b, math as m, struct, os
from mathutils import Vector
from pathlib import Path
root=Path(__file__).resolve().parent
b.ops.wm.read_factory_settings(use_empty=True)
scene=b.context.scene
palette={'canvas':'303c40','storm':'45565b','panel':'212d32','rubber':'141a1d','brass':'c08543','metal':'829091','tape':'e3c287','amber':'f09734','glass':'15454b','lamp':'89dccd','scar':'963f28'}
if role==0:palette.update(storm='827e6a',canvas='595851',panel='4a443b')
if role==2:palette.update(storm='493d53',canvas='313442',brass='a77b54')
if role==3:palette.update(storm='475453',canvas='3b4146',panel='283437',metal='596567')
mats={}
for k,v in palette.items():
 a=b.data.materials.new(k);a.diffuse_color=tuple((int(v[i:i+2],16)/255)**2.2 for i in (0,2,4))+(1,)
 a.metallic=.55 if k in ['metal','brass'] else .06
 a.roughness=.24 if k=='glass' else .71
 mats[k]=a
bones={'hips':((0,0,.85),(0,0,1.04),None),'spine':((0,0,1.04),(0,0,1.44),'hips'),'head':((0,0,1.44),(0,0,1.79),'spine')}
meshes=[]
def bind(o,k,name):
 o.data.materials.append(mats[k]);o.name=name+'_'+k
 meshes.append((o,name))
def ring(name,k,rows,n=12):
 if lod:
  n=min(6,n)
  if len(rows)>4:rows=[rows[0],rows[len(rows)//2],rows[-1]]
 verts=[];faces=[]
 for z,x,y,w,d in rows:
  for j in range(n):
   a=m.tau*(j+.5)/n
   verts.append((x+w*m.cos(a),y+d*m.sin(a),z))
  if len(verts)>n:
   for j in range(n):
    u=len(verts)-2*n+j;v=len(verts)-2*n+(j+1)%n
    faces.append((u,v,v+n,u+n))
 faces.extend([tuple(reversed(range(n))),tuple(range(len(verts)-n,len(verts)))])
 me=b.data.meshes.new(name);me.from_pydata(verts,[],faces);me.update()
 o=b.data.objects.new(name,me);scene.collection.objects.link(o);bind(o,k,name)
def pad(name,k,pos,size,bevel=.009,angle=0):
 if lod and sorted(size)[1]<.048:return
 b.ops.mesh.primitive_cube_add(size=1,location=pos)
 o=b.context.object;o.dimensions=size
 b.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.rotation_euler.y=angle
 if bevel and not lod:
  mod=o.modifiers.new('rim','BEVEL');mod.width=min(bevel,min(size)*.32);mod.segments=1
  b.ops.object.modifier_apply(modifier=mod.name)
 bind(o,k,name)
def post(name,k,a,d,r,R=None,n=10):
 if lod and max(r,R or r)<.018:return
 v=Vector(d)-Vector(a)
 b.ops.mesh.primitive_cone_add(vertices=(min(4,n) if lod else n),radius1=r,radius2=R if R!=None else r,depth=v.length,location=(Vector(a)+Vector(d))/2)
 o=b.context.object;o.rotation_euler=v.to_track_quat('Z','Y').to_euler();bind(o,k,name)
def trunk(name,k,*rows):
 ring(name,k,[(z,0,y,w,d) for z,w,d,y in rows],16)
trunk('hips','canvas',(.81,.157,.098,0),(.9,.18,.126,0),(1.03,.15,.116,0))
trunk('spine','storm',(.99,.17,.126,0),(1.09,.155,.102,0),(1.24,.183,.122,0),(1.35,.217,.133,-.009),(1.418,.204,.107,0),(1.46,.088,.09,0))
trunk('hips','rubber',(.97,.181,.131,0),(1.035,.173,.124,0))
pad('hips','brass',(0,-.13,1.002),(.086,.025,.052))
trunk('spine','panel',(1.397,.13,.119,0),(1.491,.112,.115,.01))
trunk('head','rubber',(1.46,.072,.08,0),(1.54,.099,.113,-.018),(1.64,.109,.117,0),(1.72,.087,.092,0))
if role==0:
 trunk('head','canvas',(1.43,.127,.122,.03),(1.56,.133,.132,.035),(1.70,.119,.131,.022),(1.758,.076,.087,.01),(1.775,.023,.03,.01))
 pad('head','rubber',(0,-.118,1.599),(.177,.036,.123),.021)
 pad('head','canvas',(0,-.139,1.544),(.166,.029,.075),.014)
 trunk('hips','storm',(.801,.212,.141,0),(.887,.198,.14,0),(1.047,.175,.131,0))
 pad('spine','tape',(.069,.125,1.295),(.161,.016,.095),.004)
 for x in (.033,.105):
  pad('spine','panel',(x,.135,1.295),(.05,.01,.07))
  pad('spine','tape',(x,.142,1.295),(.021,.004,.042))
 pad('spine','scar',(-.117,-.109,1.276),(.068,.028,.11),.003,.14)
 for i in range(5):pad('spine','tape',(-.109,-.126,1.232+.019*i),(.041,.004,.004),0,-.19)
 post('Lfore','tape',(.433,-.023,1.03),(.467,-.03,.978),.068)
 post('Lfore','metal',(.45,-.085,1),(.45,-.108,1),.043)
 post('Lfore','glass',(.45,-.108,1),(.45,-.113,1),.036)
elif role==2:
 trunk('head','panel',(1.62,.117,.119,.01),(1.701,.115,.114,.01),(1.745,.078,.09,0),(1.76,.037,.04,0))
 pad('head','metal',(0,0,1.758),(.15,.038,.014))
 pad('head','rubber',(0,-.104,1.59),(.19,.048,.07))
 pad('spine','rubber',(0,-.134,1.258),(.045,.027,.481),.006,.65)
 pad('spine','rubber',(0,.13,1.258),(.045,.027,.481),.006,.65)
 pad('hips','canvas',(-.174,.05,.921),(.126,.294,.238),.021)
 pad('hips','brass',(-.242,.05,.954),(.018,.193,.025))
 pad('spine','panel',(0,.156,1.14),(.294,.085,.162),.019)
 for x in (-.075,.075):
  post('spine','metal',(x,.2,1.14),(x,.21,1.14),.056)
  post('spine','panel',(x,.21,1.14),(x,.216,1.14),.023)
 pad('Lfore','panel',(.445,-.094,1.033),(.12,.054,.17),.014,-.53)
 for j in range(4):pad('Lfore','brass',(.435,-.122,1.01+j*.014),(.057,.008,.005))
elif role==3:
 trunk('head','panel',(1.572,.142,.145,0),(1.718,.121,.142,0),(1.77,.094,.104,.007),(1.786,.056,.071,.01))
 pad('head','glass',(0,-.139,1.616),(.224,.044,.112),.019)
 pad('head','metal',(0,-.157,1.675),(.252,.035,.022))
 pad('head','panel',(0,-.123,1.506),(.157,.076,.088))
 for i in range(4):
  for sign in (-1,1):
   pad('spine','panel',(0,.134*sign,1.09+i*.082),(.325+.019*i,.061,.092),.021)
   pad('spine','storm',(0,.169*sign,1.097+i*.082),(.27+.019*i,.017,.055))
 pad('spine','tape',(0,.183,1.34),(.207,.011,.033))
 for i in range(3):
  pad('Lfore','panel',(.424+i*.016,-.115,1.079-i*.053),(.242,.057,.089),.02,-.33)
  pad('Lfore','metal',(.424+i*.016,-.146,1.079-i*.053),(.145,.01,.017))

if role==1:
 trunk('head','brass',(1.625,.133,.157,-.012),(1.66,.122,.134,0),(1.736,.108,.118,.005),(1.78,.069,.076,.005),(1.786,.038,.05,.005))
 pad('head','panel',(0,-.117,1.592),(.22,.069,.089),.022)
 pad('head','rubber',(0,-.132,1.519),(.129,.074,.082),.018)
 pad('head','metal',(0,-.15,1.68),(.076,.048,.045))
 post('head','lamp',(0,-.174,1.68),(0,-.179,1.68),.016)
 for i in range(4):pad('head','metal',(0,-.171,1.499+i*.011),(.057,.006,.004))
 pad('spine','panel',(0,.157,1.267),(.29,.125,.39),.028)
 pad('spine','brass',(.055,.229,1.28),(.155,.046,.294))
 for i in range(7):pad('spine','rubber',(.055,.254,1.207+i*.023),(.119,.008,.011))
 post('spine','metal',(-.102,.209,1.111),(-.102,.209,1.466),.051)
 for z in (1.15,1.405):post('spine','scar',(-.102,.209,z),(-.102,.209,z+.041),.054)
for i in range(12):pad('spine','metal',(0,-.135,1.067+i*.024),(.009,.008,.016),0)
for s in (-1,1):
 def x(a):return s*a
 u='L' if s==1 else 'R'
 t,l,f,a,g,h=[u+i for i in ('thigh','calf','boot','upper','fore','hand')]
 bones[t]=((x(.097),0,.914),(x(.109),-.016,.496),'hips')
 bones[l]=(bones[t][1],(x(.122),0,.109),t)
 bones[f]=(bones[l][1],(x(.122),-.137,.06),l)
 bones[a]=((x(.199),0,1.381),(x(.35),0,1.162),'spine')
 bones[g]=(bones[a][1],(x(.48),-.031,.958),a)
 bones[h]=(bones[g][1],(x(.537),-.045,.864),g)
 if role in (0,2):
  pad('head','glass',(x(.043),-.14,1.599),(.064,.013,.018))
 if role==2:
  post('head','metal',(x(.097),0,1.613),(x(.155),0,1.613),.061)
  post('head','rubber',(x(.155),0,1.613),(x(.163),0,1.613),.044)
  pad('head','brass',(x(.113),0,1.695),(.022,.035,.119),.007,x(-.33))
  pad(t,'storm',(x(.144),.073,.798),(.136,.112,.391),.03)
 if role==3:
  pad(a,'panel',(x(.27),0,1.355),(.181,.294,.173),.044,x(.34))
  pad(a,'metal',(x(.322),-.012,1.332),(.12,.302,.041),.012,x(.34))
  pad(l,'metal',(x(.111),-.09,.34),(.112,.04,.194),.017)

 if role==1:
  pad('head','glass',(x(.052),-.152,1.593),(.09,.017,.051),.008)
  post('head','panel',(x(.05),-.111,1.519),(x(.084),-.153,1.51),.041)
  post('head','brass',(x(.084),-.153,1.51),(x(.089),-.16,1.509),.032)
  pad('spine','rubber',(x(.111),-.112,1.274),(.053,.049,.321),.009,x(.164))
  pad('spine','brass',(x(.12),-.143,1.336),(.053,.016,.051))
  pad('spine','panel',(x(.101),-.151,1.22),(.12,.035,.105))
  pad('spine','tape',(x(.101),-.173,1.244),(.081,.006,.014))
 pad('hips','panel',(x(.17),-.063,.927),(.086,.116,.163),.016)
 pad('hips','storm',(x(.17),-.127,.964),(.084,.018,.052))
 pad('hips','metal',(x(.17),-.14,.953),(.014,.009,.014))
 ring(t,'canvas',[(z,x(xx),y,w,d) for z,xx,y,w,d in [(.475,.108,-.015,.076,.077),(.565,.109,-.018,.083,.096),(.609,.11,-.01,.08,.087),(.81,.096,0,.096,.105),(.909,.092,0,.088,.103)]])
 pad(t,'storm',(x(.185),-.005,.71),(.048,.133,.146))
 pad(t,'panel',(x(.192),-.019,.755),(.051,.136,.031))
 ring(l,'canvas',[(z,x(xx),0,w,d) for z,xx,w,d in [(.146,.12,.071,.069),(.22,.12,.082,.079),(.248,.12,.069,.069),(.35,.116,.081,.088),(.495,.109,.074,.076)]])
 pad(l,'rubber',(x(.108),-.087,.475),(.132,.058,.158),.026)
 pad(l,'panel',(x(.108),-.117,.475),(.102,.034,.104),.016)
 post(l,'tape',(x(.12),0,.288),(x(.12),0,.31),.081)
 pad(f,'rubber',(x(.122),-.048,.058),(.16,.276,.107),.028)
 pad(f,'panel',(x(.122),-.048,.021),(.166,.283,.04))
 post(f,'rubber',(x(.122),0,.071),(x(.122),0,.192),.086,.077)
 for j in range(3):pad(f,'metal',(x(.122),-.086,.113+j*.018),(.082,.019,.008))
 post(a,'storm',(x(.201),0,1.39),(x(.354),0,1.146),.101,.072)
 post(a,'panel',(x(.208),0,1.388),(x(.252),0,1.317),.109,.105)
 post(a,'tape',(x(.275),0,1.272),(x(.287),0,1.251),.093)
 post(g,'canvas',(x(.343),0,1.183),(x(.48),-.031,.959),.077,.054)
 post(g,'rubber',(x(.399),-.013,1.082),(x(.483),-.03,.951),.075,.057)
 post(g,'brass',(x(.405),-.014,1.077),(x(.419),-.017,1.053),.076)
 post(h,'rubber',(x(.472),-.031,.973),(x(.518),-.038,.89),.052,.043)
 for j in range(4):post(h,'rubber',(x(.497+j*.012),-.071+j*.019,.908),(x(.529+j*.012),-.081+j*.018,.851+abs(1-j)*.008),.013,.01,7)
 post(h,'rubber',(x(.475),-.062,.946),(x(.471),-.092,.89),.018,.012)
if role==1:
 pad('Lfore','metal',(.449,-.088,1.004),(.072,.028,.084),.01,-.55)
 pad('Lfore','lamp',(.449,-.104,1.004),(.048,.009,.046),.008,-.55)
 for i in range(10):
  a=i*m.pi/10
  def pt(a):return (-.139-.133*m.sin(a),.115+.068*m.cos(a),1.282+.189*m.cos(a))
  post('spine','scar',pt(a),pt(a+m.pi/10),.012)
b.ops.object.select_all(action='DESELECT')
arm=b.data.armatures.new('B17')
rig=b.data.objects.new(hero,arm);scene.collection.objects.link(rig)
b.context.view_layer.objects.active=rig;rig.select_set(True)
b.ops.object.mode_set(mode='EDIT')
for name,(a,d,parent) in bones.items():
 eb=arm.edit_bones.new(name);eb.head=a;eb.tail=d
 if parent:eb.parent=arm.edit_bones[parent]
b.ops.object.mode_set(mode='OBJECT')
buf=bytearray()
for o,name in meshes:
 o.parent=rig
 group=o.vertex_groups.new(name=name);group.add(list(range(len(o.data.vertices))),1,'REPLACE')
 mod=o.modifiers.new('bind','ARMATURE');mod.object=rig
 o.data.calc_loop_triangles()
 for tri in o.data.loop_triangles:
  buf+=struct.pack('<BB9f',list(bones).index(name),list(mats).index(o.data.materials[0].name),*(t for v in tri.vertices for t in (o.matrix_world@o.data.vertices[v].co)))
if lod:hero+='_lod'
with (root/f'{hero}.bin').open('wb') as out:out.write(struct.pack('<4sIII',b'B17A',len(bones),len(mats),len(buf)//38)+buf)
rig['palette']=str(palette)
scene.unit_settings.system='METRIC'
if not lod:b.ops.wm.save_as_mainfile(filepath=str(root/f'{hero}.blend'))
if not lod:b.ops.export_scene.gltf(filepath=str(root/f'{hero}.glb'),export_format='GLB')
print(hero,len(meshes),len(buf)//38)
