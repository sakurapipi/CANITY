"""Actual offline parity save import/export and Continue in Chrome or Edge.
Consumes real native fixture paths; uses normal file input/menu events only.
No gameplay-state mutation through diagnostics. Positive state and exact
portable bytes are separate from native actor/flight state assertions.
"""
import argparse,hashlib,json,struct
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_p6_input import choose,import_file,export_file,field
from browser_hybrid_input_regression import wait

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def describe(raw):
    n=struct.unpack_from('<I',raw,24)[0];at=32+n*8;chunks={}
    for i in range(n):
        cid,schema,size=struct.unpack_from('<HHI',raw,32+i*8);chunks[cid]=raw[at:at+size];at+=size
    assert at==len(raw)
    station=chunks[0x18];floor,region=struct.unpack_from('<II',station,8)
    new={k:v for k,v in chunks.items() if k in (0x1c,0x1d)};assert new
    for body in new.values():assert struct.unpack_from('<I',body,4)[0]==floor
    seed=struct.unpack_from('<i',next(iter(new.values())),8)[0]
    assert region in (0,2);expected_phase=0 if region==0 else 1
    return floor,seed,expected_phase,sorted(new)

def main():
    a=argparse.ArgumentParser();a.add_argument('--html',type=Path,required=True);a.add_argument('--fixture',type=Path,action='append',required=True)
    a.add_argument('--out',type=Path,required=True);a.add_argument('--channel',choices=['chrome','msedge'],required=True);p=a.parse_args();p.out.mkdir(parents=True,exist_ok=True)
    result=dict(channel=p.channel,htmlSHA=sha(p.html),rows=[])
    with sync_playwright() as pw:
        browser=pw.chromium.launch(channel=p.channel,headless=True,args=['--mute-audio','--disable-background-networking','--disable-sync'])
        for i,source in enumerate(p.fixture):
            errors=[];source=source.resolve();original=sha(source);floor,seed,phase,chunks=describe(source.read_bytes());ctx=browser.new_context(locale='en-US',viewport={'width':1280,'height':720},accept_downloads=True,service_workers='block',offline=True)
            ctx.route('**/*',lambda r:r.continue_() if r.request.url.startswith(('file:','data:','blob:')) else r.abort());page=ctx.new_page();page.on('pageerror',lambda e:errors.append(str(e)))
            row=dict(sourceSHA=original,floor=floor,seed=seed,phase=phase,chunks=chunks)
            try:
                page.goto(p.html.resolve().as_uri());wait(page,'window.__canityReady && Module._CanityProbeState()===0');import_file(page,source)
                exported=p.out/(str(i)+'-valid-export.sav');export_file(page,exported);assert sha(exported)==original
                for cycle in (1,2):
                    choose(page,'Continue');wait(page,'Module._CanityProbeState()===1')
                    actual=[field(page,28),field(page,29),field(page,32)]
                    assert actual==[floor,seed,phase],('wrong region after Continue',actual,[floor,seed,phase])
                    page.screenshot(path=str(p.out/f'{i}-continued-{cycle}.png'))
                    if cycle==1:page.reload();wait(page,'window.__canityReady && Module._CanityProbeState()===0')
                assert sha(source)==original and not errors
                row.update(status='PASS',exactPortableExport=True,continueReloadTwice=True,sourceUnchanged=True)
            except Exception as e:
                row.update(status='FAIL',error=repr(e));page.screenshot(path=str(p.out/f'{i}-failed.png'));raise
            finally:
                row['pageErrors']=errors;result['rows'].append(row);ctx.close();(p.out/'receipt.json').write_text(json.dumps(result,indent=2),'utf8')
        result.update(status='PASS',browser=browser.version);browser.close()
    (p.out/'receipt.json').write_text(json.dumps(result,indent=2),'utf8');print(json.dumps(result,indent=2),flush=True)
if __name__=='__main__':main()
