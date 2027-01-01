"""T04/T08 native targeted build. No release file, user save, network or GUI access."""
import argparse,concurrent.futures,os,shutil,subprocess,tempfile
from pathlib import Path
from build_sources import game_sources
p=argparse.ArgumentParser()
p.add_argument('--gcc',default=shutil.which('gcc'))
p.add_argument('--prepare',action='store_true')
p.add_argument('--extra-include',action='append',default=[])
p.add_argument('--probe',help=argparse.SUPPRESS)
p.add_argument('--cache',type=Path)
a=p.parse_args()
if not a.gcc:p.error('missing --gcc')
root=Path(__file__).resolve().parents[1]
out=a.cache.resolve() if a.cache else (root/'work/p1_shelf')
out.mkdir(parents=True,exist_ok=True)
gcc=Path(a.gcc).resolve()
flags=['-std=c99','-Iinclude', *['-I'+i for i in a.extra_include],'-O1','-Wall','-Wextra','-Werror']
def call(cmd):subprocess.run([str(c) for c in cmd],cwd=root,check=True)
def obj(src):
    key=src.relative_to(root).as_posix().replace('/','_')
    o=out/(key+'.o');dep=out/(key+'.d')
    # gcc relative .d inputs + source timestamps; distinct private output per checkout.
    if o.exists() and dep.exists():
        refs=dep.read_text().replace('\\\n',' ').split(': ',1)[-1].split()
        if all((root/f).exists() and (root/f).stat().st_mtime_ns<o.stat().st_mtime_ns for f in refs):return o
    call([gcc,*flags,'-MMD','-MF',dep,'-MT','obj','-c',src,'-o',o]);return o
with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
    objs=list(pool.map(obj,game_sources(root)))
if not a.prepare:
    res=out/'game.res.o'
    call([gcc.with_name('windres.exe'),root/'res/canity.rc','-O','coff','-o',res])
    exe=out/'test_p1_shelf.exe'
    wraps='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos'
    call([gcc,*flags,'tests/test_p1_shelf.c',*([a.probe] if a.probe else []),*objs,res,wraps,'-lgdi32','-luser32','-lwinmm','-o',exe])
    profile=Path(tempfile.mkdtemp(prefix='isolated-',dir=out))
    env=dict(os.environ,CANITY_DATA_DIR=str(profile),APPDATA=str(profile),LOCALAPPDATA=str(profile),CANITY_AUDIO='off',CANITY_DATA_DIR_AUTO='0')
    with (out/'receipt.txt').open('wb') as log:
        r=subprocess.run([exe],cwd=profile,stdout=log,stderr=subprocess.STDOUT,env=env,timeout=1800)
    print((out/'receipt.txt').read_text('utf8',errors='replace')[-4000:])
    raise SystemExit(r.returncode)
