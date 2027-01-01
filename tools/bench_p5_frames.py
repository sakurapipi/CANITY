"""Offscreen percentile regression, not FPS claims: CPU RenderFrame elapsed includes
synchronous work (Combine where available), not compositor or monitor scanout.
Alternate arm order on consecutive rounds. Preserve unmatched seeds/geometry."""
from pathlib import Path
import argparse,hashlib,csv,json,os,shutil,statistics,subprocess,tempfile,math,sys
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,action='append',required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',required=True);p.add_argument('--rounds',type=int,default=2);a=p.parse_args()
out=a.out.resolve()
if out.exists() or not 1<=len(a.tree)<=2 or not 1<=a.rounds<=6:raise SystemExit('Fresh output and 1-2 trees required')
out.mkdir(parents=True);gcc=Path(a.gcc).resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH']);arms=[]
for i,t in enumerate(a.tree):
    t=t.resolve();cache=t/'work/codex-build';o=[cache/(f.relative_to(t).as_posix().replace('/','_')+'.o') for f in game_sources(t)]
    if not all(f.is_file() and f.stat().st_size for f in o):raise SystemExit('build trees before bench')
    rsp=out/(f'arm{i}.rsp');rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in o))
    exe=out/f'arm{i}.exe';src=ROOT/'tests/test_p5_frames.c'
    subprocess.run([gcc,'-std=c99','-O2','-Iinclude','-Itests',src,'@'+str(rsp),t/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lwinmm','-luser32','-lgdi32','-o',exe],cwd=t,env=env,check=True)
    arms.append(dict(tree=str(t),sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip(),exe=str(exe),hash=hashlib.sha256(exe.read_bytes()).hexdigest()))
records=[];by={};identity={};fail=[]
with (out/'raw.csv').open('w',newline='') as f:
 w=csv.writer(f);w.writerow(['arm','backend','scene','round','frame','ms'])
 for s in range(4):
  for g in (0,1):
   for rd in range(a.rounds):
    for i in (list(range(len(arms))) if rd%2==0 else list(reversed(range(len(arms))))):
     with tempfile.TemporaryDirectory(dir=out,prefix='p5-frames-') as tmp:
      e=dict(env,CANITY_DATA_DIR=tmp,CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='1',APPDATA=tmp,LOCALAPPDATA=tmp,CANITY_DEPTH_MODE='combine' if g else 'cpu',CANITY_AUDIO='off')
      result=subprocess.run([arms[i]['exe'],str(s),str(g)],cwd=tmp,env=e,capture_output=True,timeout=120)
     lines=result.stdout.decode('utf8','replace').splitlines();sig=next((ln for ln in lines if ln.startswith('SCENE ')),None)
     values=[float(ln.split()[2]) for ln in lines if ln.startswith('FRAME ')]
     key=(i,g,s)
     if result.returncode or not sig or len(values)!=60:
      fail.append(dict(arm=i,gpu=g,scene=s,round=rd,code=result.returncode,log=(result.stdout+result.stderr).decode('utf8','replace')[-600:]));continue
     identity.setdefault(key,set()).add(sig);by.setdefault(key,[]).extend(values)
     for n,x in enumerate(values):w.writerow([i,g,s,rd,n,x])
     f.flush()
for (i,g,s),arr in by.items():
 v=sorted(arr);n=len(v);q=lambda z:v[math.ceil(n*z)-1]
 same=all(identity.get((aidx,g,s),set())==identity[(i,g,s)] and len(identity[(i,g,s)])==1 for aidx in range(len(arms)))
 records.append(dict(arm=i,backend=['cpu','combine'][g],scene=['flood-water','smoke','F8-console','wheel'][s],n=n,p50=q(.5),p95=q(.95),p99=q(.99),one_percent_low_equivalent=1000/statistics.mean(v[-math.ceil(n*.01):]),comparable=same,identity=sorted(identity[(i,g,s)])))
(out/'frames.json').write_text(json.dumps(dict(arms=arms,records=records,failures=fail),indent=2));print('arms',len(arms),'scenes with data',len(records),'failed blocks',len(fail))
sys.exit(bool(fail))
