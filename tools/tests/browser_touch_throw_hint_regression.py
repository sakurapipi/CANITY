"""Capture the real touch-only first-throw hint on a fresh training run."""
import argparse
from pathlib import Path
from playwright.sync_api import sync_playwright

from browser_hybrid_input_regression import ROOT, server, wait
from browser_menu_chrome_regression import press

def tap(page, selector):
    page.locator(selector).tap()
    page.wait_for_timeout(160)

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    cli.add_argument("--entry",default="index.html")
    cli.add_argument("--evidence",type=Path,required=True)
    args=cli.parse_args()
    args.evidence.mkdir(parents=True,exist_ok=True)
    with server(args.dist) as origin,sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        ctx=browser.new_context(locale="zh-CN",viewport={"width":960,"height":540},has_touch=True,is_mobile=True,service_workers="block")
        ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
        p=ctx.new_page();p.goto(origin+args.entry,wait_until="domcontentloaded")
        wait(p,"window.__canityReady && Module._CanityProbeState()===0")
        for k in ('7','ArrowUp','ArrowUp','Enter','ArrowDown','ArrowDown','Enter',*('ArrowDown',)*5,'Enter','ArrowDown','Enter','Escape','Escape'):
            press(p,k)
        wait(p,"document.documentElement.lang==='en'")
        p.reload(wait_until="domcontentloaded")
        wait(p,"window.__canityReady && Module._CanityProbeState()===0 && document.documentElement.lang==='en'")
        p.locator("#boot").wait_for(state="hidden")
        press(p,"4")
        wait(p,"Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)")
        tap(p,'[data-vk="74"]')
        wait(p,"!(Module._CanityUiFlags()&1)")
        wait(p,"(Module._CanityUiFlags()&512) && document.body.classList.contains('packOpen')")
        assert p.locator("#menuNav").is_hidden(), "menu covers the equip strip"
        p.screenshot(path=str(args.evidence/"inventory-before.png"))
        p.touchscreen.tap(150,180)
        p.wait_for_timeout(110)
        p.touchscreen.tap(480,510)  # previously overlapped by navigation
        p.wait_for_timeout(210)
        p.screenshot(path=str(args.evidence/"equipped.png"))
        wait(p,"Module._CanityUiFlags()&1")
        throw=p.locator('[data-act="THROW"]')
        box=throw.bounding_box()
        assert box, "Touch throw is not visible"
        pt={"x":box["x"]+box["width"]/2,"y":box["y"]+box["height"]/2,"id":1}
        cd=ctx.new_cdp_session(p)
        cd.send("Input.dispatchTouchEvent",{"type":"touchStart","touchPoints":[pt]})
        p.wait_for_timeout(700)
        cd.send("Input.dispatchTouchEvent",{"type":"touchEnd","touchPoints":[]})
        p.wait_for_timeout(260)
        p.screenshot(path=str(args.evidence/"hint-after-throw.png"))
        tap(p,'[data-vk="74"]')
        p.screenshot(path=str(args.evidence/"inventory-after.png"))
        print("Inspect first-throw hint and Sling inventory before/after at",args.evidence)
        ctx.close();browser.close()

if __name__=="__main__":
    main()
