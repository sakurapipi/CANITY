"""Compare actual same-machine, same-seed native architecture. No game window or user saves.
Usage: py tools/verify_environment_native.py --baseline <94807d3-checkout> --output <evidence>
Runs from this checkout; optional --objects <baseline work/codex-build> reuses unchanged modules.
"""
from pathlib import Path
import argparse,concurrent.futures,hashlib,json,os,shutil,subprocess,sys
from build_sources import game_sources

def sha(p): return hashlib.sha256(p.read_bytes()).hexdigest()
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--build',choices=['baseline','candidate','both'],default='both')
    ap.add_argument('--baseline',required=True,type=Path);ap.add_argument('--objects',type=Path)
    ap.add_argument('--output',required=True,type=Path)
    a=ap.parse_args();base=a.baseline.resolve();candidate=Path(__file__).resolve().parents[1];out=a.output.resolve();out.mkdir(exist_ok=True,parents=True)
    def invoke(cmd,cwd,env):
        subprocess.run(list(map(str,cmd)),cwd=cwd,env=env,check=True)
    gcc=Path(os.environ.get('CANITY_GCC') or shutil.which('gcc') or 'gcc');env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
    flags=['-std=c99','-Wall','-Wextra','-Werror','-O2','-DCANITY_LOCAL_RENEWAL=1','-DCANITY_LOCAL_HORROR2=1']
    proof={}
    for name,src in [('baseline',base),('candidate',candidate)]:
        if a.build!='both' and a.build!=name:continue
        folder=out/name;folder.mkdir(exist_ok=True);private=folder/'depth-test-profile';private.mkdir(exist_ok=True)
        e={**env,**{k:str(private) for k in ('LOCALAPPDATA','APPDATA','USERPROFILE','CANITY_SAVE_DIR','CANITY_DATA_DIR')},'CANITY_DATA_DIR_AUTO':'0','CANITY_PLAN20_PROFILE':'0','CANITY_DEPTH_LOCAL':'1','CANITY_GPU_WALL_PREVIEW':'1','CANITY_GPU_WALL_TEST_LOG':'1'}
        def cc(source):
            rel=source.relative_to(src);key=rel.as_posix()
            if a.objects and key!='src/platform/plat_win32.c' and sha(base/rel)==sha(source):
                ob=a.objects/('_'.join(rel.parts)+'.o')
                if ob.exists():return ob
            ob=folder/('_'.join(rel.parts)+'.o')
            invoke([gcc,'-Iinclude',*flags,'-c',source,'-o',ob],src,e);return ob
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            objects=list(pool.map(cc,[p for p in game_sources(src) if p!=src/'src/render.c']))
        rc=folder/'resources.o'
        invoke([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',rc],src,e)
        exe=folder/'environment.exe'
        invoke([gcc,'-Iinclude',*flags,'-DCANITY_ENV_RENDER_SOURCE="'+(src/'src/render.c').as_posix()+'"',candidate/'tests/test_environment_native.c',*objects,rc,'-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-lgdi32','-luser32','-lwinmm','-o',exe],src,e)
        with (folder/'native.log').open('wb') as log_file:
            p=subprocess.run([str(exe)],cwd=folder,env=e,stdout=log_file,stderr=subprocess.STDOUT,timeout=250)
        log=(folder/'native.log').read_text(encoding='utf8',errors='replace').splitlines();print(name,log[-3:],flush=True)
        if p.returncode:raise SystemExit(p.returncode)
        proof[name]=[s for s in log if s.startswith('grid ')]
        if len(proof[name])!=28 or len(list(folder.glob('*.ppm')))!=56:raise RuntimeError('incomplete native matrix')
    if a.build!='both':return
    if proof['baseline']!=proof['candidate']:raise RuntimeError('map or topology changed')
    print('PASS: 28 identical map layouts/metadata and 112 paired native frames')
if __name__=='__main__':main()
