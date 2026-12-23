"""Bake dossier plates from the very same joint-local C3V1 triangles the
game loads. Offline and deterministic. No screenshots, gameplay or assets
from any third-party game. pip: numpy, pillow. Run after Depth.py."""
import argparse,struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
root=Path(__file__).resolve().parents[1]
dtype=np.dtype([('abc','<u2',(3,)),('pad','<u2'),('material','<u4')])
def models(raw):
 assert raw[:4]==b'C3V1'; i=4
 for expected in range(40):
  figure,n=struct.unpack_from('<II',raw,i);i+=8
  assert figure==expected and 0<n<=10
  tris=[];mats=[];slots=set()
  for j in range(n):
   bone,nv,nf,pad,*pivot=struct.unpack_from('<4I3f',raw,i);i+=28
   assert nv<=4096 and nf<=8192 and bone not in slots;slots.add(bone)
   verts=np.frombuffer(raw,dtype='<f4',count=nv*3,offset=i).reshape(-1,3)+pivot;i+=nv*12
   faces=np.frombuffer(raw,dtype=dtype,count=nf,offset=i);i+=nf*12
   tris.append(verts[faces['abc']]);mats.append(faces['material'])
  yield np.concatenate(tris),np.concatenate(mats)
 assert i==len(raw)
def plates(tris,material,t,n=128,angle=-.29):
 view=np.array([np.cos(angle),np.sin(angle),.17]);view/=np.linalg.norm(view)
 right=np.cross(view,[0,0,1]);right/=np.linalg.norm(right);up=np.cross(right,view)
 proj=tris@np.array([right,-up,view]).T
 low=proj[:,:,:2].min(axis=(0,1));hi=proj[:,:,:2].max(axis=(0,1))
 proj[:,:,:2]=(proj[:,:,:2]-(hi+low)/2)*((n-12)/max(hi-low))+n/2
 c=np.stack([(material>>16)&255,(material>>8)&255,material&255],axis=1).astype(float)
 tag=material>>24
 c[tag==2]=[[121,205,242],[169,154,255],[240,196,90],[241,43,28]][t]
 normals=np.cross(tris[:,1]-tris[:,0],tris[:,2]-tris[:,0])
 norms=np.linalg.norm(normals,axis=1);normals/=np.maximum(norms[:,None],1e-10)
 key=np.maximum(0,normals@np.array([.56,-.47,.69]))
 f=.61+key*.57+.06*np.abs(normals[:,2]); f[(tag==1)|(tag==2)]=1.12
 rgba=np.column_stack((np.clip(c*f[:,None],0,255),np.full(len(c),255))).astype('uint8')
 image=np.zeros((n,n,4),'uint8');zbuf=np.full((n,n),-np.inf)
 for (a,b,d),col in zip(proj,rgba):
  x0,y0=np.maximum(0,np.floor(np.min([a[:2],b[:2],d[:2]],axis=0)).astype(int))
  x1,y1=np.minimum(n-1,np.ceil(np.max([a[:2],b[:2],d[:2]],axis=0)).astype(int))
  if x1<x0 or y1<y0:continue
  x=np.arange(x0,x1+1)+.5;y=(np.arange(y0,y1+1)+.5)[:,None]
  den=(b[1]-d[1])*(a[0]-d[0])+(d[0]-b[0])*(a[1]-d[1])
  if abs(den)<1.e-7:continue
  u=((b[1]-d[1])*(x-d[0])+(d[0]-b[0])*(y-d[1]))/den
  v=((d[1]-a[1])*(x-d[0])+(a[0]-d[0])*(y-d[1]))/den
  depth=u*a[2]+v*b[2]+(1-u-v)*d[2]
  sl=np.s_[y0:y1+1,x0:x1+1]; hit=(u>=0)&(v>=0)&(u+v<=1)&(depth>zbuf[sl])
  zbuf[sl][hit]=depth[hit];image[sl][hit]=col
 return Image.fromarray(image)
def bake(src,out,sheet):
 raw=src.read_bytes();buf=bytearray(b'CP01')
 imsheet=Image.new('RGB',(10*128,4*145),(17,25,31));dr=ImageDraw.Draw(imsheet)
 names=['Listener','Choir','Needle','Photophage','Gleaner','Rummager','Gatekeeper','Loom','Siphon','Latch']
 for index,(geometry,material) in enumerate(models(raw)):
  im=plates(geometry,material,index//10)
  alpha=np.array(im.getchannel('A'));assert np.count_nonzero(alpha)>150
  # Exact coverage and a per-plate palette; index 0 always means transparent.
  pi=im.convert('RGB').quantize(colors=255,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
  pal=bytes(pi.getpalette()[:765]);buf.extend(bytes(3)+pal+bytes(765-len(pal)))
  idx=np.asarray(pi).astype(np.uint16)+1;idx[alpha==0]=0
  buf.extend(idx.astype('uint8').tobytes())
  x,y=(index%10)*128,(index//10)*145;imsheet.paste(im,(x,y),im)
  dr.text((x+3,y+127),f'{names[index%10]} {index//10+1}',fill=(183,188,171))
 if out:out.write_bytes(buf)
 if sheet:imsheet.save(sheet)
if __name__=='__main__':
 p=argparse.ArgumentParser();p.add_argument('--src',type=Path,default=root/'res/depth.c3v');p.add_argument('--out',type=Path,default=root/'res/dossier.c3p');p.add_argument('--sheet',type=Path);a=p.parse_args();bake(a.src,a.out,a.sheet)
