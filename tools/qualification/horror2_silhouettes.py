"""Three-view orthographic silhouette audit of the actual 40 C3V1 assets (not a frame-rate or gameplay test).

The CPU/D3D volume gallery remains the separate proof that the executable uses these meshes.
Binary masks remove palette, material and lighting; normalize each view uniformly so a straight
model scale increase alone cannot pass as an evolved shape. Percentages are diagnostic, not taste.
"""
import argparse, hashlib, io, json, math, struct
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw

def load(path):
    blob=path.read_bytes()
    r=io.BytesIO(blob)
    def unpack(fmt):
        n=struct.calcsize('<'+fmt)
        return struct.unpack('<'+fmt,r.read(n))
    if r.read(4)!=b'C3V1':raise ValueError('No native 40-model resource')
    shapes=[]
    for model in range(40):
        idx,k=unpack('II')
        if idx!=model or not 1<=k<=10:raise ValueError('Invalid model table')
        vs=[];fs=[]
        for _ in range(k):
            _,nv,nf,_,px,py,pz=unpack('IIIIfff');base=len(vs)
            for _ in range(nv):
                x,y,z=unpack('fff');vs.append((x+px,y+py,z+pz))
            for _ in range(nf):
                a,b,c,_,_=unpack('HHHHI')
                if max(a,b,c)>=nv:raise ValueError('Invalid face')
                fs.append((a+base,b+base,c+base))
        shapes.append((vs,fs))
    if r.read(1):raise ValueError('Trailing C3V1 data')
    return shapes,hashlib.sha256(blob).hexdigest()
def mask(shape,yaw,elevation):
    vs,fs=shape
    a,b=math.radians(yaw),math.radians(elevation)
    co,si,cb,sb=math.cos(a),math.sin(a),math.cos(b),math.sin(b)
    xy=[(-x*si+y*co,(-x*co-y*si)*sb+z*cb) for x,y,z in vs]
    xmin,xmax=min(x for x,y in xy),max(x for x,y in xy)
    ymin,ymax=min(y for x,y in xy),max(y for x,y in xy)
    sz=168;scale=(sz-8)/max(xmax-xmin,ymax-ymin)
    uv=[(round(sz/2+(x-(xmin+xmax)/2)*scale),round(sz-4-(y-ymin)*scale)) for x,y in xy]
    img=Image.new('1',(sz,sz));d=ImageDraw.Draw(img)
    for i,j,k in fs:d.polygon((uv[i],uv[j],uv[k]),fill=1)
    return img
def different(a,b):
    xor=ImageChops.logical_xor(a,b).histogram()[255];union=ImageChops.logical_or(a,b).histogram()[255]
    return round(xor/max(union,1),4)
def main():
    q=argparse.ArgumentParser(description=__doc__)
    q.add_argument('out',type=Path);q.add_argument('--resource',type=Path,default=Path(__file__).resolve().parents[2]/'res/depth.c3v')
    q.add_argument('--previous',type=Path,help='Prior silhouettes.json; compare geometry independent of color/scale.')
    args=q.parse_args();args.out.mkdir(parents=True,exist_ok=False)
    meshes,digest=load(args.resource);views=((0,0),(90,0),(32,11));stats=[]
    gallery=Image.new('RGB',(4*168,10*(168+17)),(22,24,32));d=ImageDraw.Draw(gallery)
    for model in range(10):
        masks=[[mask(meshes[model+10*t],a,b) for a,b in views] for t in range(4)]
        for tier,ms in enumerate(masks):
            x,y=tier*168,model*(168+17)
            d.text((x+4,y+2),'model %02d / tier %d'%(model,tier+1),fill=(213,218,224))
            gallery.paste((232,226,216),(x,y+17,x+168,y+185),ms[2])
        for t in range(1,4):
            delta=[different(x,y) for x,y in zip(masks[t-1],masks[t])]
            stats.append({'model':model,'tiers':[t,t+1],'silhouette_xor_over_union':delta,'mean':round(sum(delta)/3,4),'strongest':max(delta)})
    gallery.save(args.out/'uniform-normalized-silhouettes.png')
    report={'resource_sha256':digest,'model_count':len(meshes),'adjacent_pairs':len(stats),'views_yaw_elevation_degrees':views,'comparisons':stats,
            'smallest_mean':min(x['mean'] for x in stats),'mean':round(sum(x['mean'] for x in stats)/30,4),
            'note':'Normalized binary geometry only; a numerical difference is not proof of a good silhouette.'}
    if args.previous:
        prior=json.loads(args.previous.read_text(encoding='utf8'))
        if prior['resource_sha256']==digest or prior['adjacent_pairs']!=30:raise ValueError('Wrong baseline resource')
        report['previous_sha256']=prior['resource_sha256']
        report['old_mean']=prior['mean']
        report['no_more_than_5pct_old']=sum(x['mean']<=.05 for x in prior['comparisons'])
        report['no_more_than_5pct_new']=sum(x['mean']<=.05 for x in stats)
        report['improved_pairs']=sum(a['mean']>b['mean'] for a,b in zip(stats,prior['comparisons']))
    (args.out/'silhouettes.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print('40 meshes, 30 adjacent pairs, 3 neutral views; smallest/average normalized shape change:',report['smallest_mean'],report['mean'])
    if args.previous and (report['smallest_mean']<=.05 or report['mean']<=report['old_mean']):
        raise SystemExit('At least one adjacent form is near-identical or overall silhouette separation did not improve. Inspect the plate.')
if __name__=='__main__':main()