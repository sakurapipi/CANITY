"""Standalone file: offline boot, classic play, isolated save, cross-profile restore."""
import argparse, hashlib, json
from pathlib import Path
from tempfile import TemporaryDirectory
from playwright.sync_api import sync_playwright
from browser_p6_input import init, choose, wait, key, state, field, export_file, import_file

def run(browser, uri):
    errs=[]; external=[]
    def private():
        ctx=browser.new_context(viewport={'width':1280,'height':720},locale='en-US',
                                service_workers='block',offline=True,accept_downloads=True)
        p=ctx.new_page()
        p.on('pageerror',lambda err:errs.append(str(err)))
        p.on('request',lambda req:external.append(req.url) if req.url.startswith(('http:','https:','ws:','wss:')) else None)
        p.add_init_script("""for(const key of ['canity:canity0.sav','canity-p7:canity0.sav'])
          if(localStorage.getItem(key)===null)localStorage.setItem(key,'isolated-test-sentinel');""")
        return ctx,p
    ctx,p=private()
    with TemporaryDirectory() as temp:
        f=Path(temp)/'manual-save.sav'
        init(p,uri)
        menu=p.locator('#accessibleMenu').inner_text()
        assert 'Multiplayer' not in menu and 'Classic Exploration' in menu,menu
        choose(p,'Classic Exploration');wait(p,'Module._CanityProbeState()===12')
        key(p,'Enter')
        if state(p)==12:key(p,'Enter')
        wait(p,'Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)')
        start=[field(p,28),field(p,29)]
        key(p,'Escape');wait(p,'Module._CanityProbeState()===2');wait(p,"document.querySelector('#accessibleMenu').textContent.includes('Resume')");choose(p,'Main Menu')
        wait(p,'Module._CanityProbeState()===0')
        export_file(p,f)
        keys=p.evaluate('Object.keys(localStorage)')
        assert all(p.evaluate('k=>localStorage.getItem(k)',k)=='isolated-test-sentinel'
                   for k in ('canity:canity0.sav','canity-p7:canity0.sav'))
        assert any(k.startswith('canity-connection:canity') and k.endswith('.sav') for k in keys),keys
        assert not any(k.startswith('canity-p7:') and k!='canity-p7:canity0.sav' for k in keys),keys
        ctx.close(); c2,p2=private(); init(p2,uri); import_file(p2,f)
        choose(p2,'Continue');wait(p2,'Module._CanityProbeState()===1')
        restored=[field(p2,28),field(p2,29)]; assert restored==start,(start,restored)
        c2.close()
        # Real historical writer's tracked fixture (not a user profile or a synthetic prefix).
        old=Path(__file__).resolve().parents[2]/'tests/fixtures/saves/sav_v2_4_1.sav'
        oldhash='762ea93355ad3241487ae446c7a757892a7796b01deec9a74c3ed0e0844f9eba'
        assert hashlib.sha256(old.read_bytes()).hexdigest()==oldhash
        c3,p3=private();init(p3,uri);import_file(p3,old);choose(p3,'Continue')
        wait(p3,'Module._CanityProbeState()===1')
        historical=[field(p3,28),field(p3,29)];assert historical==[3,0],historical
        c3.close();assert not external and not errs,(external,errs)
        return dict(browser=browser.version,archived_v241=historical,offline=True,run=start,restored=restored,
                    save_bytes=f.stat().st_size,legacy_sentinels_unchanged=True,external_requests=external,page_errors=errs)
def main():
    a=argparse.ArgumentParser();a.add_argument('standalone',type=Path);a.add_argument('--out',type=Path,required=True)
    args=a.parse_args();html=args.standalone.resolve();out={'html_sha256':hashlib.sha256(html.read_bytes()).hexdigest(),'browsers':{}}
    try:
        with sync_playwright() as pw:
            for channel in ('chrome','msedge'):
                b=pw.chromium.launch(channel=channel,headless=True,args=['--disable-background-networking','--disable-sync','--mute-audio'])
                try:out['browsers'][channel]=run(b,html.as_uri())
                finally:b.close()
    finally:args.out.write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
if __name__=='__main__':main()
