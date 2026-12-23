from pathlib import Path
from PIL import Image, ImageDraw, ImageOps,ImageChops,ImageStat
import statistics,sys,re,json
p=Path(sys.argv[1]);w,h=190,120
names=['Vault: crumbling brick', 'Steel: sprung skin','Gallery: torn canvas','Ward: peeling enamel','Freezer: fractured glaze','Boiler: weeping collar','Organ: living seam']
stats={}
for gray in (0,1):
    sheet=Image.new('RGB',(w*3,(h+20)*7),(22,23,23));d=ImageDraw.Draw(sheet)
    for t,name in enumerate(names):
        for i,(b,r) in enumerate([('baseline','gpu'),('candidate','gpu'),('candidate','cpu')]):
            im=Image.open(p/b/f'finish-{t}-00-{r}.pnm').convert('RGB')
            if gray: im=ImageOps.grayscale(im).convert('RGB')
            X,Y=w*i,(h+20)*t;sheet.paste(im.resize((w,h),Image.Resampling.LANCZOS),(X,Y));d.text((X+2,Y+h+2),f'{name} {b[:3]} {r}',fill='white')
    sheet.save(p/f'close-material-{"gray" if gray else "color"}.jpg',quality=91)
seq=[Image.open(p/'candidate'/f'finish-6-{k:02d}-gpu.pnm').resize((448,280),Image.Resampling.LANCZOS) for k in range(12)]
seq[0].save(p/'breathing-wall.gif',save_all=True,append_images=seq[1:],duration=320,loop=0,disposal=2)
for k in ['baseline','candidate']:
    log=(p/k/'native.log').read_text()
    groups={}
    for t,v,r,tr,ms in re.findall(r'fixed (\d+) (\d+) (cpu|gpu) tris=(\d+) ms=([\d.]+)',log):
        groups.setdefault(r,[]).append((int(tr),float(ms)))
    stats[k]={r:{'median_ms':round(statistics.median(x[1] for x in rows),4),'total_triangles':sum(x[0] for x in rows),'samples':len(rows)} for r,rows in groups.items()}
stats['diff_pixels']={}
for r in ('cpu','gpu'):
    n=[]
    for k in range(1,12):
        a=Image.open(p/'candidate'/f'finish-6-{k-1:02d}-{r}.pnm');b=Image.open(p/'candidate'/f'finish-6-{k:02d}-{r}.pnm');im=ImageChops.difference(a,b)
        n.append(sum(x!=0 or y!=0 or z!=0 for x,y,z in im.getdata()))
    stats['diff_pixels'][r]=n
(p/'wall-run.json').write_text(json.dumps(stats,indent=2)); print(stats)
