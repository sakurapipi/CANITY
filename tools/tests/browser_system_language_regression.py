"""Run the shipped WASM language resolver and observe the canvas/HTML state in fresh Edge contexts."""
import argparse
import json
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import ROOT, server, wait

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    args=parser.parse_args()
    cases=[
        (["zh-Hans-CN"],"zh-Hans-CN","zh"),
        (["zh-Hant-TW"],"zh-Hant-TW","zh"),
        (["fr-FR","zh-HK","en-US"],"fr-FR","zh"),
        (["en-GB","zh-CN"],"en-GB","en"),
        (["ja-JP"],"ja-JP","en"),
        ([],"zh-SG","zh"),
    ]
    with server(args.dist) as origin,sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        for languages,primary,expect in cases:
            ctx=browser.new_context(viewport={"width":800,"height":600},service_workers="block")
            ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"data:","blob:")) else r.abort())
            # These getters model browser preferences, without changing host language.
            ctx.add_init_script("Object.defineProperties(navigator,{languages:{get:()=>%s},language:{get:()=>%s}});" %
                                (json.dumps(languages),json.dumps(primary)))
            page=ctx.new_page()
            page.goto(origin,wait_until="domcontentloaded")
            wait(page,"window.__canityReady && Module._CanityProbeState()===0")
            zh=expect=="zh"
            wait(page,"Module._CanityWebLanguage()===%d && document.documentElement.lang===%s"%(int(zh),json.dumps(expect)))
            wait(page,"document.getElementById('saveSlotChoice').getAttribute('aria-label')%s'Save slot'"%("!==" if zh else "==="))
            ctx.close()
        browser.close()
    print("Web system language: %d/%d clean WASM + localized HTML sessions passed"%(len(cases),len(cases)))

if __name__=="__main__":
    main()
