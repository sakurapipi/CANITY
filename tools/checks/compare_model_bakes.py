"""Compare model_bake_probe snapshots for baseline, candidate and a second fresh candidate.
Usage: python tools/checks/compare_model_bakes.py baseline candidate repeat sheet.png
The probe emits native BGRA on little-endian Windows/Web. Pillow is needed only for QA.
"""
from pathlib import Path
import argparse
from PIL import Image, ImageChops, ImageDraw, ImageFont

def assets(folder):
    result = {}
    for line in (folder/'bounds.txt').read_text().splitlines():
        f = line.split()
        if len(f)!=7 or not (folder/(f[0]+'.bgra')).is_file(): continue
        w,h,*box=map(int,f[1:])
        raw=(folder/(f[0]+'.bgra')).read_bytes()
        assert len(raw)==w*h*4,(f[0],len(raw))
        result[f[0]]=(box,Image.frombytes('RGBA',(w,h),raw,'raw','BGRA'))
    assert len(result)==54,len(result)
    return result

def main(before,after,repeat,sheet):
    a,b,r=map(assets,(before,after,repeat))
    assert a.keys()==b.keys()==r.keys()
    changed=mask_max=0
    for k in a:
        (bo,im),(bn,output),(br,again)=a[k],b[k],r[k]
        assert bn==br and output.size==again.size,(k,bn,br)
        if k.startswith('themed-case-'):
            assert tuple(v*2 for v in im.size)==output.size
            assert all(abs(bn[i]/2-bo[i])<=1 for i in range(4)),(k,bo,bn)
        else:
            assert bo==bn and im.size==output.size,(k,bo,bn)
        assert output.tobytes()==again.tobytes(),k+' unstable'
        mask=im.getchannel('A');newmask=output.getchannel('A').resize(im.size,Image.Resampling.BOX)
        aerr=sum(ImageChops.difference(mask,newmask).histogram()[1:])
        frac=aerr/max(1,sum(mask.histogram()[1:]))
        mask_max=max(mask_max,frac)
        assert frac<(.12 if im.size!=output.size else .015),(k,'alpha change',frac)
        diff=ImageChops.difference(im.convert('RGB'),output.resize(im.size,Image.Resampling.BOX).convert('RGB')).getbbox()
        changed+=diff is not None
        if k in ['listener-0','collector-0','warden-0','spider-0','case-0','themed-case-5']:
            assert diff,k
        if k.startswith('case-') or k.startswith('themed-case-'):
            assert diff,k
    # Tone, silhouette and action readability matter more than counting changed
    # pixels. These are the *original* tells in nominal 256-unit bake coordinates.
    cues={'listener':(110,31,146,74),'collector':(132,72,160,97),
          'spider':(114,177,143,189),'warden':(177,46,207,86),
          'mimic':(86,101,172,163),'light':(116,29,140,62),
          'scavenger':(116,33,139,67)}
    for form,roi in cues.items():
        for tier in range(4):
            k=f'{form}-{tier}'
            x,y=(q[k][1] for q in (a,b))
            region=tuple(v*x.width//256 for v in roi)
            assert x.crop(region).tobytes()==y.crop(region).tobytes(),(k,'threat cue')
    # Comparison crops are fixed in source coordinates, shared across each A/B.
    cells=[('listener-0','Listener',None),('collector-0','Collector',None),
           ('spider-0','Silk spider',None),('warden-0','Warden',None),
           ('themed-case-3','Steel supply case',None)]
    cell_w,cell_h=240,265
    out=Image.new('RGB',(len(cells)*cell_w,2*cell_h+95),(22,28,32))
    d=ImageDraw.Draw(out)
    try: font=ImageFont.truetype('C:/Windows/Fonts/segoeui.ttf',19)
    except OSError: font=ImageFont.load_default()
    d.text((15,9),'CANITY  /  Sprite bake comparison     |     Before (top)  /  After (bottom)',font=font,fill='#f8f3d5')
    for i,(key,title,_) in enumerate(cells):
        box=a[key][0];crop=(box[0]-3,box[1]-3,box[2]+4,box[3]+4)
        for row,data in enumerate([a,b]):
            source=data[key][1]; ratio=source.width/a[key][1].width
            im=source.crop(tuple(round(c*ratio) for c in crop))
            factor=min((cell_w-20)/im.width,(cell_h-20)/im.height)
            im=im.resize((int(im.width*factor),int(im.height*factor)),Image.Resampling.LANCZOS)
            xx=i*cell_w+(cell_w-im.width)//2
            yy=42+row*cell_h+(cell_h-im.height)//2
            out.paste(im,(xx,yy),im)
        d.text((i*cell_w+13,2*cell_h+47),title,font=font,fill='#e5dcc6')
    out.save(sheet)
    print(f'{len(a)} deterministic snapshots; {changed} changed; all same-resolution bounds identical, 21 doubled case bounds within 1 reference pixel; 28/28 preserved threat cue regions; largest alpha coverage delta {mask_max:.3%}.')
if __name__=='__main__':
    p=argparse.ArgumentParser()
    for arg in ('before','after','repeat','sheet'):p.add_argument(arg,type=Path)
    main(**vars(p.parse_args()))
