"""Production-linked native P6 parity groups, isolated and content-verified.
No source edits, no user saves, no publish. Target exact frozen checkout.
"""
from pathlib import Path
import argparse,json,os,sys,subprocess,tempfile
from build_sources import game_sources
from build_cache import file_digest,include_digest
p=argparse.ArgumentParser();p.add_argument('--tree',type=Path,required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--sha',required=True);p.add_argument('--gcc',type=Path,required=True);p.add_argument('--only',action='append',choices=['flight','effect','player','visual','mixed','owner']);p.add_argument('--mixed-source',type=Path);a=p.parse_args()
t=a.tree.resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=False);gcc=a.gcc.resolve();cache=t/'work/codex-build';profile=json.loads((cache/'compile-profile.json').read_text(encoding='utf8'));sources=game_sources(t)
def rev():return subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip()
assert rev()==a.sha and profile['configuration']['includes']==include_digest(t)
assert all(profile['sources'].get(s.relative_to(t).as_posix())==file_digest(s) for s in sources)
objs=[cache/(s.relative_to(t).as_posix().replace('/','_')+'.o') for s in sources];assert all(o.is_file() for o in objs)
obj_ids={o.name:file_digest(o) for o in objs};(out/'objects.sha256.json').write_text(json.dumps(obj_ids,indent=2))
rsp=out/'objects.rsp';rsp.write_text('\n'.join('"'+o.as_posix()+'"' for o in objs))
base_env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
basewrap=['PlatFocused','PlatShowCursor','PlatSetCapture','PlatSetCursorPos'];keywrap=basewrap+['PlatMinimized','PlatKeyDown'];res=t/'res/canity_res.o'
rows=[]
def link(name,src,wrap,resourced=True):
 assert rev()==a.sha
 exe=out/(name+'.exe');cmd=[gcc,*profile['configuration']['flags'],'-Itests',src,'@'+str(rsp)]
 if resourced:cmd.append(res)
 cmd+=['-Wl,'+','.join('--wrap='+x for x in wrap),'-lgdi32','-luser32','-lwinmm','-o',exe]
 with (out/(name+'-build.log')).open('wb') as f:subprocess.run(cmd,cwd=t,env=base_env,stdout=f,stderr=subprocess.STDOUT,check=True)
 return exe,src

def run(name,program,args,folder=None,extra=None):
 assert rev()==a.sha
 exe,src=program
 if folder is None:folder=Path(tempfile.mkdtemp(dir=out,prefix='isolated-'+name+'-'))
 folder.mkdir(parents=True,exist_ok=True)
 env=dict(base_env,CANITY_DATA_DIR=str(folder),APPDATA=str(folder),LOCALAPPDATA=str(folder),USERPROFILE=str(folder),CANITY_DATA_DIR_AUTO='0',CANITY_PLAN20_PROFILE='0',CANITY_AUDIO='off');env.update(extra or {})
 q=subprocess.run([exe,*args],cwd=folder,env=env,capture_output=True,timeout=180);path=out/(name+'.log');path.write_bytes(q.stdout+q.stderr)
 row=dict(case=name,returncode=q.returncode,source_sha=file_digest(src),exe_sha=file_digest(exe),log=str(path),log_sha=file_digest(path),profile=str(folder));rows.append(row);print(row,flush=True)
 (out/'receipt.json').write_text(json.dumps(dict(git=a.sha,groups=rows),indent=2),encoding='utf8')
 return q.returncode==0

tests=t/'tests';groups=a.only or ['flight','effect','player','visual','owner']
if 'flight' in groups:
 x=link('flight',tests/'test_p6_station_flights.c',keywrap)
 run('flight-matrix',x,['matrix'])
 run('flight-wall',x,['wall'])
 for region in ['entry','maze','seal']:
  profile_dir=Path(tempfile.mkdtemp(dir=out,prefix='isolated-flight-'+region+'-'))
  if run(region+'-write',x,[region+'-write'],profile_dir):run(region+'-read',x,['read'],profile_dir)
if 'effect' in groups:
 run('effect',link('effect',tests/'test_p6_station_effects.c',basewrap),[])
if 'owner' in groups:
 prog=link('owner',tests/'test_p6_station_effect_owner.c',basewrap+['MapValidate'])
 run('owner-success',prog,['0']);run('owner-rollback',prog,['1'])
 prog=link('owner-epoch',tests/'test_p6_collapse_station_epoch.c',basewrap+['MapValidate'])
 for mode in ['0','1','2']:run('owner-epoch-'+mode,prog,[mode])
if 'player' in groups:
 run('player',link('player',tests/'test_p6_portal_player.c',basewrap),[])
if 'visual' in groups:
 wraps=['PlatFocused','PlatMinimized','PlatKeyDown','PlatWindowSize','PlatShowCursor']
 prog=link('visual',tests/'test_p6_station_effect_visual.c',wraps)
 run('visual-cpu',prog,['0'],extra={'CANITY_DEPTH_MODE':'cpu'})
 run('visual-combine',prog,['1'],extra={'CANITY_DEPTH_MODE':'combine'})
 prog=link('visual-portable',tests/'test_p6_station_effect_visual.c',wraps,False)
 run('visual-portable',prog,['2'])
if 'mixed' in groups:
 src=a.mixed_source.resolve() if a.mixed_source else tests/'test_p6_parity_mixed.c'
 prog=link('mixed',src,keywrap);d=Path(tempfile.mkdtemp(dir=out,prefix='isolated-mixed-'))
 for i in range(3):
  if not run('mixed-'+str(i),prog,[str(i)],d):break
assert obj_ids=={o.name:file_digest(o) for o in objs} and rev()==a.sha
expected=sum({'flight':8,'effect':1,'player':1,'visual':3,'mixed':3,'owner':5}[g] for g in groups)
assert len(rows)==expected and all(x['returncode']==0 for x in rows)
