import argparse,base64,functools,hashlib,http.server,threading,re
from pathlib import Path
from playwright.sync_api import sync_playwright
from PIL import Image,ImageChops,ImageStat
p=argparse.ArgumentParser(description="Replay isolated, native-generated dense fixtures and archive profile in the exact browser WASM.")
p.add_argument('--dist',type=Path,required=True,help='Read-only built web/dist directory')
p.add_argument('--out',type=Path,required=True,help='Same evidence root as run_completion_rooms.py')
p.add_argument('--browser',default='chromium',help='Playwright channel chrome/msedge/chromium or executable path')
p.add_argument('--sha',required=True,help='Exact source SHA used by native fixture exporter')
p.add_argument('--wasm',required=True,help='Expected exact WASM SHA-256')
p.add_argument('--mode',choices=['dense','archive','both'],default='both')
a=p.parse_args()
root=a.out.resolve()/a.sha[:12]
browser_name=re.sub(r'[^a-zA-Z0-9_-]+','-',Path(a.browser).stem)
out=root/('web-'+browser_name)
out.mkdir(parents=True,exist_ok=True)
dist=a.dist.resolve()
actual=hashlib.sha256((dist/'index.wasm').read_bytes()).hexdigest()
assert actual==a.wasm,(actual,a.wasm)
class Quiet(http.server.SimpleHTTPRequestHandler):
 def log_message(self,*args):pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(dist)));threading.Thread(target=server.serve_forever,daemon=True).start();rows=['source '+a.sha+' wasm '+actual];errors=0
url='http://127.0.0.1:%d'%server.server_port

def setup(browser,zh,save):
 ctx=browser.new_context(viewport={'width':1280,'height':720},locale='zh-CN' if zh else 'en-US');pg=ctx.new_page();issues=[];pg.on('pageerror',lambda e:issues.append(str(e)));pg.goto(url);pg.wait_for_function('window.__canityReady');status=pg.evaluate('s=>window.__canityImportBytes(Uint8Array.from(atob(s),c=>c.charCodeAt(0)))',base64.b64encode(save.read_bytes()).decode());pg.reload();pg.wait_for_function('window.__canityReady');pg.wait_for_timeout(150);return ctx,pg,issues,status

def state(pg):return pg.evaluate('Module._CanityProbeState()')
def report(row,ok):
 global errors
 rows.append(row);print(row,flush=True);errors+=not ok

def menu_go(pg,english,chinese):
 # Continue and Endless vary by profile. Select the actual announced action.
 pg.wait_for_function("labels=>labels.some(t=>document.getElementById('accessibleMenu').textContent.includes(t))",arg=[english,chinese],timeout=5000)
 labels=pg.locator('#accessibleMenu').text_content().split('. ')
 target=next(i for i,s in enumerate(labels) if english in s or chinese in s)
 for _ in range(len(labels)):
  if pg.evaluate('Module._CanityProbeMenu()')==target:return True
  pg.keyboard.press('ArrowDown');pg.wait_for_timeout(55)
 return False

try:
 with sync_playwright() as pw:
  launch={'headless':True,'args':['--mute-audio']}
  if a.browser in ('chrome','msedge'): launch['channel']=a.browser
  elif a.browser!='chromium': launch['executable_path']=str(Path(a.browser).resolve())
  b=pw.chromium.launch(**launch)
  if a.mode!='archive':
   d=root/'dense-0';allcases=sorted(d.glob('material*-kind*.sav'));report(f'Native exported dense genuine cases={len(allcases)}',len(allcases)==21)
   for f in allcases:
    ctx,pg,issues,st=setup(b,1,f);pg.keyboard.press('Enter');pg.wait_for_timeout(350);s=state(pg);pg.screenshot(path=str(out/(f.stem+'.png')));report(f'{f.stem} import={st} play={s} JS errors={issues}',st==0 and s==1 and not issues);ctx.close()
  if a.mode!='dense':
   for zh in (1,0):
    d=root/f'archive-{zh}-0';save=d/'archive-profile.sav';log=(d/'receipt.txt').read_text('utf8',errors='replace');m=re.search(r'preview rectangle=(\d+),(\d+),(\d+),(\d+)',log);assert m,log[-1000:];rect=tuple(map(int,m.groups()));cx=(rect[0]+rect[2])//2;cy=(rect[1]+rect[3])//2
    ctx,pg,issues,st=setup(b,zh,save);pg.screenshot(path=str(out/f'archive-{zh}-menu.png'))
    found=menu_go(pg,'Modes & Extras','更多模式与资料');pg.keyboard.press('Enter');pg.wait_for_timeout(180);found=found and menu_go(pg,'Containment Archive','收容档案');pg.keyboard.press('Enter');pg.wait_for_timeout(400);s=state(pg);report(f'ARCHIVE zh={zh} menu found={found} state={s} import={st}',found and s==9 and st==0)
    if s!=9:ctx.close();continue
    pg.keyboard.press('1');pg.wait_for_timeout(120);before=out/f'archive-{zh}-I.png';pg.screenshot(path=str(before));pg.mouse.move(cx,cy);pg.mouse.down();pg.mouse.move(cx+100,cy,steps=5);pg.mouse.up();pg.wait_for_timeout(120);rot=out/f'archive-{zh}-I-rotated.png';pg.screenshot(path=str(rot));delta=ImageStat.Stat(ImageChops.difference(Image.open(before).convert('RGB').crop(rect),Image.open(rot).convert('RGB').crop(rect))).mean
    pg.mouse.move(cx,cy);pg.mouse.wheel(0,-120);pg.wait_for_timeout(140);pg.screenshot(path=str(out/f'archive-{zh}-I-zoom.png'))
    pg.keyboard.press('3');pg.wait_for_timeout(180);pg.screenshot(path=str(out/f'archive-{zh}-III.png'));pg.keyboard.press('4');pg.wait_for_timeout(150);pg.screenshot(path=str(out/f'archive-{zh}-IV-refused.png'))
    pg.keyboard.press('p');pg.wait_for_timeout(100);voice=pg.evaluate('!!Module._archivePreviewOut');pg.keyboard.press('Escape');pg.wait_for_timeout(120);stopped=pg.evaluate('!Module._archivePreviewOut');report(f'ARCHIVE zh={zh} rotation crop abs difference={delta} preview node={voice} stopped={stopped} JS errors={issues}',max(delta)>.15 and voice and stopped and not issues);ctx.close()
  b.close()
finally:
 server.shutdown();(out/'receipt.txt').write_text('\n'.join(rows)+'\n','utf8')
raise SystemExit(bool(errors))
