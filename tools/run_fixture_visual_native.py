"""Run fixture generation / renderer receipts from a matching native build."""
import argparse,json,os,subprocess,tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import file_digest,include_digest

def main():
    root=Path(__file__).resolve().parents[1]
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--objects',type=Path,default=root/'work/codex-build')
    ap.add_argument('--output',type=Path,default=root/'work/fixture-visual')
    ap.add_argument('--export-saves',action='store_true',help='require protected fixture saves for Web import')
    args=ap.parse_args()
    cache=args.objects.resolve();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    p=json.loads((cache/'compile-profile.json').read_text('utf8'));cfg=p['configuration'];gcc=Path(cfg['compiler']['path'])
    if cfg['includes']!=include_digest(root):
        raise SystemExit('native cache header digest mismatch')
    objects=[]
    for src in game_sources(root):
        key=src.relative_to(root).as_posix();obj=cache/(key.replace('/','_')+'.o')
        if not obj.is_file() or p['sources'].get(key)!=file_digest(src):
            raise SystemExit('native cache source mismatch: '+key)
        objects.append(obj)
    exe=out/'fixture.exe';res=out/'resources.o'
    subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],cwd=root,check=True)
    subprocess.run([gcc,*cfg['flags'],'-DWITH_NICHE_GEOMETRY','tests/test_fixture_generated_visual.c',
        *objects,res,'-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos',
        '-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,check=True)
    geom=out/'geometry.exe'
    subprocess.run([gcc,*cfg['flags'],'tests/test_fixture_visual_geometry.c','-o',geom],cwd=root,check=True)
    subprocess.run([geom],cwd=out,check=True)
    for gpu in (0,1):
        wd=out/('combine' if gpu else 'cpu');wd.mkdir(exist_ok=True)
        home=Path(tempfile.mkdtemp(prefix='profile-',dir=wd))
        env=dict(os.environ,CANITY_DEPTH_MODE='combine' if gpu else 'cpu',CANITY_DATA_DIR=str(home),
            CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',APPDATA=str(home),LOCALAPPDATA=str(home),CANITY_AUDIO='off')
        cmd=[exe,str(gpu),'10']
        if args.export_saves and not gpu:cmd+=['save']
        proc=subprocess.run(cmd,cwd=wd,env=env,capture_output=True,timeout=100)
        log=proc.stdout+proc.stderr;(wd/'receipt.txt').write_bytes(log)
        print(wd,log.decode('utf8','replace'),flush=True)
        if proc.returncode:raise SystemExit(proc.returncode)
if __name__=='__main__':main()
