"""P5 gameplay acceptance, isolated per invocation; never uses installed saves."""
import argparse,os,subprocess,tempfile,sys,shutil
from pathlib import Path
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--gcc',required=True,type=Path);p.add_argument('--out',required=True,type=Path);p.add_argument('--jobs',default='2');a=p.parse_args()
gcc=a.gcc.resolve();out=a.out.resolve();out.mkdir(exist_ok=True,parents=True)
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
subprocess.run([sys.executable,'tools/run_cart260_target.py','--compile-only','--gcc',str(gcc),'--out',str(out),'--jobs',str(a.jobs)],cwd=root,env=env,check=True)
rsp=out/'growth.rsp';rsp.write_text('\n'.join('"'+(out/'obj'/(p.relative_to(root).as_posix().replace('/','_')+'.o')).as_posix()+'"' for p in game_sources(root)))
res=out/'growth.res.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,env=env,check=True)
exe=out/'growth.exe';subprocess.run([gcc,'-Iinclude','-std=c99','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1','tests/test_growth_p5.c','@'+str(rsp),res,'-Wl,--wrap=PlatFocused,--wrap=MakeFootstepNoise','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
prof=Path(tempfile.mkdtemp(prefix='growth-isolated-',dir=out));env.update({k:str(prof) for k in ['CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE']});env.update(CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',CANITY_PLAN20_PROFILE='1')
r=subprocess.run([exe],cwd=prof,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=240)
if r.returncode==0:shutil.copyfile(prof/'growth-prices.csv',out/'growth-prices.csv')
(out/'growth-receipt.log').write_bytes(r.stdout);print(r.stdout.decode('utf-8','replace'),flush=True)
if r.returncode:sys.exit(r.returncode)
trial=out/'growth-trials.exe'
subprocess.run([gcc,'-Iinclude','-std=c99','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1','tests/plan20_prototypes_native.c','@'+str(rsp),res,'-lgdi32','-luser32','-lwinmm','-o',trial],cwd=root,env=env,check=True)
from run_plan20_trials import isolated_env,has_arm_receipt
for arm in ('off','mismatch','ghost','rescue','economy'):
    directory,mode_env=isolated_env(prof,arm);env2=dict(env,**{k:v for k,v in mode_env.items() if k.startswith('CANITY_')})
    if 'CANITY_PLAN20_TRIAL' not in mode_env:env2.pop('CANITY_PLAN20_TRIAL',None)
    proc=subprocess.run([trial,arm],cwd=directory,env=env2,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=120)
    (out/('trial-'+arm+'.log')).write_bytes(proc.stdout);print(proc.stdout.decode('utf8','replace'),flush=True)
    if proc.returncode or not has_arm_receipt(arm,proc.stdout):sys.exit(1)
