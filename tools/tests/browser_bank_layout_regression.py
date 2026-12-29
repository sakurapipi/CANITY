"""Threat Bank Web pixel/interaction regression at 960x540."""
import argparse
from io import BytesIO
from pathlib import Path

from PIL import Image
from playwright.sync_api import sync_playwright

from browser_hybrid_input_regression import ROOT, server, wait
from browser_menu_chrome_regression import press

INK = (184,172,207)
GOLD = (229,189,102)
TITLE = (238,232,255)

def band_rows(image, start, end, colors):
    return [y for y in range(start,end)
            if any(image.getpixel((x,y)) in colors for x in range(20,535))]

def capture(page):
    return Image.open(BytesIO(page.locator("#canvas").screenshot())).convert("RGB")

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    cli.add_argument("--entry",default="index.html")
    cli.add_argument("--baseline",action="store_true")
    args=cli.parse_args()
    with server(args.dist) as origin,sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        ctx=browser.new_context(locale="zh-CN",viewport={"width":960,"height":540},has_touch=True,is_mobile=True,service_workers="block")
        ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
        p=ctx.new_page()
        p.goto(origin+args.entry,wait_until="domcontentloaded")
        wait(p,"window.__canityReady && Module._CanityProbeState()===0")
        for k in ('7','ArrowUp','ArrowUp','Enter','ArrowDown','ArrowDown','Enter',*('ArrowDown',)*5,'Enter','ArrowDown','Enter','Escape','Escape'):
            press(p,k)
        wait(p,"document.documentElement.lang==='en'")
        p.reload(wait_until="domcontentloaded")
        wait(p,"window.__canityReady && Module._CanityProbeState()===0 && document.documentElement.lang==='en'")
        p.locator("#boot").wait_for(state="hidden")
        press(p,"6")
        wait(p,"Module._CanityProbeState()===12")
        image=capture(p)
        box=p.locator("#canvas").bounding_box()
        assert image.width==960 and 450<=image.height<=540,image.size
        scale=image.height/540
        top,bottom=round(290*scale),round(311*scale)
        carry=band_rows(image,round(196*scale),bottom,{INK,GOLD})
        contract=band_rows(image,top,bottom,{TITLE})
        assert len(carry)>=14 and len(contract)>=5,(carry,contract)
        overlap=carry[-1]>=contract[0]
        assert overlap==args.baseline,(carry[-1],contract[0])
        print("W33", "baseline overlap reproduced" if overlap else "no caption/title overlap", {"carry_last":carry[-1],"contract_first":contract[0]})

        # Mouse/touch share the route. A trusted touch drag changes the
        # contract title while held, without needing a second tap.
        cdp=ctx.new_cdp_session(p)
        def send(kind,x=None,y=None):
            pts=[] if x is None else [{"x":x,"y":y,"id":1}]
            cdp.send("Input.dispatchTouchEvent",{"type":kind,"touchPoints":pts})
        before=image.crop((20,top,530,bottom)).tobytes()
        send("touchStart",240,box["y"]+319*scale)
        p.wait_for_timeout(150)
        send("touchMove",503,box["y"]+319*scale)
        p.wait_for_timeout(200)
        while_held=capture(p).crop((20,top,530,bottom)).tobytes()
        send("touchEnd")
        assert while_held!=before, "Contract label failed to update during a held touch drag"
        print("W31: actual held touch drag changes the displayed contract.")
        ctx.close()
        browser.close()

if __name__=="__main__":
    main()
