"""Link targeted checks to the exact previously built native game objects.
Every child receives a new scratch profile; no actual player data. The caller
freezes source SHA for this run; refuses stale source or include signatures."""
import argparse,hashlib,json,os,subprocess,sys,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--sha',required=True);p.add_argument('--only',action='append');a=p.parse_args()
t=a.tree.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
sys.path.insert(0,str(t/'tools'));from build_sources import game_sources
from build_cache import file_digest,include_digest,tool_identity
def sha():return subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip()
if sha()!=a.sha:raise SystemExit('Wrong source revision')
cache=t/'work/codex-build';profile=json.loads((cache/'compile-profile.json').read_text('utf8'));cfg=profile['configuration'];gcc=Path(cfg['compiler']['path'])
if cfg['includes']!=include_digest(t) or cfg['compiler']!=tool_identity(str(gcc)):raise SystemExit('Stale include/compiler signature')
objects=[]
for src in game_sources(t):
    key=src.relative_to(t).as_posix();obj=cache/(key.replace('/','_')+'.o')
    if not obj.is_file() or profile['sources'][key]!=file_digest(src):raise SystemExit('Stale source object: '+key)
    objects.append(obj)
rsp=out/'objects.rsp';rsp.write_text('\n'.join('"'+q.as_posix()+'"' for q in objects))
res=t/'res/canity_res.o'
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
basewrap='PlatFocused PlatShowCursor PlatSetCapture PlatSetCursorPos'
# Each test's declared wraps match its intended native harness. Cases requiring
# fault injection explicitly list wrappers. Never wrap production validation.
tests=[
 ('station','test_p6_station.c',basewrap,[[]]),
 ('station-departures','test_p6_station_departure.c',basewrap,[[str(out/'departures.csv')]]),
 ('station-visual','test_p6_station_visual.c',basewrap,[['0'],['1'],['2']]),
 ('field-orders','test_p6_field_order.c',basewrap,[[]]),
 ('world-geometry','test_p6_world_geometry.c','PlatFocused', [['30','1',str(out/'geometry.csv')]]),
 ('world-txn','test_p6_world_transactions.c','PlatFocused GenerateLevel MapValidate Blocked AirResumeLayout AudioPlayWorld',[[]]),
 ('visual-atlas','test_p6_visual_native.c','PlatFocused PlatKeyDown PlatShowCursor PlatMinimized',[[]]),
 ('combat','test_p6_combat_native.c','',[[]]),
 ('p6-facility','test_p6_facility_native.c','',[[]]),
 ('field-surfaces','test_p6_field_surfaces.c',basewrap+' PlatWindowSize',[['0'],['1']]),
 ('combat-legacy','test_rc3_256_native.c','',[[]]),
 ('torch','test_p6_torch_native.c','',[['0'],['1'],['2']]),
 ('p5world','test_p5_world_native.c','PlatFocused',[[],[]]),
 ('p5input','test_p5_input_native.c','PlatFocused PlatKeyDown PlatShowCursor PlatMinimized',[[]]),
 ('p5walk','test_p5_world_walk.c','PlatFocused PlatKeyDown PlatShowCursor PlatMinimized',[[],[]]),
 ('shelf','test_p1_shelf.c',basewrap,[[]]),
 ('facilities','test_facilities260_native.c','PlatFocused',[[]]),
 ('cart','test_cart260_native.c','PlatFocused PlatMinimized PlatShowCursor PlatSetCapture PlatSetCursorPos',[[]]),
]
rows=[]
for tag,source,wrap,cases in tests:
  if a.only and tag not in a.only:continue
  exe=out/(tag+'.exe')
  args=[gcc,*cfg['flags'],'-Itests',*(['-DCANITY_P6_GEOMETRY=1'] if tag=='world-geometry' else []),t/'tests'/source,'@'+str(rsp),res,*['-Wl,--wrap='+w for w in wrap.split()],'-lgdi32','-luser32','-lwinmm','-o',exe]
  q=subprocess.run(args,cwd=t,env=env,capture_output=True)
  if q.returncode:
    e=(q.stdout+q.stderr).decode('utf8','replace');(out/(tag+'.compile.log')).write_text(e,encoding='utf8')
    rows.append(dict(test=tag,stage='compile',returncode=q.returncode));print(rows[-1],e[-700:],flush=True);continue
  for n,case in enumerate(cases):
    linked_exe=exe
    if (tag=='torch' and n==0) or (tag=='station-visual' and n==2):
        # Original production flat-path harness intentionally omits model
        # resources; retaining RCDATA would select CPU 3D, not flat.
        linked_exe=out/(tag+'-portable.exe')
        flat=[linked_exe if q==exe else q for q in args if q!=res]
        q=subprocess.run(flat,cwd=t,env=env,capture_output=True)
        if q.returncode:
            rows.append(dict(test=tag,case=n,stage='flat-link',returncode=q.returncode))
            (out/(tag+'-portable.compile.log')).write_bytes(q.stdout+q.stderr);continue
    tmp=Path(tempfile.mkdtemp(prefix='isolated-'+tag+'-',dir=out))
    e=dict(env,CANITY_DATA_DIR=str(tmp),CANITY_SAVE_DIR=str(tmp),APPDATA=str(tmp),LOCALAPPDATA=str(tmp),USERPROFILE=str(tmp),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='combine' if (tag=='torch' and n==2) or (tag in ('field-surfaces','station-visual') and n==1) else 'cpu')
    if tag in ('p5world','p5walk') and n==1:e['CANITY_P6_RECHECK']='1'
    try:r=subprocess.run([linked_exe,*case],cwd=tmp,env=e,capture_output=True,timeout=1800 if 'world' in tag else 300);log=r.stdout+r.stderr;rc=r.returncode
    except subprocess.TimeoutExpired as err:log=(err.stdout or b'')+(err.stderr or b'')+b'\nTIMED OUT';rc=124
    receipt=out/(tag+f'-{n}.log');receipt.write_bytes(log)
    rows.append(dict(test=tag,case=n,returncode=rc,log=str(receipt),sha256=hashlib.sha256(log).hexdigest()))
    print(tag,n,rc,log.decode('utf8','replace')[-400:],flush=True)
    (out/'report.json').write_text(json.dumps(dict(git=a.sha,rows=rows),indent=2),encoding='utf8')
if sha()!=a.sha:raise SystemExit('Source changed during regression')
sys.exit(any(r['returncode'] for r in rows))
