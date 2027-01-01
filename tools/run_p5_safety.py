"""Run the P5 bank, calibration and tuner paths with disposable saves. No player profile."""
import argparse,os,subprocess,tempfile,sys
from pathlib import Path
p=argparse.ArgumentParser()
p.add_argument('--gcc',required=True,type=Path);p.add_argument('--out',required=True,type=Path);p.add_argument('--jobs',default=3,type=int)
a=p.parse_args();root=Path(__file__).resolve().parents[1];out=a.out.resolve();out.mkdir(parents=True,exist_ok=True)
gcc=a.gcc.resolve();env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
subprocess.run([sys.executable,root/'tools/run_cart260_target.py','--gcc',gcc,'--out',out,'--jobs',str(a.jobs),'--compile-only'],check=True,env=env)
res=out/'safety-resource.o';subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,env=env,check=True)
rsp=out/'safety.rsp';rsp.write_text('\n'.join('"'+q.as_posix()+'"' for q in sorted((out/'obj').glob('*.o'))))
wraps='PlatFocused PlatMinimized PlatShowCursor PlatSetCapture PlatSetCursorPos GenerateLevel SaveGame MusicPrepareForCalibration MusicEndCalibration MusicCurrentScene MusicSetScene'.split()
exe=out/'safety-p5.exe'
subprocess.run([gcc,'-std=c99','-O2','-Iinclude','-Wall','-Wextra','-Werror','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_256_RC5=1','tests/test_p5_safety.c','@'+str(rsp),res,*['-Wl,--wrap='+w for w in wraps],'-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,env=env,check=True)
profile=Path(tempfile.mkdtemp(prefix='safety-slot-',dir=out));env.update(CANITY_DATA_DIR=str(profile),CANITY_DATA_DIR_AUTO='0',APPDATA=str(profile),LOCALAPPDATA=str(profile),CANITY_PLAN20_PROFILE='1',CANITY_AUDIO='off',CANITY_DEPTH_MODE='cpu')
run=subprocess.run([exe],cwd=profile,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180);(out/'safety-receipt.txt').write_bytes(run.stdout);print(run.stdout.decode('utf8','replace'));sys.exit(run.returncode)
