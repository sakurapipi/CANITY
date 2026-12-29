"""Browser regression for CANITY's save selector and visible-frame focus loss.

Build the Web target, install Python Playwright and provide a Chromium-family
executable via --browser if needed. Only loopback HTTP and a disposable
browser context are used.
"""
import argparse
import functools
import http.server
import json
import os
from pathlib import Path
import threading

from playwright.sync_api import sync_playwright


class Handler(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def do_GET(self):
        if self.path != "/focus-host":
            return super().do_GET()
        body = (b'<button id="outside">Outside game</button>'
                b'<iframe src="/index.html" style="width:960px;height:540px"></iframe>')
        self.send_response(200)
        self.send_header("Content-Type", "text/html")
        self.end_headers()
        self.wfile.write(body)


def ready(page):
    frame = next(f for f in page.frames if f != page.main_frame)
    frame.wait_for_function("window.__canityReady && Module._CanityProbeState()===0")
    return frame


def snapshot(frame):
    return frame.evaluate("""() => ({
        slot: document.getElementById('saveSlotChoice').value, menu: Module._CanityProbeMenu(),
        state: Module._CanityProbeState(), focused: document.hasFocus(), hidden: document.hidden
    })""")


def press(page, key):
    page.keyboard.down(key)
    page.wait_for_timeout(130)
    page.keyboard.up(key)
    page.wait_for_timeout(200)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("dist", type=Path, nargs="?", default=Path(__file__).resolve().parents[1]/"dist")
    parser.add_argument("--browser", default=os.getenv("CANITY_TEST_BROWSER"))
    args = parser.parse_args()
    if not (args.dist/"index.wasm").is_file():
        parser.error("Build the Web target before running this test.")
    handler = functools.partial(Handler, directory=str(args.dist.resolve()))
    with http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler) as server:
        threading.Thread(target=server.serve_forever, daemon=True).start()
        base = f"http://127.0.0.1:{server.server_port}/"
        try:
            with sync_playwright() as pw:
                exe = args.browser
                if not exe:
                    edge = Path(os.getenv("ProgramFiles(x86)", ""))/"Microsoft/Edge/Application/msedge.exe"
                    if edge.is_file():
                        exe = str(edge)
                browser = pw.chromium.launch(executable_path=exe, headless=True,
                    args=["--disable-background-networking", "--disable-component-update"])
                context = browser.new_context(viewport={"width":1200,"height":700}, service_workers="block")
                context.route("**/*", lambda r: r.continue_() if r.request.url.startswith(base) else r.abort())
                page = context.new_page()
                page.goto(base+"focus-host")
                frame = ready(page)
                frame.locator("#saveToggle").click()
                frame.locator("#saveSlotChoice").wait_for(state="visible")
                frame.locator("#saveSlotChoice").focus()
                before = snapshot(frame)
                press(page, "ArrowDown")
                after = snapshot(frame)
                slot_ok = before["slot"]=="-1" and after["slot"]=="0" and after["menu"]==before["menu"]
                # The keyboard still drives normal play after leaving the picker.
                page.reload()
                frame = ready(page)
                frame.evaluate("window.focus()")
                press(page, "ArrowDown")
                press(page, "Enter")
                playing = snapshot(frame)
                if not playing["focused"] or playing["state"] != 1:
                    raise RuntimeError(f"Did not reach focused gameplay: {playing}")
                page.locator("#outside").click()
                page.wait_for_timeout(350)
                blurred = snapshot(frame)
                frame.evaluate("window.focus()")
                page.wait_for_timeout(250)
                returned = snapshot(frame)
                blur_ok = (not blurred["hidden"] and not blurred["focused"] and blurred["state"]==2
                           and returned["focused"] and returned["state"]==2)
                print(json.dumps({"picker_before":before, "picker_after":after, "playing":playing,
                     "blurred":blurred, "returned":returned, "picker_ok":slot_ok,"blur_ok":blur_ok}, indent=2))
                browser.close()
                return int(not (slot_ok and blur_ok))
        finally:
            server.shutdown()


if __name__ == "__main__":
    raise SystemExit(main())
