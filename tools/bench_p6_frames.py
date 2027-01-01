"""Offscreen percentile regression, not FPS claims: CPU RenderFrame elapsed includes
synchronous work (Combine where available), not compositor or monitor scanout.
Alternate arm order on consecutive rounds. Preserve unmatched seeds/geometry."""
from pathlib import Path
import argparse,hashlib,csv,json,os,shutil,statistics,subprocess,tempfile,math,sys
from build_sources import game_sources
from build_cache import file_digest,include_digest,tool_identity
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,action='append',required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',required=True);p.add_argument('--rounds',type=int,default=4);p.add_argument('--legacy-layout',action='store_true');p.add_argument('--scene',type=int,choices=range(6),action='append');a=p.parse_args()
out=a.out.resolve()
if out.exists() or not 1<=len(a.tree)<=2 or not 1<=a.rounds<=6:raise SystemExit('Fresh output and 1-2 trees required')
out.mkdir(parents=True);scenes=a.scene or list(range(6));gcc=Path(a.gcc).resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH']);arms=[]
for i,t in enumerate(a.tree):
    t=t.resolve();cache=t/'work/codex-build';sources=game_sources(t);profile=json.loads((cache/'compile-profile.json').read_text(encoding='utf8'));cfg=profile['configuration']
    if cfg['compiler']!=tool_identity(gcc) or cfg['includes']!=include_digest(t):raise SystemExit('Stale compile profile: '+str(t))
    if any(profile['sources'].get(f.relative_to(t).as_posix())!=file_digest(f) for f in sources):raise SystemExit('Stale source object: '+str(t))
    o=[cache/(f.relative_to(t).as_posix().replace('/','_')+'.o') for f in sources]
    if not all(f.is_file() and f.stat().st_size for f in o):raise SystemExit('build trees before bench')
    rsp=out/(f'arm{i}.rsp');rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in o))
    exe=out/f'arm{i}.exe';src=ROOT/'tests/test_p6_frames.c'
    subprocess.run([gcc,*cfg['flags'],'-Itests',src,'@'+str(rsp),t/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lpsapi','-lwinmm','-luser32','-lgdi32','-o',exe],cwd=t,env=env,check=True)
    arms.append(dict(tree=str(t),sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip(),exe=str(exe),hash=hashlib.sha256(exe.read_bytes()).hexdigest()))
records=[];by={};identity={};fail=[];peaks={};rounds={}
with (out/'raw.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['arm','backend','scene','round','frame','ms'])
 for s in scenes:
  for g in (0,1):
   for rd in range(a.rounds):
    for i in (list(range(len(arms))) if rd%2==0 else list(reversed(range(len(arms))))):
     with tempfile.TemporaryDirectory(dir=out,prefix='p5-frames-') as tmp:
      e=dict(env,CANITY_DATA_DIR=tmp,CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1',APPDATA=tmp,LOCALAPPDATA=tmp,CANITY_DEPTH_MODE='combine' if g else 'cpu',CANITY_AUDIO='off')
      result=subprocess.run([arms[i]['exe'],str(s),str(g),str(int(a.legacy_layout))],cwd=tmp,env=e,capture_output=True,timeout=120)
     lines=result.stdout.decode('utf8','replace').splitlines();sig=next((ln for ln in lines if ln.startswith('SCENE ')),None)
     values=[float(ln.split()[2]) for ln in lines if ln.startswith('FRAME ')]
     key=(i,g,s)
     peak=next((int(ln.split()[1]) for ln in lines if ln.startswith('PEAK_WS ')),0)
     if result.returncode or not sig or len(values)!=60 or not peak:
      fail.append(dict(arm=i,gpu=g,scene=s,round=rd,code=result.returncode,log=(result.stdout+result.stderr).decode('utf8','replace')[-600:]));continue
     peaks[key]=max(peaks.get(key,0),peak);rounds[i,g,s,rd]=sorted(values)[56];identity.setdefault(key,set()).add(sig);by.setdefault(key,[]).extend(values)
     for n,x in enumerate(values):w.writerow([i,g,s,rd,n,x])
     f.flush()
for (i,g,s),arr in by.items():
 v=sorted(arr);n=len(v);q=lambda z:v[math.ceil(n*z)-1]
 same=all(identity.get((aidx,g,s),set())==identity[(i,g,s)] and len(identity[(i,g,s)])==1 for aidx in range(len(arms)))
 records.append(dict(arm=i,backend=['cpu','combine'][g],scene=['flood-water','smoke','F8-console','wheel','visible-doorway-chase','long-help-menu'][s],n=n,peak_working_set_bytes=peaks[(i,g,s)],round_p95=[rounds.get((i,g,s,r)) for r in range(a.rounds)],p50=q(.5),p95=q(.95),p99=q(.99),one_percent_low_equivalent=1000/statistics.mean(v[-math.ceil(n*.01):]),comparable=same,identity=sorted(identity[(i,g,s)])))
warnings=[]
if len(arms)==2:
 for g in (0,1):
  for s in scenes:
   a0=identity.get((0,g,s),set());a1=identity.get((1,g,s),set())
   if len(a0)!=1 or a0!=a1:continue
   ratios=[rounds[1,g,s,r]/rounds[0,g,s,r] if (1,g,s,r) in rounds and (0,g,s,r) in rounds and rounds[0,g,s,r]>0 else 0 for r in range(a.rounds)]
   if any(ratios[j]>1.1 and ratios[j+1]>1.1 for j in range(len(ratios)-1)):warnings.append(dict(backend=g,scene=s,p95_ratios=ratios))
(out/'frames.json').write_text(json.dumps(dict(arms=arms,legacy_layout=a.legacy_layout,records=records,failures=fail,warnings=warnings),indent=2));print('arms',len(arms),'scenes with data',len(records),'failed blocks',len(fail))
sys.exit(bool(fail))
