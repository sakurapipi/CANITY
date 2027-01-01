"""Dedicated, production-linked P1-14 receipts; all directories disposable.
The write/read stages are independent processes, not merely in-memory restore."""
import argparse,os,subprocess,sys,tempfile,json
from pathlib import Path
from build_sources import game_sources
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',type=Path,required=True);a=p.parse_args()
root=Path(__file__).resolve().parents[1];t=a.tree.resolve();out=a.out.resolve();out.mkdir(parents=True)
gcc=a.gcc.resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
rsp=out/'objects.rsp';rsp.write_text('\n'.join('"'+(t/'work/codex-build'/(s.relative_to(t).as_posix().replace('/','_')+'.o')).as_posix()+'"' for s in game_sources(t)))
exe=out/'achievement.exe'
subprocess.run([gcc,'-std=c99','-O2','-Iinclude','-Itests',root/'tests/test_p6_achievements.c','@'+str(rsp),t/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=t,env=env,check=True)
res=[]
for seq in [[0],[1],[2],[3],[4],[5],[6,7],[8,9],[10]]:
 tmp=Path(tempfile.mkdtemp(prefix='receipt-',dir=out))
 e=dict(env,CANITY_DATA_DIR=str(tmp),APPDATA=str(tmp),LOCALAPPDATA=str(tmp),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',CANITY_AUDIO='off')
 for n in seq:
  q=subprocess.run([exe,str(n)],cwd=tmp,env=e,capture_output=True,timeout=60)
  log=(q.stdout+q.stderr).decode('utf8','replace');(out/f'case-{n}.log').write_text(log,encoding='utf8')
  res.append(dict(case=n,exit=q.returncode,log=log.strip()));print(res[-1],flush=True)
  if q.returncode:break
(out/'report.json').write_text(json.dumps(res,indent=2),encoding='utf8')
sys.exit(len(res)!=11 or any(r['exit'] for r in res))
