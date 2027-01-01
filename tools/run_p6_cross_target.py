"""Cross-lane tests on a frozen merged native candidate; no real saves or foreground input.

Build native production cache using tools/build_validate.py first. The exact source
digest, header digest, and commit are checked before any link; don't run in parallel
with recompilation or another worktree. All outputs go under the specified evidence directory.
"""
import argparse,json,os,subprocess,tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import include_digest,file_digest
ap=argparse.ArgumentParser();ap.add_argument('--out',required=True,type=Path);a=ap.parse_args()
root=Path(__file__).resolve().parents[1];out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
cache=root/'work/codex-build';info=json.loads((cache/'compile-profile.json').read_text('utf8'))
cfg=info['configuration'];gcc=Path(cfg['compiler']['path'])
if include_digest(root)!=cfg['includes']:raise SystemExit('Rebuild candidate headers before testing.')
sources=game_sources(root);objs=[]
for p in sources:
  key=p.relative_to(root).as_posix();obj=cache/(key.replace('/','_')+'.o')
  if file_digest(p)!=info['sources'].get(key) or not obj.is_file():raise SystemExit('Rebuild '+key)
  objs.append(obj)
sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip()
rsp=out/'cross.rsp';rsp.write_text('\n'.join('"'+str(p).replace(chr(92),'/')+'"' for p in objs))
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
res=out/'resources.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],check=True,cwd=root,env=env)
failed=False
for name,args in [('station',[[]]),('portal',[[]]),('cold',[['write'],['claim'],['read']])]:
  exe=out/('cross-'+name+'.exe')
  subprocess.run([gcc,*cfg['flags'],'tests/test_p6_cross_'+name+'.c','@'+str(rsp),res,
    '-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
  home=Path(tempfile.mkdtemp(prefix='p6-cross-'+name+'-',dir=out))
  e=dict(env,CANITY_DATA_DIR=str(home),CANITY_DATA_DIR_AUTO='0',APPDATA=str(home),LOCALAPPDATA=str(home),CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='cpu')
  log=[('source '+sha+'\n').encode()]
  for cmd in args:
    result=subprocess.run([exe,*cmd],cwd=home,env=e,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=150)
    log.append(result.stdout);print(name,*cmd,result.stdout.decode('utf8','replace'),flush=True)
    if result.returncode:failed=True;break
  (out/(name+'-'+sha[:8]+'.log')).write_bytes(b'\n'.join(log))
raise SystemExit(failed)
