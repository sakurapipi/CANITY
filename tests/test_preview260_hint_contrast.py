"""Targeted status contrast, matching BlendRectWin's integer pixel math.
Not a visual proof for every room, font or display; pair with scene captures.
"""
import re,sys
from pathlib import Path
source=(Path(__file__).resolve().parents[1]/"src/domain/ui/ui_hud.c").read_text("utf-8")
chunk=source[source.index("unsigned hintInk="):source.index("HudPaintCaption(x,top,line,c,hintInk);")]
fg=sorted({int(v,16) for v in re.findall(r"hintInk=(0x[0-9a-fA-F]+)",chunk)})
background,alpha=re.search(r"top\+c.height\+2,(0x[0-9a-f]+),([.0-9]+)f\)",chunk).groups()
bg=int(background,16);a=int(float(alpha)*256)
def chan(c): return [(c>>k)&255 for k in (16,8,0)]
def lum(rgb):
    def f(v):
        v/=255;return v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4
    return sum(w*f(v) for w,v in zip((.2126,.7152,.0722),rgb))
assert len(fg)==4
for name,world in (("white wall",0xffffff),("pale warp pillar",0xdcf3ff),("emergency lamp",0xffedca)):
    under=[(v*a+p*(256-a))>>8 for v,p in zip(chan(bg),chan(world))]
    ratios=[(lum(chan(c))+.05)/(lum(under)+.05) for c in fg]
    print(name," | ".join(f"{r:.2f}:1" for r in ratios))
    assert min(ratios)>=4.5,(name,ratios)
