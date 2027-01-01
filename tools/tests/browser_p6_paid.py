"""Actual browser positive-wallet hold/release and canceled drop checks."""
import argparse, json, hashlib
from pathlib import Path
from playwright.sync_api import sync_playwright
from browser_hybrid_input_regression import server,wait
from browser_p6_input import init,import_file,choose,key,state,field,vk
p=argparse.ArgumentParser();p.add_argument('--dist',type=Path,required=True);p.add_argument('--fixture',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--channel',choices=['chrome','msedge'],required=True)
a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True);receipt={'sourceSHA':hashlib.sha256(a.fixture.read_bytes()).hexdigest()};errors=[]
with server(a.dist.resolve()) as u,sync_playwright() as w:
 b=w.chromium.launch(channel=a.channel,headless=True,args=['--mute-audio','--disable-background-networking','--disable-sync'])
 c=b.new_context(locale='en-US',viewport={'width':1280,'height':720},service_workers='block');c.route('**/*',lambda r:r.continue_() if r.request.url.startswith((u,'blob:','data:')) else r.abort())
 page=c.new_page();page.on('pageerror',lambda e:errors.append(str(e)))
 try:
  init(page,u);import_file(page,a.fixture.resolve());choose(page,'Continue');wait(page,'Module._CanityProbeState()===1')
  gold=field(page,26);assert gold>=100,gold;receipt['startingGold']=gold
  key(page,'Escape');choose(page,'Settings');wait(page,'Module._CanityProbeState()===3')
  key(page,'ArrowDown');key(page,'Enter');key(page,'ArrowDown');key(page,'Enter')
  key(page,'Enter');key(page,'ArrowDown');key(page,'Enter');assert vk(page,'DROP_GOLD')==54 and vk(page,'PAWN')==53 and vk(page,'BACKPACK')==66
  for _ in range(6):
   if state(page)!=3:break
   key(page,'Escape')
  wait(page,'Module._CanityProbeState()===2');choose(page,'Resume');wait(page,'Module._CanityProbeState()===1')
  page.locator('#canvas').focus();key(page,'6',delay=70);assert field(page,26)==gold
  page.keyboard.down('6');wait(page,'Module._CanityWebInputState(27)>0');page.wait_for_timeout(500)
  preview=field(page,27);assert preview>0;key(page,'b');wait(page,'Module._CanityUiFlags()&512')
  page.keyboard.up('6');key(page,'b');wait(page,'!(Module._CanityUiFlags()&512)')
  assert field(page,26)==gold and field(page,27)==0
  page.keyboard.down('6');wait(page,'Module._CanityWebInputState(27)>0');page.wait_for_timeout(500)
  finalQuote=field(page,27);assert finalQuote>0;page.keyboard.up('6');wait(page,f'Module._CanityWebInputState(26)==={gold-finalQuote}')
  receipt.update(canceledPreview=preview,acceptedQuote=finalQuote,after=field(page,26),status='PASS')
  assert hashlib.sha256(a.fixture.read_bytes()).hexdigest()==receipt['sourceSHA'] and not errors
 except Exception as e:
  receipt.update(status='FAIL',error=repr(e));page.screenshot(path=str(a.out/'failed.png'));raise
 finally:
  receipt['pageErrors']=errors;print(receipt,flush=True);(a.out/'receipt.json').write_text(json.dumps(receipt,indent=2),encoding='utf8');c.close();b.close()
