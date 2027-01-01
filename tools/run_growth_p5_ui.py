from pathlib import Path
import subprocess,sys,os,tempfile,shutil
root=Path(sys.argv[1]).resolve();gcc=Path(os.environ.get('CANITY_GCC') or shutil.which('gcc') or Path.home()/'.dsh/tools/w64devkit/bin/gcc.exe');out=Path(sys.argv[2]).resolve();rsp=Path(sys.argv[3]).resolve()
src=Path(sys.argv[4]).resolve();res=Path(sys.argv[5]).resolve();out.mkdir(exist_ok=True,parents=True)
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
exe=out/'ui-growth.exe'
subprocess.run([gcc,'-Iinclude','-Itests','-std=c99','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1',src,'@'+str(rsp),res,'-Wl,--wrap=PlatFocused','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
prof=Path(tempfile.mkdtemp(prefix='isolated-ui-',dir=out));env.update({k:str(prof) for k in ['CANITY_DATA_DIR','CANITY_SAVE_DIR','APPDATA','LOCALAPPDATA','USERPROFILE']});env.update(CANITY_DATA_DIR_AUTO='0',CANITY_AUDIO='off',CANITY_PLAN20_PROFILE='1')
r=subprocess.run([exe],cwd=prof,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=150)
(out/'ui-growth.log').write_bytes(r.stdout);print(r.stdout.decode('utf-8','replace'));sys.exit(r.returncode)