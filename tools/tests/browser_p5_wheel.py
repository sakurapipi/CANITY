"""Real browser/WASM input. A clean temporary browser context imports a real isolated native save.
No gameplay writes through diagnostics. Local assets only. No production profile is read/written.
Example: python tools/tests/browser_p5_wheel.py --dist web/dist --save SIGNED.sav --out work/proof --channel msedge
"""
import argparse,base64,hashlib,json,time
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import server
p=argparse.ArgumentParser();p.add_argument('--dist',type=Path,required=True);p.add_argument('--save',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--channel',choices=('msedge','chrome'),default='msedge');p.add_argument('--lang',default='en-US');p.add_argument('--size',default='1280x720')
a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
dims=list(map(int,a.size.split('x')));errors=[];shots=[];evidence={}
def expect(p,expr):p.wait_for_function(expr,timeout=8500)
def st(p):return p.evaluate('()=>Array.from({length:6},(_,i)=>Module._CanityWebInputState(20+i))')
def snap(p,n):p.screenshot(path=str(a.out/(n+'.png')));shots.append(n)
def obs(p,name):evidence[name]=st(p);return evidence[name]
with server(a.dist.resolve()) as origin,sync_playwright() as pw:
 b=pw.chromium.launch(channel=a.channel,headless=True,args=['--mute-audio','--disable-background-networking','--disable-sync'])
 ctx=b.new_context(viewport=dict(width=dims[0],height=dims[1]),locale=a.lang,service_workers='block');ctx.route('**/*',lambda r:r.continue_() if r.request.url.startswith((origin,'blob:','data:')) else r.abort())
 page=ctx.new_page();page.on('pageerror',lambda e:errors.append(str(e)))
 try:
  page.goto(origin);expect(page,'window.__canityReady && Module._CanityProbeState()===0')
  ret=page.evaluate('s=>window.__canityImportBytes(Uint8Array.from(atob(s),v=>v.charCodeAt(0)))',base64.b64encode(a.save.read_bytes()).decode());assert ret in (0,1),ret
  page.reload();expect(page,'window.__canityReady && Module._CanityProbeState()===0')
  page.keyboard.press('Enter',delay=85);expect(page,'Module._CanityProbeState()===1');page.locator('#canvas').focus();page.mouse.move(dims[0]//2,dims[1]//2)
  page.wait_for_timeout(650)  # Continue preserves its .35 s anti-reopen cooldown.
  expect(page,'Module._CanityWebInputState(23)>1600');initial=obs(page,'playing')
  page.keyboard.down('h');page.wait_for_timeout(100)
  evidence.setdefault("raw",[]).append(page.evaluate("""()=>{let p=Module._malloc(6); Module.HEAPU8.set([87,72,69,69,76,0],p);let vk=Module._CanityActionVk(p);Module._free(p);return {vk,raw:Module._keys[72],physical:Module._CanityProbeKeys(),ui:Module._CanityUiFlags(),run:Module._CanityProbeState(),open:Module._CanityWebInputState(20),frames:Module._CanityProbeUpdates(),dom:document.activeElement.id}}"""))
  expect(page,'Module._CanityWebInputState(20)===1')
  page.mouse.wheel(0,120);expect(page,'Module._CanityWebInputState(21)>=0');picked=obs(page,'pending_after_wheel')
  assert picked[2]==initial[2],(picked,initial);snap(page,'wheel')
  page.keyboard.up('h');expect(page,'Module._CanityWebInputState(20)===0')
  equipped=obs(page,'released');assert equipped[2]==picked[1]
  page.wait_for_timeout(420);page.keyboard.down('h');expect(page,'Module._CanityWebInputState(20)===1')
  page.keyboard.press('j',delay=85);expect(page,'(Module._CanityUiFlags()&512)!==0')
  page.keyboard.up('h');ev=obs(page,'backpack');page.wait_for_timeout(380)
  assert st(page)[3]==ev[3] and ev[0]==0,(st(page),ev);snap(page,'backpack')
  page.keyboard.press('j',delay=85);expect(page,'(Module._CanityUiFlags()&512)===0');page.wait_for_timeout(500)
  page.keyboard.down('h');expect(page,'Module._CanityWebInputState(20)===1')
  page.keyboard.press('Escape',delay=65);expect(page,'Module._CanityWebInputState(20)===0')
  assert page.evaluate('Module._CanityProbeState()')==1;page.keyboard.up('h');page.wait_for_timeout(450)
  expect(page,'Module._CanityWebInputState(23)>=1950');page.keyboard.down('h');expect(page,'Module._CanityWebInputState(20)===1')
  t=time.perf_counter();page.mouse.wheel(0,120);expect(page,'Module._CanityWebInputState(21)>=0')
  page.wait_for_function('Module._CanityWebInputState(20)===0',timeout=3500)
  evidence['deadlineSeconds']=round(time.perf_counter()-t,3);assert 1.45<=evidence['deadlineSeconds']<=2.6,evidence
  assert st(page)[2]==equipped[2];page.wait_for_timeout(450);assert st(page)[0]==0
  page.keyboard.up('h');obs(page,'no_reopen_held')
  assert not errors,errors
  evidence['result']='pass'
 except Exception as ex:
  evidence['failure']=str(ex);evidence['state_at_failure']=st(page);snap(page,'failed');raise
 finally:
  evidence.update(channel=a.channel,browser=b.version,locale=a.lang,size=dims,pageErrors=errors,screenshots=shots,wasmSHA256=hashlib.sha256((a.dist/'index.wasm').read_bytes()).hexdigest(),saveSHA256=hashlib.sha256(a.save.read_bytes()).hexdigest())
  (a.out/'receipt.json').write_text(json.dumps(evidence,ensure_ascii=False,indent=2),encoding='utf-8');print(json.dumps(evidence,ensure_ascii=False));ctx.close();b.close()
