"""Headless W07/W10 regression using ordinary game settings navigation."""
import argparse
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import ROOT, server, wait

def key(page, key_name):
    page.keyboard.press(key_name,delay=130)
    page.wait_for_timeout(200)

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    args=cli.parse_args()
    with server(args.dist) as origin, sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        ctx=browser.new_context(viewport={"width":1000,"height":600},service_workers="block")
        ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
        page=ctx.new_page()
        page.goto(origin,wait_until="domcontentloaded")
        wait(page,"window.__canityReady && Module._CanityProbeState()===0")
        for k in ('3','7','ArrowUp','ArrowUp','Enter','Enter','ArrowDown','Enter','ArrowDown','Enter'):
            key(page,k)
        page.evaluate("""()=>{const raw=Module.ctx2d.putImageData.bind(Module.ctx2d);
          let n=0; Module.ctx2d.putImageData=(...a)=>{++n;return raw(...a);};window.qaRendered=()=>n;}""")
        timing=page.evaluate("""()=>new Promise(r=>{let n=qaRendered(),t=performance.now();setTimeout(()=>r([qaRendered()-n,performance.now()-t]),2200)})""")
        fps=timing[0]/timing[1]*1000
        assert 23<=fps<=34, (timing,fps)
        print("W10: 30 FPS setting rendered", round(fps,2), "frames per second")
        # Web intentionally omits the desktop-only Resolution setting.
        # The display menu uses the browser permission-approved fullscreen.
        button=page.locator("#fullscreenBtn")
        button.click()
        wait(page,"document.fullscreenElement!==null")
        assert button.get_attribute("aria-pressed")=="true"
        button.click()
        wait(page,"document.fullscreenElement===null")
        assert button.get_attribute("aria-pressed")=="false"
        print("W07: real fullscreen toggles and stays synchronized.")
        ctx.close()
        browser.close()

if __name__=="__main__":
    main()
