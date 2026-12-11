"""Local fresh-context Edge regression for the web repair lane."""
import argparse
from contextlib import contextmanager
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from threading import Thread
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[2]
PROBE = """()=>({state:Module._CanityProbeState(), touch:!!Module._usingTouch,
yaw:[Module._CanityProbeDir(0),Module._CanityProbeDir(1)],
flags:Module._CanityUiFlags(), map:Module._CanityWebInputState(0)})"""

class Handler(SimpleHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def copyfile(self, source, outputfile):
        try:
            super().copyfile(source, outputfile)
        except (BrokenPipeError, ConnectionResetError):
            pass

@contextmanager
def server(directory):
    srv = ThreadingHTTPServer(("127.0.0.1", 0), partial(Handler, directory=str(directory)))
    Thread(target=srv.serve_forever, daemon=True).start()
    try:
        yield f"http://127.0.0.1:{srv.server_port}/"
    finally:
        srv.shutdown()
        srv.server_close()

def wait(page, condition):
    page.wait_for_function(condition, timeout=12000)

def drag(page, cdp, x, y, end_x, end_y):
    cdp.send("Input.dispatchTouchEvent", {"type":"touchStart","touchPoints":[{"x":x,"y":y,"id":1}]})
    page.wait_for_timeout(70)
    cdp.send("Input.dispatchTouchEvent", {"type":"touchMove","touchPoints":[{"x":end_x,"y":end_y,"id":1}]})
    page.wait_for_timeout(180)
    cdp.send("Input.dispatchTouchEvent", {"type":"touchEnd","touchPoints":[]})
    page.wait_for_timeout(120)

def main():
    args=argparse.ArgumentParser()
    args.add_argument("--dist",type=Path,default=ROOT/"web"/"dist")
    args.add_argument("--baseline",action="store_true",help="Expect the 2.5.2 snapshot's W38 failure")
    args=args.parse_args()
    with server(args.dist) as origin, sync_playwright() as pw:
        browser=pw.chromium.launch(channel="msedge",headless=True,args=["--disable-background-networking","--disable-sync"])
        ctx=browser.new_context(viewport={"width":960,"height":540},has_touch=True,is_mobile=True,service_workers="block")
        ctx.route("**/*",lambda r:r.continue_() if r.request.url.startswith((origin,"blob:","data:")) else r.abort())
        page=ctx.new_page()
        page.goto(origin,wait_until="domcontentloaded")
        wait(page,"window.__canityReady && Module._CanityProbeState()===0")
        page.wait_for_timeout(300)
        page.touchscreen.tap(234,290)
        wait(page,"Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)")
        wait(page, "document.elementFromPoint(650,231).id === 'look'")
        before=page.evaluate(PROBE)
        assert before["touch"], before
        page.mouse.move(522,231)
        page.mouse.move(674,231,steps=8)
        page.wait_for_timeout(240)
        mouse_first=page.evaluate(PROBE)
        if args.baseline:
            assert mouse_first["touch"] and mouse_first["yaw"]==before["yaw"], (before,mouse_first)
            page.mouse.click(674,231)
            wait(page,"!Module._usingTouch")
        else:
            assert not mouse_first["touch"] and mouse_first["yaw"]!=before["yaw"], (before,mouse_first)
        before_swipe=page.evaluate(PROBE)
        drag(page,ctx.new_cdp_session(page),625,244,777,244)
        touch_first=page.evaluate(PROBE)
        assert touch_first["touch"], touch_first
        assert (touch_first["yaw"]==before_swipe["yaw"])==args.baseline, (before_swipe,touch_first)
        print("W38", "reproduced" if args.baseline else "passed", before,mouse_first,before_swipe,touch_first)

        # Existing user repair: keyboard-activated close must work, without
        # following the pointer-only press path or changing the map's direction.
        page.locator("#canvas").focus()
        page.keyboard.press("m")
        wait(page,"Module._CanityWebInputState(0)===3")
        yaw=page.evaluate(PROBE)["yaw"]
        page.locator("#mapClose").wait_for(state="visible")
        page.locator("#mapClose").focus()
        page.keyboard.press("Enter")
        wait(page,"Module._CanityWebInputState(0)===0")
        assert page.evaluate(PROBE)["yaw"]==yaw
        print("W02 keyboard map close: passes on this build.")
        ctx.close()
        browser.close()

if __name__=="__main__":
    main()
