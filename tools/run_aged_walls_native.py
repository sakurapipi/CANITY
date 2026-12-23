"""Compile and compare same-scene native wall finishes; no displayed application.
Usage: CANITY_GCC=... python tools/run_aged_walls_native.py
Set CANITY_WALL_OBJECTS to an existing object directory ONLY when its non-render
sources and headers match the fixture checkout; otherwise they are built locally.
"""
from pathlib import Path
import os,subprocess,tempfile,shutil,sys,concurrent.futures
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
out=Path(os.environ.get('CANITY_WALL_QA_OUTPUT',str(Path(tempfile.gettempdir())/'canity-aged-walls'))).resolve()
out.mkdir(parents=True,exist_ok=True)
gcc=os.getenv('CANITY_GCC') or shutil.which('gcc')
if not gcc: raise SystemExit('Set CANITY_GCC to a MinGW gcc')
env={**os.environ,'PATH':str(Path(gcc).parent)+os.pathsep+os.getenv('PATH','')}
flags=['-Iinclude','-std=c99','-Wall','-Wextra','-Werror','-O2']
def run(args,cwd,e):
    subprocess.run([str(i) for i in args],cwd=cwd,env=e,check=True)
sources=[Path(f) for f in game_sources(root) if Path(f).resolve()!=root/'src/render.c']
if 'CANITY_WALL_OBJECTS' in os.environ:
    objdir=Path(os.environ['CANITY_WALL_OBJECTS']).resolve()
    def find(f):
        items=list(objdir.glob(f.stem+'-*.o'))
        if len(items)!=1:raise RuntimeError('Missing or ambiguous compiled source: '+f.name)
        return items[0]
    objects=[find(f) for f in sources]
else:
    objdir=out/'obj';objdir.mkdir(exist_ok=True)
    def comp(f):
        dest=objdir/(f.stem+'.o')
        run([gcc,*flags,'-c',f,'-o',dest],root,env)
        return dest
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:objects=list(pool.map(comp,sources))
windres=Path(gcc).with_name('windres.exe');rc=out/'walls_res.o';run([windres,'res/canity.rc','-O','coff','-o',rc],root,env)
for label in ['baseline','candidate']:
    folder=out/label;folder.mkdir(exist_ok=True)
    exe=folder/'walls.exe'
    run([gcc,*flags,*(['-DCANITY_WALL_BASELINE'] if label=='baseline' else []),'tests/test_aged_wall_native.c',*objects,rc,'-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-o',exe],root,env)
    prof=folder/'depth-test-isolated';prof.mkdir(exist_ok=True)
    e={**env,**{v:str(prof) for v in ['CANITY_DATA_DIR','CANITY_SAVE_DIR','LOCALAPPDATA','APPDATA','USERPROFILE']},'CANITY_DATA_DIR_AUTO':'0','CANITY_PLAN20_PROFILE':'0','CANITY_DEPTH_LOCAL':'1'}
    p=subprocess.run([str(exe)],env=e,cwd=folder,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180)
    (folder/'walls.log').write_bytes(p.stdout);print(p.stdout.decode('utf8','replace'),flush=True)
    if p.returncode:sys.exit(p.returncode)
