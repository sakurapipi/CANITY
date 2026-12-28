"""Local regression checks for Web UI and browser platform behavior."""
import argparse
import re
from pathlib import Path
from playwright.sync_api import expect, sync_playwright
from browser_hybrid_input_regression import ROOT, drag, server, wait
from browser_menu_chrome_regression import fresh

def narrow_touch(browser,origin):
    ctx,p=fresh(browser,origin,touch=True,width=667,height=320)
    save=p.locator("#saveToggle")
    save.tap()
    p.locator("#entry").wait_for(state="visible")
    assert save.evaluate("""e=>{const r=e.getBoundingClientRect();return document.elementFromPoint(r.x+r.width/2,r.y+r.height/2)===e;}""")
    save.tap()
    p.locator("#entry").wait_for(state="hidden")
    print("W04: narrow touch save drawer opens and closes from same control.")
    ctx.close()

def startup(browser,origin):
    ctx,p=fresh(browser,origin,width=800,height=600)
    p.locator("#menuNav").wait_for(state="hidden")
    expect(p.locator("#accessibleMenu")).to_contain_text(re.compile(r"Selected:|已选"))
    p.locator("#savFile").set_input_files({"name":"not-a-save.sav","mimeType":"application/octet-stream","buffer":b"This is not a save file."})
    expect(p.get_by_role("status").filter(has_text="Invalid save")).to_be_visible()
    assert p.locator("#savFile").evaluate("e=>e.value")== ""
    assert p.locator("#entry a.primary").get_attribute("target")=="_blank"
    p.mouse.click(399,95)  # unlock audio above the first menu row
    wait(p,"Module._musicBus?.scene===1 && Module._musicBus?.buffers[1]?.duration>16")
    assert p.evaluate("Module._CanityProbeState()===0 && Module._musicBus.source.buffer===Module._musicBus.buffers[1]")
    print("W01/W05/W06/W09/W32/W39: accessible validation, no desktop nav overlap, actual menu track, selected-option live text, picker reset, and separate Windows download tab.")
    ctx.close()

def fullscreen_denied(browser,origin):
    ctx=browser.new_context(viewport={"width":1040,"height":640},service_workers="block")
    p=ctx.new_page()
    p.route(origin+"qa-frame",lambda r:r.fulfill(status=200,content_type="text/html",
        headers={"Permissions-Policy":"fullscreen=()"},
        body='<iframe title="Game" src="/index.html" style="width:1000px;height:600px"></iframe>'))
    p.goto(origin+"qa-frame")
    f=p.frame_locator("iframe")
    button=f.locator("#fullscreenBtn")
    expect(button).to_have_text(re.compile("进入全屏|Enter fullscreen"))
    button.click()
    expect(button).to_have_text(re.compile("全屏不可用|Fullscreen unavailable"))
    p.wait_for_timeout(500)
    expect(button).to_have_text(re.compile("全屏不可用|Fullscreen unavailable"))
    assert button.get_attribute("aria-pressed")=="false"
    print("W13: iframe policy denial remains visible instead of reverting to Enter fullscreen.")
    ctx.close()

def touch_pose(browser,origin):
    ctx,p=fresh(browser,origin,touch=True)
    drag(p,ctx.new_cdp_session(p),850,160,480,300)
    assert p.evaluate("Module._CanityProbeState()===0")
    p.touchscreen.tap(234,269)
    wait(p,"Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)")
    p.locator("#saveToggle").wait_for(state="hidden")
    p.locator("#entry").wait_for(state="hidden")
    p.set_viewport_size({"width":375,"height":667})
    p.locator("#rotate").wait_for(state="visible")
    wait(p,"Module._CanityProbeState()===2")
    p.wait_for_timeout(800)
    assert p.evaluate("Module._CanityProbeState()===2")
    p.mouse.click(40,200)
    p.locator("#rotate").wait_for(state="hidden")
    print("W12/W14/W24/W55: no swipe-to-start, no live save overlay, portrait automatically pauses, mouse removes touch-only cover.")
    ctx.close()

def audio_reconnect(browser,origin):
    ctx,p=fresh(browser,origin)
    ctx.set_offline(True)
    p.mouse.click(234,269)
    wait(p,"Module._CanityProbeState()===1")
    wait(p,"Module._musicBus?.scene===1 && Module._musicBus?.source?.buffer?.duration===16")
    ctx.set_offline(False)
    wait(p,"Module._musicBus?.source?.buffer?.duration>16 && Module._musicBus?.buffers[1]?.duration>16")
    assert p.evaluate("Module._CanityProbeState()===1")
    print("W25: real exploration audio returns online without pausing.")
    ctx.close()

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    args=cli.parse_args()
    with server(args.dist) as origin,sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        for test in (narrow_touch,startup,fullscreen_denied,touch_pose,audio_reconnect):
            test(browser,origin)
        browser.close()

if __name__=="__main__":
    main()
