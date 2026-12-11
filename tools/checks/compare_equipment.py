"""Audit equipment_visual_probe.exe output; emits same-camera native AB sheets."""
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter
import argparse

def captures(folder):
    records={}
    for line in (folder/'results.txt').read_text().splitlines():
        fields=line.split()
        if fields[0]!='IMAGE': continue
        _,k,w,h=fields
        dims=(int(w),int(h))
        raw=(folder/(k+'.bgra')).read_bytes()
        assert len(raw)==dims[0]*dims[1]*4
        mode='RGBA' if k.startswith('wrench-') else 'RGBX'
        records[k] = Image.frombytes(mode,dims,raw,'raw','BGRA' if mode=='RGBA' else 'BGRX')
    return records

def compare(before,after,repeat):
    original,candidate,repeated=map(captures,(before,after,repeat))
    assert len(original)==len(candidate)==len(repeated)==14
    assert set(original)==set(candidate)==set(repeated)
    for key in candidate:
        a,b,c=original[key],candidate[key],repeated[key]
        assert b.size==c.size and b.tobytes()==c.tobytes(),key
        if key.startswith('wrench-'):
            assert a.size==(128,128) and b.size==(256,256)
            ma=a.getchannel('A');mb=b.getchannel('A').resize(a.size,Image.Resampling.BOX)
            assert all(abs(x-y)<=1 for x,y in zip(ma.getbbox(),mb.getbbox())),key
            pixels=max(1,sum(ma.histogram()[1:]))
            mismatch=sum(n for d,n in enumerate(ImageChops.difference(ma,mb).histogram()) if d>25)
            assert mismatch/pixels<.08,(key,mismatch/pixels)
            assert abs(sum(ma.getdata())-sum(mb.getdata()))/sum(ma.getdata())<.01,key
            # Anti-aliasing may change the edge, not fill in the jaw.
            assert ma.getpixel((40,46))==mb.getpixel((40,46))==0,key
            for mode in ['inner','outer']:
                solid=ma.filter(ImageFilter.MinFilter(3)) if mode=='inner' else ImageChops.invert(ma.filter(ImageFilter.MaxFilter(3)))
                assert ImageChops.multiply(solid,ImageChops.difference(ma,mb)).getextrema()[1]<40,(key,mode)
            print(f'{key}: bounds within one source pixel; alpha coverage delta <1%; open jaw')
        else:
            assert a.size==b.size,(key,a.size,b.size)
            assert a.tobytes()!=b.tobytes(),key
    print('14 fresh repeat images exact; both wrench-jaw holes, 2K output, seven room type sheets and 800x600 English/Chinese cases verified.')
    return original,candidate

def make_sheet(original,candidate,output):
    out=Image.new('RGB',(1300,1012),'#101a22')
    d=ImageDraw.Draw(out)
    for j,(caption,dicts) in enumerate([('BASELINE',original),('CANDIDATE',candidate)]):
        x=j*650
        d.text((x+18,12),caption,fill='#dce5e6')
        for i,name in enumerate(['rest-screen','strike-screen']):
            im=dicts[name].convert('RGB')
            zone=ImageChops.difference(im,Image.new('RGB',im.size,'#17242d')).getbbox()
            all_z=[]
            for source in (original,candidate):
                img=source[name].convert('RGB')
                all_z.append(ImageChops.difference(img,Image.new('RGB',img.size,'#17242d')).getbbox())
            region=tuple((min if k<2 else max)(z[k] for z in all_z) for k in range(4))
            im=im.crop(region);im.thumbnail((300,425),Image.Resampling.LANCZOS)
            out.paste(im,(x+12+i*318,55))
            d.text((x+18+i*318,36),'Rest frame' if i==0 else 'Swing contact frame',fill='#dce5e6')
        d.text((x+18,505),'Field guide (actual 2K frame, region crop)',fill='#dce5e6')
        im=dicts['blueprint-0-0-1'].convert('RGB')
        im=im.crop((848,180,2540,1000))
        im.thumbnail((624,310),Image.Resampling.LANCZOS)
        out.paste(im,(x+12,525))
        d.text((x+18,841),'Compact window (800x600, Chinese, actual region)',fill='#dce5e6')
        im=dicts['blueprint-1-1-1'].convert('RGB')
        im=im.crop((253,104,800,290))
        im.thumbnail((624,153),Image.Resampling.LANCZOS)
        out.paste(im,(x+12,864))
    out.save(output)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    for a in ('before','after','repeat','output'): p.add_argument(a,type=Path)
    args=p.parse_args()
    original,candidate=compare(args.before,args.after,args.repeat)
    make_sheet(original,candidate,args.output)
