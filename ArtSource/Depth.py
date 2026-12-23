"""CANITY 2.53. Blender 4.5. Build articulated models and export the native mesh library.
+X faces forward, +Z up. Origins are rotation pivots. The editor offsets collections
for inspection only. Color high byte tags emission, evolution markings and bags.
"""
import bpy,bmesh,math,random,struct,os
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
# Resaving an otherwise identical Blender scene changes its container metadata.
# Preserve the already-approved editable tier-I files unless explicitly regenerating them.
preserved=set(variants.glob("T1_*.blend")) if os.getenv("CANITY_REBUILD_BASE_SCENES")!="1" else set()
def save(index):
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
 target=variants/(coll.name+'.blend')
 if target not in preserved:
  bpy.data.libraries.write(str(target),{scene},fake_user=True,compress=True)
 bpy.data.scenes.remove(scene)
 for ob in coll.objects:ob.location+=V((index%10*1.55,rank*1.6,0))
 print(coll.name,count,'triangles')
# The historical silhouettes live in their own art-only recipe. Use the original
# editor/mesh exporter so both Windows paths and every editor scene agree.
classic = root / 'ArtSource' / 'ClassicFigures.py'
exec(compile(classic.read_text(encoding='utf-8'), str(classic), 'exec'), globals())
bpy.context.preferences.filepaths.save_version=0
(root/'res'/'depth.c3v').write_bytes(out)
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ArtSource'/'Depth.blend'),compress=True)


# Normalize each library to a full, independently openable editor file.
for path in sorted(variants.glob("T[1-4]_*.blend")):
 if path in preserved:continue
 bpy.ops.wm.open_mainfile(filepath=str(path),load_ui=False)
 assert bpy.context.scene.name==path.stem and len(bpy.context.scene.objects)>=9
 for screen in bpy.data.screens:
  for area in screen.areas:
   if area.type=='VIEW_3D':
    area.spaces.active.region_3d.view_distance=2.6
    area.spaces.active.region_3d.view_location=(0,0,.55)
    area.spaces.active.shading.color_type='MATERIAL'
 bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
