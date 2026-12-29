"""W08/W11/W23/W46 fresh Edge regression, with ordinary UI actions only."""
import argparse
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import ROOT, server, wait

def press(page,key):
    page.keyboard.press(key,delay=110)
    page.wait_for_timeout(180)

def fresh(browser, origin, touch=False,width=960,height=540,locale="en-US"):
    ctx=browser.new_context(locale=locale,viewport={"width":width,"height":height},has_touch=touch,is_mobile=touch,service_workers="block")
    ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
    page=ctx.new_page()
    page.goto(origin,wait_until="domcontentloaded")
    wait(page,"window.__canityReady && Module._CanityProbeState()===0")
    page.wait_for_timeout(390)
    return ctx,page

def desktop_save_controls(browser, origin, baseline):
    ctx,p=fresh(browser,origin)
    if not baseline:
        p.locator("#saveToggle").click()
        p.locator("#entry").wait_for(state="visible")
        p.locator("#saveToggle").click()
        p.locator("#entry").wait_for(state="hidden")
    press(p,"4")
    wait(p,"Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)")
    wait(p,"!document.body.classList.contains('saveMenu')")
    if baseline:
        p.locator("#saveSlotChoice").click()
        press(p,"Escape")
        press(p,"Escape")
        assert p.evaluate("Module._CanityProbeState()===1 && document.activeElement.id==='saveSlotChoice'")
    else:
        p.locator("#entry").wait_for(state="hidden")
        p.locator("#saveToggle").wait_for(state="hidden")
        press(p,"Escape")
        p.locator("#saveToggle").click()
        p.locator("#entry").wait_for(state="visible")
        assert p.evaluate("Module._CanityProbeState()===2")
    print("W23", "reproduced trapped focus in active run" if baseline else "active run clean, Esc pauses and restores save tools")
    ctx.close()

def visible_tree(browser, origin, baseline):
    ctx,p=fresh(browser,origin,width=1040,height=640)
    for k in ('5',):
        press(p,k)
    wait(p,"(Module._CanityUiFlags()&8) && document.body.classList.contains('treeTouch')")
    nav=p.locator("#menuNav")
    assert nav.is_visible()==baseline
    p.mouse.move(610,345)
    p.mouse.down()
    p.mouse.move(780,365,steps=12)
    wait(p,"Module._CanityWebInputState(5)===1")
    p.mouse.up()
    wait(p,"Module._CanityWebInputState(5)===0")
    print("W11 desktop mouse pan: passed retained input behavior")
    ctx.close()

    ctx,p=fresh(browser,origin,touch=True,width=1040,height=640)
    for k in ('5',):
        press(p,k)
    wait(p,"(Module._CanityUiFlags()&8) && document.body.classList.contains('treeTouch')")
    if not baseline:
        assert p.evaluate("document.body.classList.contains('touchControls')")
        after=p.locator("#menuNav")
        bounds=after.bounding_box()
        canvas=p.locator("#canvas").bounding_box()
        assert bounds["y"]>=canvas["y"]+canvas["height"]-1,(bounds,canvas)
        assert bounds["x"]>=0 and bounds["x"]+bounds["width"]<=1040 and bounds["y"]+bounds["height"]<=640,bounds
        assert after.evaluate("e=>[...e.children].every(b=>b.getBoundingClientRect().width>=44 && b.scrollWidth<=b.clientWidth)")
    print("W46", "desktop overlay reproduced" if baseline else "desktop overlay absent, touch rail below canvas")
    ctx.close()

def language(browser, origin, baseline):
    ctx,p=fresh(browser,origin,width=1000,height=640,locale="zh-CN")
    for k in ('7','ArrowUp','ArrowUp','Enter','ArrowDown','ArrowDown','Enter',*('ArrowDown',)*5,'Enter','ArrowDown','Enter'):
        press(p,k)
    wait(p,"document.documentElement.lang==='en'")
    press(p,"Escape")
    press(p,"Escape")
    if not baseline:p.locator("#saveToggle").click()
    p.locator("#entry").wait_for(state="visible")
    slot=p.locator("#saveSlotChoice")
    assert p.locator("#savExport").text_content()=="Export save"
    if baseline:
        assert slot.get_attribute("aria-label")!="Save slot"
        assert p.locator("#touchSearch").get_attribute("placeholder")!="Search skills"
    else:
        assert slot.get_attribute("aria-label")=="Save slot"
        assert slot.locator("option").all_text_contents()==["Current slot","Slot 0","Slot 1","Slot 2"]
        assert p.locator("#touchSearch").get_attribute("placeholder")=="Search skills"
        assert p.locator("#menuNav").get_attribute("aria-label")=="Menu navigation"
    print("W08", "residual language mismatch reproduced" if baseline else "English options, control labels, and search placeholder synchronized")
    ctx.close()

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    cli.add_argument("--baseline",action="store_true")
    args=cli.parse_args()
    with server(args.dist) as origin, sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        for test in (desktop_save_controls, visible_tree, language):
            test(browser,origin,args.baseline)
        browser.close()

if __name__=="__main__":
    main()
