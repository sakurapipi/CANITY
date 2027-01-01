"""Controlled ordinary-box route, not natural player extraction or facility adoption.
Each fixed seed uses the same box-index order and actual motion/held interaction.
A candidate placed beyond reach remains a recorded miss; no seed substitution."""
from pathlib import Path
import argparse,json,os,statistics,subprocess,tempfile,sys
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--old',type=Path,required=True);p.add_argument('--new',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--gcc',required=True);a=p.parse_args()
out=a.out.resolve()
if out.exists():raise SystemExit('fresh output required')
out.mkdir(parents=True)
gcc=Path(a.gcc).resolve();e=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH']);rows=[]
for idx,tree in enumerate((a.old.resolve(),a.new.resolve())):
 obj=[tree/'work/codex-build'/(f.relative_to(tree).as_posix().replace('/','_')+'.o') for f in game_sources(tree)]
 rsp=out/(str(idx)+'.rsp');rsp.write_text('\n'.join('"'+x.as_posix()+'"' for x in obj))
 exe=out/(str(idx)+'.exe')
 subprocess.run([gcc,'-std=c99','-Wall','-Wextra','-Werror','-Iinclude','-Itests',ROOT/'tests/test_p5_controlled_economy.c','@'+str(rsp),tree/'res/canity_res.o','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused','-lwinmm','-luser32','-lgdi32','-o',exe],cwd=tree,env=e,check=True)
 for num in range(16):
  floor=num%8+1;seed=26005800+num
  with tempfile.TemporaryDirectory(dir=out) as d:
   r=subprocess.run([exe,str(seed),str(floor)],cwd=d,env=dict(e,CANITY_DATA_DIR=d,APPDATA=d,LOCALAPPDATA=d,CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off'),capture_output=True,timeout=40,check=True)
  ln=next(x for x in r.stdout.decode('utf8','replace').splitlines() if x.startswith('ECON '))
  rows.append(dict(arm=idx,**{k:int(v) for k,v in (word.split('=') for word in ln.split()[1:])}))
pairs=[(r,rows[i+16]) for i,r in enumerate(rows[:16])]
matched=[(r,s) for r,s in pairs if r['locations']==s['locations'] and r['mask']==s['mask']]
summary=dict(sample_floor_runs=16,matched_locations_and_actual_open_mask=len(matched),matched_p4_delta=sum(r['walletDelta'] for r,s in matched),matched_p5_delta=sum(s['walletDelta'] for r,s in matched),actual_success_by_arm=[sum(r['opened'] for r in rows if r['arm']==i) for i in (0,1)],scope='wallet change during up to three ordinary unlocked non-fuse containers; not lifetime profit, bank settlement, or human balance')
(out/'report.json').write_text(json.dumps(dict(summary=summary,rows=rows),indent=2));print(summary)
