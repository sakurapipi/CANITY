import bpy as b, math as m, struct, os
from mathutils import Vector
from pathlib import Path
root=Path(__file__).resolve().parent
b.ops.wm.read_factory_settings(use_empty=True)
scene=b.context.scene
palette={'canvas':'303c40','storm':'45565b','panel':'212d32','rubber':'141a1d','brass':'c08543','metal':'829091','tape':'e3c287','amber':'f09734','glass':'15454b','lamp':'89dccd','scar':'963f28'}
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
 b.ops.mesh.primitive_cube_add(size=1,location=pos)
 o=b.context.object;o.dimensions=size
 b.ops.object.transform_apply(location=False,rotation=False,scale=True)
 o.rotation_euler.y=angle
 if bevel:
  mod=o.modifiers.new('rim','BEVEL');mod.width=min(bevel,min(size)*.32);mod.segments=1
  b.ops.object.modifier_apply(modifier=mod.name)
 bind(o,k,name)
def post(name,k,a,d,r,R=None,n=10):
 v=Vector(d)-Vector(a)
 b.ops.mesh.primitive_cone_add(vertices=n,radius1=r,radius2=R if R!=None else r,depth=v.length,location=(Vector(a)+Vector(d))/2)
 o=b.context.object;o.rotation_euler=v.to_track_quat('Z','Y').to_euler();bind(o,k,name)
def trunk(name,k,*rows):
 ring(name,k,[(z,0,y,w,d) for z,w,d,y in rows],16)
trunk('hips','canvas',(.81,.157,.098,0),(.9,.18,.126,0),(1.03,.15,.116,0))
trunk('spine','storm',(.99,.17,.126,0),(1.09,.155,.102,0),(1.24,.183,.122,0),(1.35,.217,.133,-.009),(1.418,.204,.107,0),(1.46,.088,.09,0))
trunk('hips','rubber',(.97,.181,.131,0),(1.035,.173,.124,0))
pad('hips','brass',(0,-.13,1.002),(.086,.025,.052))
trunk('spine','panel',(1.397,.13,.119,0),(1.491,.112,.115,.01))
trunk('head','rubber',(1.46,.072,.08,0),(1.54,.099,.113,-.018),(1.64,.109,.117,0),(1.72,.087,.092,0))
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
pad('Lfore','metal',(.449,-.088,1.004),(.072,.028,.084),.01,-.55)
pad('Lfore','lamp',(.449,-.104,1.004),(.048,.009,.046),.008,-.55)
for i in range(10):
 a=i*m.pi/10
 def pt(a):return (-.139-.133*m.sin(a),.115+.068*m.cos(a),1.282+.189*m.cos(a))
 post('spine','scar',pt(a),pt(a+m.pi/10),.012)
b.ops.object.select_all(action='DESELECT')
arm=b.data.armatures.new('B17')
rig=b.data.objects.new('Mason',arm);scene.collection.objects.link(rig)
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
with (root/'Mason.bin').open('wb') as out:out.write(struct.pack('<4sIII',b'B17A',len(bones),len(mats),len(buf)//38)+buf)
rig['palette']=str(palette)
scene.unit_settings.system='METRIC'
b.ops.wm.save_as_mainfile(filepath=str(root/'Mason.blend'))
b.ops.export_scene.gltf(filepath=str(root/'Mason.glb'),export_format='GLB')
print('Mason',len(meshes),len(buf)//38)
