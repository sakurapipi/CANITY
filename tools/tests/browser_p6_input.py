"""Real browser P6 input, render-state, save drawer and focus acceptance.
No mutation through probes; input and import/export use normal front-end events.
All browser contexts are disposable and local network restricted.
"""
import argparse,hashlib,json,subprocess
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import server,wait
def vk(p,name):
    return p.evaluate("""n=>{const a=new TextEncoder().encode(n+'\0'),q=Module._malloc(a.length);Module.HEAPU8.set(a,q);const v=Module._CanityActionVk(q);Module._free(q);return v;}""",name)
def field(p,i):return p.evaluate('i=>Module._CanityWebInputState(i)',i)
def state(p):return p.evaluate('Module._CanityProbeState()')
def key(p,k,delay=65):p.keyboard.press(k,delay=delay);p.wait_for_timeout(90)
def choose(p,label):
    p.locator('#canvas').focus()
    for _ in range(18):
        if 'Selected: '+label in p.locator('#accessibleMenu').inner_text():
            key(p,'Enter');return
        key(p,'ArrowDown')
    raise AssertionError(('menu row not reachable',label,p.locator('#accessibleMenu').inner_text()))
def init(p,origin):
    p.goto(origin);wait(p,'window.__canityReady && Module._CanityProbeState()===0')
    p.locator('#boot').wait_for(state='hidden');p.locator('#canvas').focus()
def observe_f5(p):
    p.evaluate("""()=>{window._testF5=[];window.addEventListener('keydown',e=>{if(e.code==='F5')window._testF5.push(e.defaultPrevented);});}""")
def f5(p,expected):
    observe_f5(p);key(p,'F5')
    obs=p.evaluate('window._testF5||[]')
    assert obs and obs[-1] is expected,('F5 defaultPrevented',obs,expected)
def import_file(p,file):
    with p.expect_navigation(wait_until='domcontentloaded'):
        p.locator('#savFile').set_input_files(str(file))
    wait(p,'window.__canityReady && Module._CanityProbeState()===0')
    p.locator('#canvas').focus()
def export_file(p,output):
    p.locator('#saveToggle').click();p.locator('#entry').wait_for(state='visible')
    with p.expect_download() as info:p.locator('#savExport').click()
    info.value.save_as(str(output))
    p.locator('#saveToggle').click();assert output.read_bytes()[:4]==b'CSAV'
def run(browser,origin,out,fixture,dist,channel):
    ctx=browser.new_context(viewport={'width':1280,'height':720},locale='en-US',service_workers='block',accept_downloads=True)
    ctx.route('**/*',lambda r:r.continue_() if r.request.url.startswith((origin,'blob:','data:')) else r.abort())
    p=ctx.new_page();errors=[];p.on('pageerror',lambda e:errors.append(str(e)))
    source=subprocess.run(['git','-C',str(dist),'rev-parse','HEAD'],capture_output=True,text=True)
    receipt={'source':source.stdout.strip() if source.returncode==0 else 'packaged build','channel':channel,'browser':browser.version,
             'wasmSHA256':hashlib.sha256((dist/'index.wasm').read_bytes()).hexdigest()}
    try:
        init(p,origin)
        expected={'WHEEL':81,'BACKPACK':66,'WORKBENCH':84,'WRIST':67,'PHASE_TELE':90,'ARM_DECOY':52,'PAWN':53,'DROP_GOLD':54,'MINIMAP':9,'MAP':77,'ABILITY':71,'ULTIMATE':86,'ROOM_DETAILS':88}
        receipt['default_bindings']={k:vk(p,k) for k in expected};assert receipt['default_bindings']==expected
        p.evaluate("localStorage.setItem('canity:canity0.sav','p5TestSentinel')") # isolated synthetic legacy namespace
        f5(p,False)
        choose(p,'Classic Exploration');wait(p,'Module._CanityProbeState()===12')
        key(p,'Enter');p.wait_for_timeout(150)
        if state(p)==12:key(p,'Enter')
        wait(p,'Module._CanityProbeState()===1 && (Module._CanityUiFlags()&1)')
        p.locator('#canvas').focus();p.mouse.move(640,360);p.wait_for_timeout(500)
        start=(field(p,28),field(p,29));assert field(p,33)==0
        f5(p,False)
        p.keyboard.down('q');wait(p,'Module._CanityWebInputState(20)===1')
        p.mouse.wheel(0,120);p.wait_for_timeout(80)
        key(p,'b');wait(p,'Module._CanityUiFlags()&512');p.keyboard.up('q')
        assert field(p,20)==0
        key(p,'b');wait(p,'!(Module._CanityUiFlags()&512)')
        assert (field(p,28),field(p,29))==start and field(p,33)==0 and state(p)==1
        key(p,'Tab');wait(p,'Module._CanityWebInputState(0)===1')
        p.wait_for_timeout(150);assert field(p,0)==1
        key(p,'m');wait(p,'Module._CanityWebInputState(0)===3')
        key(p,'Escape');wait(p,'Module._CanityWebInputState(0)===1');assert state(p)==1
        key(p,'Tab');wait(p,'Module._CanityWebInputState(0)===0')
        receipt['map_edges']='Tab latch, M full, Escape restores latch'
        charges=field(p,30);armed=field(p,31);gold=field(p,26)
        for k in ('c','z','4','5','6','t'):key(p,k)
        assert field(p,30)==charges and field(p,31)==armed and field(p,26)==gold and state(p)==1
        # A real right-mouse hold then left-button cancel; no use and no wrench.
        stock=field(p,25);p.mouse.down(button='right');wait(p,'Module._CanityWebInputState(24)>0')
        p.wait_for_timeout(150);p.mouse.down(button='left')
        wait(p,'Module._CanityWebInputState(24)===0')
        p.mouse.up(button='right');p.wait_for_timeout(300)
        assert field(p,1)==0 and field(p,2)==0 and field(p,25)==stock
        p.mouse.up(button='left')
        # Lose focus while charging; browser visibility handler must cancel immediately.
        p.wait_for_timeout(450);p.mouse.down(button='right');wait(p,'Module._CanityWebInputState(24)>0')
        other=ctx.new_page();other.goto('about:blank');other.bring_to_front()
        p.wait_for_timeout(160);other.close();p.bring_to_front()
        # Headless Chromium may mark both tabs focused. Exercise the production
        # DOM blur listener explicitly if no actual focus transition is delivered.
        receipt['focus_method']='real tab switch'
        if state(p)!=2:
            p.evaluate("window.dispatchEvent(new FocusEvent('blur'))")
            receipt['focus_method']='synthetic DOM blur (headless tab switch delivered no blur)'
        wait(p,'Module._CanityProbeState()===2')
        p.mouse.up(button='right');assert field(p,24)==0 and field(p,25)==stock
        receipt['focus_cancel']='paused; no charge or consumable lost'
        choose(p,'Settings');wait(p,'Module._CanityProbeState()===3')
        # Settings → Key Bindings → Actions, seventh row is Tactical Wheel.
        key(p,'ArrowDown');key(p,'Enter');key(p,'ArrowDown');key(p,'Enter')
        for _ in range(6):key(p,'ArrowDown')
        key(p,'Enter');p.mouse.click(640,360,button='middle')
        p.wait_for_timeout(150);assert vk(p,'WHEEL')==4,('MMB rebind',vk(p,'WHEEL'))
        p.screenshot(path=str(out/'rebound.png'))
        for _ in range(6):
            if state(p)!=3:break
            key(p,'Escape')
        wait(p,'Module._CanityProbeState()===2')
        choose(p,'Resume');wait(p,'Module._CanityProbeState()===1')
        p.locator('#canvas').focus();p.wait_for_timeout(500)
        key(p,'q');assert field(p,20)==0
        p.mouse.down(button='middle');wait(p,'Module._CanityWebInputState(20)===1');p.mouse.up(button='middle')
        wait(p,'Module._CanityWebInputState(20)===0');receipt['mmb_actual']='opens and closes wheel after actual rebind'
        key(p,'Escape');wait(p,'Module._CanityProbeState()===2');choose(p,'Main Menu');wait(p,'Module._CanityProbeState()===0')
        exported=out/'exported.sav';export_file(p,exported)
        assert p.evaluate("localStorage.getItem('canity:canity0.sav')")== 'p5TestSentinel'
        keys=p.evaluate('Object.keys(localStorage)');assert any(k.startswith('canity-connection:canity') for k in keys)
        receipt['export_sha256']=hashlib.sha256(exported.read_bytes()).hexdigest();receipt['namespace']=keys
        p.reload();wait(p,'window.__canityReady && Module._CanityProbeState()===0');assert vk(p,'WHEEL')==4
        # Actual file input import in a different, empty slot context.
        clean=browser.new_context(viewport={'width':1280,'height':720},locale='en-US',service_workers='block')
        clean.route('**/*',lambda r:r.continue_() if r.request.url.startswith((origin,'blob:','data:')) else r.abort())
        copy=clean.new_page();copy.on('pageerror',lambda e:errors.append(str(e)));init(copy,origin);import_file(copy,exported)
        assert vk(copy,'WHEEL')==4;choose(copy,'Continue');wait(copy,'Module._CanityProbeState()===1')
        assert (field(copy,28),field(copy,29))==start
        receipt['export_import_reload']='saved floor + seed + MMB retained in independent clean browser context'
        clean.close();p.bring_to_front()
        if fixture:
            orig=hashlib.sha256(fixture.read_bytes()).hexdigest()
            if state(p)!=0:
                p.reload();wait(p,'window.__canityReady && Module._CanityProbeState()===0')
            import_file(p,fixture);choose(p,'Continue');wait(p,'Module._CanityProbeState()===1')
            p.locator('#canvas').focus();key(p,chr(vk(p,'WORKBENCH')).lower())
            wait(p,'Module._CanityProbeState()===11')
            # The hotkey always opens the counter. Tab must not reach the old services.
            assert field(p,34)==0
            key(p,'Tab')
            assert field(p,34)==0
            p.locator('#fullscreenBtn').focus();f5(p,False)
            p.locator('#canvas').focus();f5(p,True)
            f5(p,False) # one refresh used; no second consumption
            assert state(p)==11 and hashlib.sha256(fixture.read_bytes()).hexdigest()==orig
            receipt['workbench_f5']='direct counter; off-canvas/unavailable: browser owns F5; focused available stock: consumed once; no reload'
        assert not errors,errors
        receipt['status']='PASS'
    except Exception as e:
        receipt['status']='FAIL';receipt['error']=repr(e)
        receipt['state']=state(p);receipt['fields']={i:field(p,i) for i in (0,1,2,20,24,25,26,27,28,29,32,33,34)}
        p.screenshot(path=str(out/'failed.png'));raise
    finally:
        receipt['pageErrors']=errors;(out/'receipt.json').write_text(json.dumps(receipt,indent=2),encoding='utf8');print(json.dumps(receipt,indent=2),flush=True);ctx.close()
def main():
    p=argparse.ArgumentParser();p.add_argument('--dist',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--channel',choices=['chrome','msedge'],required=True);p.add_argument('--station-fixture',type=Path);a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    with server(a.dist.resolve()) as origin,sync_playwright() as w:
        b=w.chromium.launch(channel=a.channel,headless=True,args=['--mute-audio','--disable-background-networking','--disable-sync'])
        try:run(b,origin,a.out,a.station_fixture,a.dist.resolve(),a.channel)
        finally:b.close()
if __name__=='__main__':main()
