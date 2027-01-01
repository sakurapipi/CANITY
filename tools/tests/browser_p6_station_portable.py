"""Protected station wire imports through the actual offline HTML save drawer.
No direct mutation of gameplay or localStorage; all imported profiles are
synthetic fixture copies. Works on packaged single-file HTML in fresh context."""
import argparse, hashlib, json, shutil
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_p6_input import choose, import_file, export_file, state, field
from browser_hybrid_input_regression import wait
def sha(x):return hashlib.sha256(x.read_bytes()).hexdigest()
def main():
    a=argparse.ArgumentParser();a.add_argument('--html',type=Path,required=True)
    a.add_argument('--ready',type=Path,required=True);a.add_argument('--matrix',type=Path,required=True)
    a.add_argument('--out',type=Path,required=True);a.add_argument('--channel',choices=['chrome','msedge'],required=True)
    p=a.parse_args();p.out.mkdir(parents=True,exist_ok=True)
    entries=[r for r in json.loads(p.matrix.read_text('utf8')) if r['case']!='transfer']
    assert entries and all(r['returncode']==0 and r['sourceUnchanged'] and r['targetUnchanged'] for r in entries)
    report=dict(htmlSHA=sha(p.html),readySHA=sha(p.ready),channel=p.channel,rows=[]);errors=[]
    with sync_playwright() as pw:
        b=pw.chromium.launch(channel=p.channel,headless=True,args=['--mute-audio','--disable-background-networking','--disable-sync'])
        c=b.new_context(locale='en-US',viewport={'width':1280,'height':720},accept_downloads=True,service_workers='block',offline=True)
        c.route('**/*',lambda r:r.continue_() if r.request.url.startswith(('file:','blob:','data:')) else r.abort())
        page=c.new_page();page.on('pageerror',lambda e:errors.append(str(e)))
        try:
            page.goto(p.html.resolve().as_uri());wait(page,'window.__canityReady && Module._CanityProbeState()===0')
            import_file(page,p.ready.resolve());before=p.out/'ready-before.sav';export_file(page,before)
            report['checkpointBeforeSHA']=sha(before)
            page.locator('#saveToggle').click();page.locator('#entry').wait_for(state='visible')
            page.evaluate("""()=>{window._faultFeedback=0;new MutationObserver(()=>window._faultFeedback++).observe(document.getElementById('saveFeedback'),{childList:true,subtree:true,characterData:true});}""")
            for row in entries:
                target=Path(row['file']);original=sha(target)
                # All native cases share the same slot basename. Give each
                # disposable import a distinct name and wait for the previous
                # toast to expire; repeated equal text need not mutate DOM.
                incoming=p.out/(row['case']+'.sav');shutil.copyfile(target,incoming)
                assert sha(incoming)==original
                page.wait_for_function("document.getElementById('saveFeedback').textContent===''",timeout=6000)
                prior=page.evaluate("window._faultFeedback")
                page.locator('#savFile').set_input_files(str(incoming.resolve()))
                page.wait_for_function("n=>window._faultFeedback>n&&/Save is protected|存档已保护/.test(document.getElementById('saveFeedback').textContent)",arg=prior,timeout=12000)
                assert state(page)==0 and sha(target)==original and sha(incoming)==original
                report['rows'].append(dict(case=row['case'],protected=True,sourceUnchanged=True))
                # The file input change event must observe the next different file.
                page.wait_for_timeout(60)
            page.locator('#saveToggle').click()
            after=p.out/'ready-after.sav';export_file(page,after)
            assert sha(after)==sha(before),'protected imports replaced prior valid checkpoint'
            # Actual Continue followed by a reload still recovers the sealed chamber.
            choose(page,'Continue');wait(page,'Module._CanityProbeState()===1')
            assert field(page,32)==4
            page.reload();wait(page,'window.__canityReady && Module._CanityProbeState()===0')
            choose(page,'Continue');wait(page,'Module._CanityProbeState()===1')
            assert field(page,32)==4
            assert sha(p.ready)==report['readySHA'] and not errors
            report.update(status='PASS',checkpointUnchanged=True,continuedReadyTwice=True)
        except Exception as e:
            report.update(status='FAIL',error=repr(e));page.screenshot(path=str(p.out/'failed.png'));raise
        finally:
            report['pageErrors']=errors;report['browser']=b.version
            (p.out/'receipt.json').write_text(json.dumps(report,indent=2),encoding='utf8');print(json.dumps(report,indent=2),flush=True);c.close();b.close()
if __name__=='__main__':main()
