"""Inspect actual Web game fixture scenes imported from final native candidate.
The browser uses eight isolated contexts and the production Continue action.
Usage: python tools/run_fixture_visual_web.py --fixtures <native output/cpu> --dist <web/dist>
"""
from pathlib import Path
import argparse,base64,functools,hashlib,http.server,threading
from playwright.sync_api import sync_playwright

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--fixtures',type=Path,required=True)
    parser.add_argument('--dist',type=Path,default=Path('web/dist'))
    parser.add_argument('--output',type=Path,default=Path('work/fixture-web'))
    parser.add_argument('--chromium')
    args=parser.parse_args()
    src=args.fixtures.resolve();dist=args.dist.resolve();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    class Quiet(http.server.SimpleHTTPRequestHandler):
        def log_message(self,*args):pass
    server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(dist)))
    threading.Thread(target=server.serve_forever,daemon=True).start()
    tags=['anchor-1','anchor-2','anchor-4','anchor-8','panel-16-open','panel-16-closed','panel-32-open','panel-32-closed']
    receipt=['wasm '+hashlib.sha256((dist/'index.wasm').read_bytes()).hexdigest()]
    try:
        with sync_playwright() as p:
            options={'headless':True,'args':['--mute-audio']}
            if args.chromium:options['executable_path']=args.chromium
            browser=p.chromium.launch(**options)
            for tag in tags:
                ctx=browser.new_context(viewport={'width':1280,'height':720},locale='en-US')
                page=ctx.new_page();errors=[]
                page.on('pageerror',lambda e:errors.append(str(e)))
                page.goto('http://127.0.0.1:%d'%server.server_port)
                page.wait_for_function('window.__canityReady')
                payload=base64.b64encode((src/(tag+'.sav')).read_bytes()).decode()
                status=page.evaluate("s=>window.__canityImportBytes(Uint8Array.from(atob(s),c=>c.charCodeAt(0)))",payload)
                page.reload();page.wait_for_function('window.__canityReady')
                page.keyboard.press('Enter');page.wait_for_timeout(420)
                state=page.evaluate('Module._CanityProbeState()')
                page.screenshot(path=str(out/(tag+'.png')))
                receipt.append(f'{tag}: import {status!r}, play state {state}, errors {errors!r}')
                if state!=1 or errors:
                    raise RuntimeError(receipt[-1])
                ctx.close()
            browser.close()
    finally:
        server.shutdown();(out/'receipt.txt').write_text('\n'.join(receipt)+'\n','utf8')
    print('\n'.join(receipt))
if __name__=='__main__':main()
