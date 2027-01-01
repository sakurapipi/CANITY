"""Build actual native P6 combat fixtures against production objects, with isolated saves."""
import argparse, os, subprocess, tempfile, sys
from pathlib import Path
from build_sources import game_sources
p=argparse.ArgumentParser();p.add_argument('--gcc',required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--jobs',type=int,default=3);a=p.parse_args()
root=Path(__file__).resolve().parents[1]; gcc=Path(a.gcc).resolve();out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
env=dict(os.environ, PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
subprocess.run([sys.executable,str(root/'tools/run_cart260_target.py'),'--gcc',str(gcc),'--out',str(out),'--jobs',str(a.jobs),'--compile-only'],check=True,cwd=root,env=env)
flags=['-std=c99','-Iinclude','-O2','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1']
objs=[out/'obj'/(p.relative_to(root).as_posix().replace('/','_')+'.o') for p in game_sources(root)]
rsp=out/'combat-link.rsp';rsp.write_text('\n'.join('"'+str(p).replace(chr(92),'/')+'"' for p in objs))
res=out/'resources.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,env=env,check=True)
prof=Path(tempfile.mkdtemp(prefix='p6-combat-',dir=out));env.update(CANITY_DATA_DIR=str(prof),CANITY_DATA_DIR_AUTO='0',APPDATA=str(prof),LOCALAPPDATA=str(prof),CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='cpu')
for test in ('test_p6_combat_native','test_p6_facility_native','test_rc3_256_native'):
  exe=out/(test+'.exe')
  subprocess.run([gcc,*flags,'tests/'+test+'.c','@'+str(rsp),res,'-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
  result=subprocess.run([exe],cwd=prof,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=240)
  (out/(test+'.log')).write_bytes(result.stdout);print(result.stdout.decode('utf8','replace'),flush=True)
  if result.returncode:sys.exit(result.returncode)

for mode in (0,1,2):
  exe=out/('p6-torch-'+str(mode)+'.exe')
  subprocess.run([gcc,*flags,'tests/test_p6_torch_native.c','@'+str(rsp),*([res] if mode else []),'-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
  wd=out/('torch-'+str(mode));wd.mkdir(exist_ok=True)
  e=dict(env,CANITY_DEPTH_MODE='combine' if mode==2 else 'cpu')
  result=subprocess.run([exe,str(mode)],cwd=wd,env=e,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180)
  (wd/'render.log').write_bytes(result.stdout);print(result.stdout.decode('utf8','replace'),flush=True)
  if result.returncode:sys.exit(result.returncode)
