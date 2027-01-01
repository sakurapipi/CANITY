"""Headless loopback regression for Web gameplay input and browser controls."""
import argparse
from functools import partial
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import json
import os
from threading import Thread

from playwright.sync_api import sync_playwright


class QuietHandler(SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass


def fresh(browser, base, touch=False, entry=""):
    ctx = browser.new_context(viewport={"width": 960, "height": 540}, is_mobile=touch,
                              has_touch=touch, service_workers="block")
    ctx.route("**/*", lambda route: route.continue_() if route.request.url.startswith(base)
              else route.abort())
    page = ctx.new_page()
    page.goto(base + entry + ("?touch=1" if touch else ""))
    page.wait_for_function("window.__canityReady && Module._CanityProbeState()===0", timeout=15000)
    page.wait_for_timeout(240)
    return ctx, page


def press(page, key):
    page.keyboard.down(key)
    page.wait_for_timeout(90)
    page.keyboard.up(key)
    page.wait_for_timeout(145)


def state(page):
    return page.evaluate("Module._CanityProbeState()")


def probe(page, field):
    return page.evaluate("(field)=>Module._CanityWebInputState(field)", field)


def resolve_binding(page, name):
    return page.evaluate("""name=>{
        const p=Module._malloc(name.length+1);
        try { Module.stringToUTF8(name,p,name.length+1);return Module._CanityActionVk(p); }
        finally { Module._free(p); }
    }""", name)


def open_movement_settings(page):
    for k in ("ArrowUp","ArrowUp","Enter","ArrowUp","ArrowUp","Enter"):
        press(page,k)
    assert state(page)==3, (state(page),page.evaluate("Module._CanityProbeMenu()"))
    for k in ("ArrowDown","Enter","Enter","Enter"):
        press(page,k)


def start_classic_p5(page):
    # Real outside risk panel is now mandatory. Do not inject a state or wallet.
    press(page, "Enter")  # Classic is the first fresh-account entry.
    assert state(page)==12, ("expected departure preview",state(page))
    press(page, "Enter")  # the default is zero principal; no approval has been pre-entered
    assert state(page)==1, ("expected a running Classic game",state(page))


def keyboard_html_focus(ctx, page):
    before = page.evaluate("document.activeElement.tagName")
    visited = []
    opened = False
    for _ in range(14):
        press(page, "Tab")
        after = page.evaluate("({tag:document.activeElement.tagName,id:document.activeElement.id})")
        visited.append(after["id"] or after["tag"])
        if after["id"]=="saveToggle":
            press(page,"Space")
            page.locator("#entry").wait_for(state="visible")
        if after["id"]=="fullscreenBtn":
            press(page,"Space")
            opened=page.evaluate("!!document.fullscreenElement")
            break
    still_menu=state(page)==0
    # An ordinary new page keeps game Tab (latched small map) distinct from toolbar navigation.
    game=ctx.new_page()
    game.goto(page.url)
    game.wait_for_function("window.__canityReady && Module._CanityProbeState()===0")
    game.wait_for_timeout(200)
    start_classic_p5(game)
    assert state(game)==1,state(game)
    game.keyboard.down("Tab")
    game.wait_for_timeout(150)
    held=probe(game,0)
    game.keyboard.up("Tab")
    game.wait_for_timeout(150)
    released=probe(game,0)
    press(game,"Tab")  # a second physical key edge closes the P6 minimap
    toggled_off=probe(game,0)
    game.locator("#fullscreenBtn").click()
    game.wait_for_function("!!document.fullscreenElement")
    captured_focus=game.evaluate("document.activeElement.id")
    press(game,"m")
    game_map=probe(game,0)
    return {"pass":"saveSlotChoice" in visited and opened and still_menu and held==1 and released==1 and toggled_off==0 and game_map==3,
            "before":before,"visited":visited,"opened":opened,"still_menu":still_menu,
            "game_tab":[held,released,toggled_off],"game_fullscreen_focus":captured_focus,"game_map":game_map}


def horizontal_wheel_zoom(ctx, page):
    for _ in range(3): press(page,"ArrowDown")
    press(page,"Enter")
    page.wait_for_function("Module._CanityProbeState()===5", timeout=5000)
    page.mouse.move(475,280)
    for _ in range(3):
        page.mouse.wheel(0,-120)
        page.wait_for_timeout(120)
    initial = probe(page,3)
    page.mouse.wheel(120,0)
    page.wait_for_timeout(180)
    horizontal = probe(page,3)
    page.mouse.wheel(0,-120)
    page.wait_for_timeout(180)
    vertical = probe(page,3)
    return {"pass": horizontal==initial and vertical>horizontal, "initial": initial,
            "horizontal": horizontal, "vertical": vertical}


def side_specific_modifiers(ctx, page):
    required = {"ShiftLeft":160, "ShiftRight":161, "ControlLeft":162,
                "ControlRight":163, "AltLeft":164, "AltRight":165}
    page.evaluate("""window.observed=[];window.addEventListener('keydown',
        e=>window.observed.push([e.code,e.location,e.keyCode]));""")
    seen = {}
    for name in required:
        page.keyboard.down(name)
        page.wait_for_timeout(150)
        seen[name] = page.evaluate("""({event:observed.at(-1),
            vk:[16,17,18,160,161,162,163,164,165].filter(x=>Module._keys[x])})""")
        page.keyboard.up(name)
        page.wait_for_timeout(100)
    page.keyboard.down("ShiftLeft")
    page.keyboard.down("ShiftRight")
    page.keyboard.up("ShiftLeft")
    page.wait_for_timeout(100)
    generic_held = page.evaluate("!!Module._keys[16]")
    page.keyboard.up("ShiftRight")
    generic_released = page.evaluate("!Module._keys[16]")
    open_movement_settings(page)
    press(page,"ControlRight")
    rebound = resolve_binding(page,"MOVE_FWD")
    return {"pass": all(v in seen[k]["vk"] for k,v in required.items())
                    and generic_held and generic_released and rebound==163,
            "seen": seen, "generic_held":generic_held, "generic_released":generic_released,
            "rebound":rebound}


def empty_export_visible(ctx, page):
    page.locator("#saveToggle").click()
    page.locator("#savExport").click()
    observation = page.evaluate("""() => {
        const boot=document.getElementById('boot'), el=document.getElementById('status');
        const status=[...document.querySelectorAll('[role=status],[role=alert]')]
            .find(x=>x.textContent.trim()&&Number(getComputedStyle(x).opacity)>0);
        return {message:el.textContent,opacity:getComputedStyle(boot).opacity,
                visibleStatus:status?.textContent||null};
    }""")
    return {"pass": bool(observation["visibleStatus"]) or float(observation["opacity"])>0,
            "observation": observation}


def drag_move(ctx,page):
    client=ctx.new_cdp_session(page)
    for kind,y in [("touchStart",360),("touchMove",295)]:
        client.send("Input.dispatchTouchEvent",{"type":kind,"touchPoints":[{"x":155,"y":y,"id":1}]})
    page.wait_for_timeout(150)
    return client


def touch_lift_stop(ctx, page):
    start_classic_p5(page)
    page.wait_for_function("Module._CanityProbeState()===1",timeout=5000)
    client = drag_move(ctx,page)
    active = page.evaluate("Module._CanityProbeGameKey(87)&1")
    page.evaluate("""window.lift=null;
        document.getElementById('movezone').addEventListener('touchend',
        ()=>window.lift={t:performance.now(),js:Module._keys[87],updates:Module._CanityProbeUpdates()});
    """)
    client.send("Input.dispatchTouchEvent",{"type":"touchEnd","touchPoints":[]})
    page.wait_for_function("window.lift && Module._CanityProbeUpdates()>window.lift.updates",timeout=1200)
    observation = page.evaluate("({lift,elapsed:performance.now()-lift.t,afterStep:Module._CanityProbeGameKey(87)&1})")
    return {"pass":active==1 and observation["lift"]["js"]==0 and observation["afterStep"]==0,
            "active":active, "observation":observation}


def touch_forward_binding(ctx, page):
    open_movement_settings(page)
    press(page,"y")
    forward = resolve_binding(page,"MOVE_FWD")
    assert forward==89, forward
    for _ in range(3):
        press(page,"Escape")
    press(page,"b")
    page.wait_for_function("Module._CanityProbeState()===1",timeout=5000)
    client = drag_move(ctx,page)
    sample = page.evaluate("({old:Module._CanityProbeGameKey(87)&1,bound:Module._CanityProbeGameKey(89)&1})")
    client.send("Input.dispatchTouchEvent",{"type":"touchEnd","touchPoints":[]})
    return {"pass":sample["bound"]==1 and sample["old"]==0,"bound":forward,"sample":sample}


def live_save_export(ctx, page):
    start_classic_p5(page)
    assert state(page) == 1, "classic run started"
    press(page, "Escape")
    assert state(page) == 2, "game paused"
    press(page, "ArrowUp")
    press(page, "Enter")
    assert state(page) == 0, "saved run and returned to the title"

    storage = page.evaluate("""() => {
        const stored = localStorage.getItem('canity-connection:canity0.sav');
        const exported = window.__canityExportBytes();
        return {
            can_export: !!stored && !!exported &&
                btoa(String.fromCharCode(...exported)) === stored,
            preview_key: localStorage.getItem('canity-connection:canity-p20-0.sav')
        };
    }""")
    assert storage["can_export"], "the exported bytes must be the active production save"
    assert storage["preview_key"] is None, "standard Web saves must not use preview storage"
    page.reload()
    page.wait_for_function("window.__canityReady && Module._CanityProbeState()===0")
    press(page, "Enter")
    assert state(page) == 1, "the saved run can continue after the page is reloaded"
    return {"pass": True}


def practice_function_keys(ctx, page):
    press(page, "b")
    page.wait_for_function("Module._CanityWebInputState(7)===-1")
    press(page, "F9")
    page.wait_for_function("Module._CanityWebInputState(7)===0")
    role = probe(page, 8)
    # Simulate a standards-based DOM event where legacy keyCode is absent:
    # preventDefault must win over browser menu-focus behavior.
    blocked = page.evaluate("""() => {
        const event = new KeyboardEvent("keydown", {key:"F10",code:"F10",bubbles:true,cancelable:true});
        document.getElementById("canvas").dispatchEvent(event);
        return event.defaultPrevented;
    }""")
    page.wait_for_function("(Module._CanityWebInputState(8))===%d" % ((role+1)%4))
    page.evaluate("""() => document.getElementById("canvas").dispatchEvent(
        new KeyboardEvent("keyup",{key:"F10",code:"F10",bubbles:true,cancelable:true}))""")
    tier = probe(page, 9)
    press(page, "F6")
    press(page, "F7")
    pause = probe(page, 10)
    press(page, "F7")
    assert blocked and probe(page, 9)==(tier+1)%4 and pause==1 and probe(page, 10)==0
    for d in range(1,14):
        press(page, "F9")
        assert probe(page,7)==d
    press(page, "F9")
    assert probe(page,7)==0
    return {"pass": True, "drills": 14, "role_switch": True, "browser_default_prevented": blocked}


def touch_preview_drills(ctx, page):
    # Exercise the shipped touch shell, not a direct host call. The actual game
    # index must remain unchanged after reset, then advance after the next tap.
    press(page,"b")
    page.wait_for_function("Module._CanityWebInputState(7)===-1")
    for d in range(11):
        press(page,"F9")
        assert probe(page,7)==d
    for d in (11,12,13):
        page.locator("#practiceNext").tap(timeout=5000)
        page.wait_for_function(f"Module._CanityWebInputState(7)==={d}", timeout=2500)
        page.locator("#practiceReset").tap(timeout=5000)
        page.wait_for_timeout(100)
        assert probe(page,7)==d
    page.locator("#practiceNext").tap(timeout=5000)
    page.wait_for_function("Module._CanityWebInputState(7)===0", timeout=2500)
    return {"pass":True,"touch_drills":[11,12,13],"reset_preserves_selected_drill":True,
            "wraps_to_first":True}


CASES=(practice_function_keys,touch_preview_drills, keyboard_html_focus,horizontal_wheel_zoom,side_specific_modifiers,
       empty_export_visible,live_save_export,touch_lift_stop,touch_forward_binding)


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("dist", type=Path)
    ap.add_argument("--only", action="append")
    executable=Path(os.getenv("ProgramFiles(x86)", "C:/Program Files (x86)"))/"Microsoft/Edge/Application/msedge.exe"
    ap.add_argument("--browser", default=os.getenv("CANITY_TEST_BROWSER") or (str(executable) if executable.is_file() else None))
    args=ap.parse_args()
    entry = "" if (args.dist/"index.wasm").is_file() else "standalone.html"
    assert not entry or (args.dist/entry).is_file(), "Build the Web target before running this test."
    handler=partial(QuietHandler,directory=str(args.dist.resolve()))
    with ThreadingHTTPServer(("127.0.0.1",0),handler) as server:
        Thread(target=server.serve_forever,daemon=True).start()
        base=f"http://127.0.0.1:{server.server_port}/"
        failed=False
        try:
            with sync_playwright() as pw:
                browser=pw.chromium.launch(executable_path=args.browser,headless=True,
                        args=["--disable-background-networking","--disable-component-update"])
                for case in CASES:
                    if args.only and case.__name__ not in args.only:
                        continue
                    ctx,page=fresh(browser,base,case.__name__.startswith("touch_"),entry)
                    try:
                        result=case(ctx,page)
                    except Exception as exc:
                        result={"pass":False,"error":str(exc)}
                    finally:
                        ctx.close()
                    failed |= not result["pass"]
                    print(case.__name__,json.dumps(result,ensure_ascii=False),flush=True)
                browser.close()
        finally:
            server.shutdown()
    return int(failed)


if __name__=="__main__":
    raise SystemExit(main())
