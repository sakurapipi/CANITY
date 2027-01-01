"""A real browser: cold web launch, play, save, export, reload Continue.
Serve only loopback from a fresh context; seed a retail key sentinel and prove
it survives. The supplied standalone HTML also runs entirely offline."""
from pathlib import Path
import argparse,sys,json,re
from functools import partial
from http.server import SimpleHTTPRequestHandler,ThreadingHTTPServer
from threading import Thread
from playwright.sync_api import sync_playwright
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'web'/'tests'))
from test_web_input import live_save_export
class Quiet(SimpleHTTPRequestHandler):
    def log_message(self,*args):pass
a=argparse.ArgumentParser();a.add_argument('html',type=Path);a.add_argument('--browser');a.add_argument('--offline-file',action='store_true');args=a.parse_args()
p=args.html.resolve()
assert p.is_file()
with ThreadingHTTPServer(('127.0.0.1',0),partial(Quiet,directory=str(p.parent))) as server:
    Thread(target=server.serve_forever,daemon=True).start()
    with sync_playwright() as pl:
        b=pl.chromium.launch(headless=True,executable_path=args.browser,args=['--disable-background-networking','--disable-component-update'])
        ctx=b.new_context(viewport={'width':1280,'height':720})
        pg=ctx.new_page();errors=[];pg.on('pageerror',lambda e:errors.append(str(e)))
        pg.add_init_script("""for(const [k,v] of [['canity:canity0.sav','retail-unmodified'],['canity-p4:canity0.sav','previous-unmodified']])if(localStorage.getItem(k)===null)localStorage.setItem(k,v)""")
        header=(ROOT/'include/common.h').read_text(encoding='utf8')
        preview=re.search(r'^#define CANITY_DISPLAY_VERSION "2\.6 Preview ([1-9]\d*)(?: Final)?"',header,re.M)[1]
        if int(preview)>=6:
            pg.add_init_script("if(localStorage.getItem('canity-p5:canity0.sav')===null)localStorage.setItem('canity-p5:canity0.sav','p5-kept')")
        if args.offline_file:ctx.set_offline(True)
        pg.goto(p.as_uri() if args.offline_file else 'http://127.0.0.1:%s/%s'%(server.server_port,p.name))
        pg.wait_for_function('window.__canityReady && Module._CanityProbeState()===0',timeout=45000)
        header=(ROOT/'include/common.h').read_text(encoding='utf8')
        preview=re.search(r'^#define CANITY_DISPLAY_VERSION "2\.6 Preview ([1-9]\d*)(?: Final)?"',header,re.M)[1]
        assert f'2.6 Preview {preview}' in pg.title()
        exe=f'CANITY_2.6_Preview_{preview}.exe'
        assert pg.locator(f'a[download="{exe}"]').get_attribute('href')=='./'+exe
        out=live_save_export(ctx,pg)
        result=pg.evaluate("""key => ({retail:localStorage.getItem('canity:canity0.sav'),previous:localStorage.getItem('canity-p4:canity0.sav'),current:localStorage.getItem(key)?.length})""",
                           f'canity-p{preview}:canity0.sav')
        if int(preview)>=6:assert pg.evaluate("localStorage.getItem('canity-p5:canity0.sav')")== 'p5-kept'
        assert result['retail']=='retail-unmodified' and result['previous']=='previous-unmodified' and result['current'] and not errors and out['pass'],(result,out,errors)
        print(json.dumps({'file':p.name,'offline_file':args.offline_file,'play_save_export_continue':out,'namespace':result,'runtime_errors':errors},ensure_ascii=True))
        b.close()
    server.shutdown()
