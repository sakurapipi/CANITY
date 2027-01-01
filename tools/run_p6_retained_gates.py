"""Run retained P5 acceptance receipts on a frozen P6 candidate.
Reuse only the historic runners' own dependency-keyed objects. Old P4 is
read-only. Browser contexts are clean/isolated and no site is published."""
import argparse,hashlib,json,os,subprocess,sys,shutil,time
from build_sources import game_sources
from build_cache import inputs_digest,validation_digest
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--tree',type=Path,required=True);p.add_argument('--out',type=Path,required=True)
p.add_argument('--gcc',type=Path,required=True);p.add_argument('--old-p4',type=Path,required=True)
p.add_argument('--p5-fixtures',type=Path,required=True);p.add_argument('--sha',required=True);p.add_argument('--mode',choices=['native','web','cold'],required=True);p.add_argument('--only',action='append');p.add_argument('--jobs',type=int,default=2);p.add_argument('--reuse-retained',type=Path);p.add_argument('--wait-native-fixtures',type=int,default=0,help='maximum seconds to wait for exact current native-generated Web fixtures')
a=p.parse_args()
root=a.tree.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True);gcc=a.gcc.resolve();p5=a.p5_fixtures.resolve()
def sha():return subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
assert sha()==a.sha
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'],CANITY_GCC=str(gcc),CANITY_WINDRES=str(gcc.with_name('windres.exe')),CANITY_P5_SAMPLE='100')
rows=[]
def run(tag,*argv,extra=None,timeout=3600):
 if a.only and tag not in a.only:return
 assert sha()==a.sha
 cmd=[sys.executable,'-X','utf8',*[str(v) for v in argv]]
 pp=out/(tag+'.log')
 with pp.open('wb') as f:
  try:rc=subprocess.run(cmd,cwd=root,env=dict(env,**(extra or {})),stdout=f,stderr=subprocess.STDOUT,timeout=timeout).returncode
  except subprocess.TimeoutExpired:rc=124
 rows.append(dict(group=tag,returncode=rc,log=str(pp),sha256=hashlib.file_digest(pp.open('rb'),'sha256').hexdigest()))
 (out/(a.mode+'-report.json')).write_text(json.dumps(dict(git=a.sha,groups=rows),indent=2),encoding='utf8')
 print(tag,rc,flush=True)
base=out/'native-shared'
def tool(name):return root/'tools'/name
def facet(tag,lane,old=False):
 d=out/tag;extra=[]
 reuse=out/'p5input'/'obj'
 args=['--gcc',gcc,'--out',d,'--jobs',a.jobs,'--lane',lane,*extra]
 if reuse!=d/'obj' and reuse.is_dir():args+=['--reuse',reuse]
 if a.reuse_retained:
  prior=a.reuse_retained.resolve()/tag/'obj'
  if prior.is_dir():args+=['--reuse',prior]
  prior_input=a.reuse_retained.resolve()/'p5input'/'obj'
  if prior_input!=prior and prior_input.is_dir():args+=['--reuse',prior_input]
 run(tag,tool('run_facilities260_target.py'),*args,extra={'CANITY_P4_LAYOUT':'1'} if old else None)
if a.mode=='native':
 if a.reuse_retained:
  # Only dependency-keyed build objects; never copy old test profiles or
  # verdicts. Native runners rehash each dependency before reusing.
  prev=a.reuse_retained.resolve()/'native-shared'/'obj';dst=base/'obj'
  if prev.is_dir():
   dst.mkdir(parents=True,exist_ok=True)
   for obj in prev.iterdir():
    if obj.is_file() and obj.suffix in ('.o','.d','.sig') and not (dst/obj.name).exists():
     shutil.copyfile(obj,dst/obj.name)
 for tag in ('run_p5_safety','run_growth_p5_target','run_cart260_target'):
  run(tag,tool(tag+'.py'),'--gcc',gcc,'--out',base,'--jobs',a.jobs)
 for tag in ('p5input','p5world','p5walk','shelf','facilities'):facet(tag,tag)
 args=['--gcc',gcc,'--out',out/'ui','--jobs',a.jobs]
 if (out/'p5input'/'obj').is_dir():args+=['--reuse',out/'p5input'/'obj']
 run('ui',tool('run_p5_ui_matrix.py'),*args)
 run('growthUI',tool('run_growth_p5_ui.py'),root,out/'growthUI',base/'growth.rsp',root/'tests/test_growth_p5_routes.c',base/'growth.res.o')
 facet('facilities-old','facilities',True);facet('shelf-old','shelf',True)
elif a.mode=='cold':
 # These are the immutable historical originals used for 18 prior P5 cold states.
 # Each read performs independent processes, validates source SHA and leaves originals untouched.
 run('p4-cold',tool('run_p5_archive.py'),'--gcc',gcc,'--old',a.old_p4.resolve(),'--new',root,'--out',out/'p4-cold','--frozen',p5/'compatFinal')
 run('p5-states',tool('run_p5_archive.py'),'--gcc',gcc,'--old',a.old_p4.resolve(),'--new',root,'--out',out/'p5-states','--native-p5','--frozen',p5/'currentFinal')
else:
 dist=root/'web/dist';cache=root/'work/codex-build'
 chrome=Path(os.environ['ProgramFiles'])/'Google/Chrome/Application/chrome.exe'
 edge=Path(os.environ['ProgramFiles(x86)'])/'Microsoft/Edge/Application/msedge.exe'
 for ch,exe in [('chrome',chrome),('msedge',edge)]:
  run(ch+'-profile',tool('qa_p1_web_profile.py'),dist/'index.html','--browser',exe)
  run(ch+'-single',tool('qa_p1_web_profile.py'),dist/'standalone.html','--offline-file','--browser',exe)
  run(ch+'-wheel',root/'tools/tests/browser_p5_wheel.py','--dist',dist,'--save',p5/'native/isolated-31dyk1o_/canity-p20-0.sav','--out',out/(ch+'-wheel'),'--channel',ch)
 run('input',root/'web/tests/test_web_input.py',dist,'--browser',chrome)
 if not a.only or any(x in a.only for x in ('mute','rooms')):
  # The preceding browser tests can overlap native full regression. Never
  # consume a cached prior fixture by accident: both manifests bind to the
  # exact source and validation inputs; wait only when expressly requested.
  source_id=inputs_digest(root,game_sources(root));validation_id=validation_digest(root)
  cutoff=time.monotonic()+max(0,a.wait_native_fixtures)
  while True:
   assert sha()==a.sha
   try:
    mute=json.loads((cache/'completion-mute-fixtures.json').read_text(encoding='utf8'))
    rooms=json.loads((cache/'completion-rooms-fixtures.json').read_text(encoding='utf8'))
    exact=rooms['commit']==a.sha and all(x['source_inputs_sha256']==source_id and x['validation_inputs_sha256']==validation_id for x in (mute,rooms))
   except (OSError,ValueError,KeyError):exact=False
   if exact:break
   if time.monotonic()>=cutoff:raise SystemExit('Exact current native-generated Web fixtures unavailable')
   time.sleep(2)
  # Reference six genuine generated music cases from the same frozen source.
  run('mute',root/'web/tests/test_completion_mute.py','--dist',dist,'--fixtures',Path(mute['directory']),'--browser',chrome,'--out',out/'mute')
  wasm=hashlib.file_digest((dist/'index.wasm').open('rb'),'sha256').hexdigest()
  run('rooms',root/'web/tests/test_completion_rooms.py','--dist',dist,'--out',rooms['root'],'--browser','chrome','--sha',a.sha,'--wasm',wasm)
assert sha()==a.sha
sys.exit(not rows or any(r['returncode'] for r in rows))
