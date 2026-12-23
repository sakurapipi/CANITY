"""Create labelled sheets from validate_horror3_props.py's unchanged raster output."""
from PIL import Image, ImageOps, ImageDraw, ImageFont
from pathlib import Path
import argparse
a = argparse.ArgumentParser()
a.add_argument('frames', type=Path)
d = a.parse_args().frames
subjects = ['01  Acoustic well', '02  Debt vault', '03  Overload beacon',
            '04  Exchange tanks', '05  Rail gate', '06  Contract press', '07  Borrowed heart']
try:
    note = ImageFont.truetype('segoeui.ttf', 15)
    heading = ImageFont.truetype('segoeuib.ttf', 18)
except OSError:
    note = heading = ImageFont.load_default()
def sheet(key, title, columns, source, count, cw, ch):
    for j, indices in enumerate((range(4),range(4,7)),1):
        dw = cw * count + 14
        dh = 74 + len(indices) * (ch+32)
        img = Image.new('RGB',(dw,dh),'#111718')
        draw = ImageDraw.Draw(img)
        draw.text((8,6),title,font=heading,fill='#e2e0cf')
        for c in range(count):
            draw.text((c*cw+8,39),columns[c],font=note,fill='#abc1bd')
        for row,k in enumerate(indices):
            y = 64+row*(ch+32)
            draw.text((8,y),subjects[k],font=note,fill='#dfd6b8')
            for c in range(count):
                f = source(k,c)
                native = Image.open(d/f)
                im = ImageOps.contain(native,(cw-4,ch),method=Image.Resampling.LANCZOS)
                img.paste(im,(c*cw+7+(cw-4-im.width)//2,y+22+(ch-im.height)//2))
        img.save(d/(key+'-'+str(j)+'.jpg'),quality=92,subsampling=0)
sheet('rooms-AB','Generated floors: exterior entrance -> live landmark (same camera per pair)',
    ['Layout A | native D3D11','Layout A | software CPU','Layout B | native D3D11','Layout B | software CPU'],
    lambda k,c:f"room{k}-{'AB'[c//2]}-{'Combine' if c%2==0 else 'CPU'}.ppm",4,316,210)
sheet('prop-states','Staged asset inspection: real mesh + its two real controls, native D3D11',
    ['Idle','Prepared','Opening / effect active','Spent'],
    lambda k,c:f'props-{k}-s{c}-Combine.ppm',4,286,205)
sheet('room-catalog','Actual help archive page, extracted game portrait, and native mesh (inspection plinth)',
    ['Help -> Rooms','Room portrait','3D inspection | D3D11','3D inspection | CPU'],
    lambda k,c: [f'dossier-{k}.ppm',f'portrait-{k}.ppm',f'props-{k}-s0-Combine.ppm',f'props-{k}-s0-CPU.ppm'][c],
    4,300,210)
