"""Rerun the real native CJK overlay check with exact objects from this build.
This never opens a window or modifies the live player profile.
"""
import argparse,json,os,subprocess,sys,tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import include_digest,file_digest

def main():
    root=Path(__file__).resolve().parents[1]
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--objects',type=Path,default=root/'work/codex-build')
    ap.add_argument('--output',type=Path,default=root/'work/cjk-ui-retest')
    arg=ap.parse_args()
    cache=arg.objects.resolve();out=arg.output.resolve();out.mkdir(parents=True,exist_ok=True)
    profile=json.loads((cache/'compile-profile.json').read_text('utf8'))
    cfg=profile['configuration'];gcc=Path(cfg['compiler']['path'])
    if include_digest(root)!=cfg['includes'] or not gcc.is_file():
        raise SystemExit('the native object cache is not from this checkout')
    objs=[]
    for src in game_sources(root):
        key=src.relative_to(root).as_posix()
        obj=cache/(key.replace('/','_')+'.o')
        if profile['sources'].get(key)!=file_digest(src) or not obj.is_file():
            raise SystemExit('native source/object mismatch: '+key)
        objs.append(obj)
    res=out/'resources.o'
    subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,check=True)
    exe=out/'cjk-overlay.exe'
    subprocess.run([gcc,*cfg['flags'],'tests/test_cjk_overlay_native.c',*objs,res,
        '-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=CjkRows',
        '-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,check=True)
    for zh,gpu in [(1,0),(1,1),(0,0)]:
        wd=out/f'{zh}-{gpu}';wd.mkdir(exist_ok=True)
        home=Path(tempfile.mkdtemp(prefix='profile-',dir=wd))
        env=dict(os.environ,CANITY_DATA_DIR=str(home),CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',
            APPDATA=str(home),LOCALAPPDATA=str(home),CANITY_AUDIO='off',CANITY_DEPTH_MODE='combine' if gpu else 'cpu')
        proc=subprocess.run([exe,str(zh),str(gpu)],cwd=wd,env=env,capture_output=True,timeout=40)
        log=proc.stdout+proc.stderr;(wd/'receipt.txt').write_bytes(log)
        print(zh,gpu,proc.returncode,log.decode('utf8','replace'))
        if proc.returncode:sys.exit(proc.returncode)
if __name__=='__main__':main()
