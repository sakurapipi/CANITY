"""Actual browser audio bus for six native-generated synthetic saves.
No user profile and no speaker output; downstream RMS, not audio recordings.
"""
import argparse,base64,functools,hashlib,http.server,json,threading
from pathlib import Path
from playwright.sync_api import sync_playwright
ap=argparse.ArgumentParser();ap.add_argument('--dist',type=Path,required=True);ap.add_argument('--fixtures',type=Path,required=True);ap.add_argument('--browser',type=Path,required=True);ap.add_argument('--out',type=Path,required=True);ap.add_argument('--calibration-fixture',type=Path)
a=ap.parse_args();a.out.mkdir(parents=True,exist_ok=False)
class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self,*args):pass
server=http.server.ThreadingHTTPServer(('127.0.0.1',0),functools.partial(Quiet,directory=str(a.dist)));threading.Thread(target=server.serve_forever,daemon=True).start();url='http://127.0.0.1:'+str(server.server_port)
rows=[]
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def imported(browser,f):
    ctx=browser.new_context(viewport={'width':1280,'height':720});p=ctx.new_page();errors=[];p.on('pageerror',lambda err:errors.append(str(err)));p.goto(url);p.wait_for_function('window.__canityReady')
    status=p.evaluate('s=>window.__canityImportBytes(Uint8Array.from(atob(s),c=>c.charCodeAt(0)))',base64.b64encode(f.read_bytes()).decode());p.reload();p.wait_for_function('window.__canityReady');p.locator('canvas').first.focus();p.keyboard.press('Enter');p.wait_for_function('Module._CanityProbeState()===1');p.keyboard.press('Shift');p.wait_for_function('Module._musicBus && Module._actx.state==="running"',timeout=20000)
    p.evaluate('''()=>{let m=Module._musicBus,meter=Module._actx.createAnalyser();meter.fftSize=2048;m.low.connect(meter);window._completionMeter=meter;}''')
    return ctx,p,errors,status
def sample(p):
    return p.evaluate('''async()=>{let meter=window._completionMeter,a=new Float32Array(meter.fftSize),sq=0,n=0,peak=0;for(let k=0;k<12;k++){await new Promise(r=>setTimeout(r,50));meter.getFloatTimeDomainData(a);for(let x of a){sq+=x*x;peak=Math.max(peak,Math.abs(x));n++}}let m=Module._musicBus;return {game:Module._CanityProbeState(),tier:m.stemTier,muted:!!m.stemMuted,stem:!!m.stem,paused:!!m.paused,serial:m.serial,scene:m.scene,backing:m.backing.gain.value,ring:m.ringGain.gain.value,rms:Math.sqrt(sq/n),peak,crisisOnly:!!m.stemBuffers[21]}}''')
def report(row):rows.append(row);print(json.dumps(row),flush=True)
try:
    with sync_playwright() as pw:
        b=pw.chromium.launch(executable_path=str(a.browser),headless=True,args=['--mute-audio'])
        for depth in (11,36):
            for tag in ('open','mute','crisis'):
                f=a.fixtures/f'{depth}-{tag}.sav';ctx=None;row=dict(floor=depth,case=tag,fixture=digest(f))
                try:
                    ctx,p,errors,status=imported(b,f);expected=2 if tag=='crisis' else 1;muted=tag!='open';stem=tag!='mute'
                    p.wait_for_function('v=>Module._musicBus.stemTier===v[0] && !!Module._musicBus.stemMuted===v[1] && !!Module._musicBus.stem===v[2]',arg=[expected,muted,stem],timeout=8000);p.wait_for_timeout(900);q=sample(p)
                    ok=status==0 and q['game']==1 and q['tier']==expected and q['muted']==muted and q['stem']==stem and (q['rms']>.0004 if stem else q['rms']<.0005)
                    if tag=='crisis':ok=ok and q['crisisOnly'] and q['ring']>0
                    row.update(import_status=status,observation=q)
                    if tag=='mute':
                        p.keyboard.press('Escape');p.wait_for_function('Module._CanityProbeState()===2 && Module._musicBus.paused',timeout=6000);p.wait_for_timeout(600);pause=sample(p)
                        p.keyboard.press('Escape');p.wait_for_function('Module._CanityProbeState()===1 && !Module._musicBus.paused && Module._musicBus.stemTier===1 && !!Module._musicBus.stemMuted && !Module._musicBus.stem');resume=sample(p)
                        row.update(pause=pause,resume=resume);ok=ok and pause['paused'] and not pause['stem'] and pause['rms']<.0005 and resume['rms']<.0005
                    row.update(errors=errors,passed=bool(ok and not errors))
                except Exception as exc:row.update(passed=False,error=str(exc))
                finally:
                    if ctx:ctx.close()
                    report(row)
        if a.calibration_fixture:
            f=a.calibration_fixture;ctx=None;row=dict(case='calibration',fixture=digest(f))
            try:
                ctx,p,errors,status=imported(b,f);p.wait_for_timeout(1500);p.keyboard.press('e');p.wait_for_timeout(250);before=sample(p);p.keyboard.press('Space');p.wait_for_timeout(250);p.keyboard.press('q');p.wait_for_timeout(2400);after=sample(p)
                p.screenshot(path=str(a.out/'calibration.png'));row.update(before=before,after=after,errors=errors,passed=bool(status==0 and after['game']==1 and after['tier']==0 and not after['muted'] and not after['stem'] and after['serial']>before['serial'] and not errors))
            except Exception as exc:row.update(passed=False,error=str(exc))
            finally:
                if ctx:ctx.close()
                report(row)
        b.close()
finally:
    server.shutdown();(a.out/'receipt.json').write_text(json.dumps(dict(wasm=digest(a.dist/'index.wasm'),browser=str(a.browser),rows=rows),indent=2))
print('Web completion audio: %d/%d'%(sum(x['passed'] for x in rows),len(rows)))
raise SystemExit(not rows or not all(x['passed'] for x in rows))
