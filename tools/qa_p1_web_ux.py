"""Readability capture from real P1 native save exports in fresh real WASM sessions.
No developer override of the in-game simulation/language/HTML state.
"""
import argparse,base64,json,hashlib
from pathlib import Path
from playwright.sync_api import sync_playwright
from PIL import Image,ImageDraw
def main():
    a=argparse.ArgumentParser();a.add_argument('html',type=Path);a.add_argument('fixtures',type=Path);a.add_argument('--browser',required=True);a.add_argument('--output',type=Path,required=True);opt=a.parse_args()
    f=opt.html.resolve();out=opt.output.resolve();out.mkdir(parents=True,exist_ok=True)
    doc={'htmlSHA256':hashlib.sha256(f.read_bytes()).hexdigest(),'runs':[]};imgs=[]
    with sync_playwright() as pl:
        b=pl.chromium.launch(executable_path=opt.browser,headless=True,args=['--disable-gpu','--disable-background-networking','--mute-audio','--disable-sync'])
        for lang in ('zh-CN','en-US'):
            for tag in ('cart','shelf','fan'):
                ctx=b.new_context(viewport={'width':800,'height':600},locale=lang,service_workers='block',device_scale_factor=1);ctx.set_offline(True)
                page=ctx.new_page();err=[];page.on('pageerror',lambda e:err.append(str(e)))
                page.goto(f.as_uri());page.wait_for_function('window.__canityReady && Module._CanityProbeState()===0',timeout=30000)
                saved=opt.fixtures/(tag+'.sav');payload=base64.b64encode(saved.read_bytes()).decode()
                status=page.evaluate('s=>window.__canityImportBytes(Uint8Array.from(atob(s),v=>v.charCodeAt(0)))',payload)
                assert status in (0,1),(tag,status)
                page.reload();page.wait_for_function('window.__canityReady && Module._CanityProbeState()===0')
                page.keyboard.press('Enter',delay=80);page.wait_for_function('Module._CanityProbeState()===1',timeout=7000)
                page.wait_for_timeout(240)
                page.wait_for_function("!document.body.classList.contains('saveMenu')")
                assert page.evaluate('!!Module._CanityWebLanguage()')==(lang=='zh-CN'),lang
                hidden={sel:not page.locator(sel).is_visible() for sel in ['#entry','#saveToggle','#treeZoom','#menuNav']}
                assert all(hidden.values()),(tag,lang,hidden)
                snap=lambda stage:out/(lang+'-'+tag+'-'+stage+'.png')
                page.screenshot(path=str(snap('approach')));imgs.append(snap('approach'))
                key='e';page.keyboard.down('e')
                page.wait_for_timeout(450);page.screenshot(path=str(snap('hold')));imgs.append(snap('hold'))
                page.keyboard.up('e')
                assert not err,err
                doc['runs'].append({'lang':lang,'tag':tag,'input':key,'hidden':hidden,'htmlLang':page.locator('html').get_attribute('lang'),'baselineErrors':err})
                ctx.close()
        b.close()
    sheet=Image.new('RGB',(4*272,((len(imgs)+3)//4)*230),(29,31,35));d=ImageDraw.Draw(sheet)
    for i,f in enumerate(imgs):
        with Image.open(f) as im:
            im.thumbnail((270,201));x=i%4*272;y=i//4*230;sheet.paste(im,(x,y));d.text((x+4,y+202),f.stem,fill='white')
    sheet.save(out/'contact-sheet.jpg',quality=92)
    (out/'receipt.json').write_text(json.dumps(doc,indent=2),'utf-8');print(f'{len(doc["runs"])} offline web sessions, {len(imgs)} frames, currently selected language & desktop overlays checked.')
if __name__=='__main__':main()
