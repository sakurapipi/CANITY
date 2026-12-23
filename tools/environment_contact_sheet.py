from pathlib import Path
import argparse,json,re,statistics,sys
from PIL import Image,ImageDraw,ImageOps,ImageFilter,ImageStat,ImageChops
from itertools import combinations
names=['01 ASHLAR / Swap gate','02 STEEL / Debt vault','03 TIMBER / Madness covenant','04 WARD / Vital exchange','05 FROST / Overload beacon','06 BOILER / Resonance well','07 FLESH / Borrowed heart']
def band(im,kind):
    im=ImageOps.grayscale(im)
    W,H=im.size; bounds={'floor':(.10,.70,.85,.96),'ceiling':(.10,.01,.90,.24),'wall':(.65,.30,.98,.61),'overall':(.08,.04,.97,.96)}[kind]
    im=im.crop(tuple(int(c*(W if i%2==0 else H)) for i,c in enumerate(bounds))).resize((110,52))
    return ImageOps.autocontrast(im,cutoff=2)
def average_delta(a,b): return ImageStat.Stat(ImageChops.difference(a,b)).mean[0]
def main():
    arg=argparse.ArgumentParser();arg.add_argument('output',type=Path);a=arg.parse_args();o=a.output
    base=o/'baseline';new=o/'candidate'
    metrics={};grids={}
    for label,path in [('baseline',base),('candidate',new)]:
        text=(path/'native.log').read_text(encoding='utf8');rows=re.findall(r'^grid .+$',text,re.M);grids[label]=rows
        if len(rows)!=28 or 'PASS seven family surfaces' not in text:raise RuntimeError(f'{label}: incomplete maps')
        for r in ['cpu','gpu']:
            for region in ['floor','ceiling','wall','overall']:
                vec=[]
                for cam in ['corner','corridor']:
                    pictures=[band(Image.open(path/f'fixed-{t}-{cam}-{r}.ppm'),region) for t in range(7)]
                    vec += [average_delta(pictures[i],pictures[j]) for i,j in combinations(range(7),2)]
                metrics[f'{label}-{r}-{region}']={'mean':round(statistics.mean(vec),2),'min':round(min(vec),2)}
    if grids['baseline']!=grids['candidate']:raise RuntimeError('map/metadata mismatch')
    for prefix,views in [('play',['room','hall']),('fixed',['corner','corridor'])]:
        for view in views:
            for gray in (False, True):
                w,h=292,183; sheet=Image.new('RGB',(w*3,(h+26)*7),(17,16,17));d=ImageDraw.Draw(sheet)
                for t,s in enumerate(names):
                    for col,(kind,route) in enumerate([('baseline','gpu'),('candidate','gpu'),('candidate','cpu')]):
                        p=Image.open(o/kind/f'{prefix}-{t}-{view}-{route}.ppm')
                        if gray:p=ImageOps.grayscale(p).convert('RGB')
                        p=p.resize((w,h),Image.Resampling.LANCZOS);X,Y=col*w,t*(h+26);sheet.paste(p,(X,Y));d.text((X+4,Y+h+2),f'{s} | {kind} {route.upper()}',fill='#d8d2c1')
                sheet.save(o/f'{prefix}-{view}{"-gray" if gray else ""}-sheet.jpg',quality=88)
    print(json.dumps(metrics,indent=2));(o/'grayscale-metrics.json').write_text(json.dumps(metrics,indent=2),encoding='utf8')
    print('PASS matching 28 maps; complete 112 source views + paired gray/color sheets')
if __name__=='__main__':main()
