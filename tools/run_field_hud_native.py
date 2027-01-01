"""Run the live-HUD native pixel probes headless, using only an isolated profile.
The off/fallback receipts isolate routing; physical_cpu/d3d11 use the actual native renderer."""
from pathlib import Path
import concurrent.futures,os,sys,subprocess,tempfile,hashlib,shutil
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'tools'))
from build_sources import game_sources
def run():
    cache=Path(os.environ.get('CANITY_HUD_QA_OUTPUT',str(Path(tempfile.gettempdir())/'canity-field-hud-native'))).resolve()
    cache.mkdir(exist_ok=True,parents=True)
    gcc=os.environ.get('CANITY_GCC') or shutil.which('gcc')
    if not gcc: raise SystemExit('Set CANITY_GCC to MinGW gcc')
    windres=os.environ.get('CANITY_WINDRES') or str(Path(gcc).with_name('windres.exe'))
    env=dict(os.environ);env['PATH']=str(Path(gcc).parent)+os.pathsep+env['PATH']
    profile=cache/'profile';profile.mkdir(exist_ok=True)
    env.update(LOCALAPPDATA=str(profile),APPDATA=str(profile),CANITY_DATA_DIR=str(profile),CANITY_SAVE_DIR=str(profile),USERPROFILE=str(profile), CANITY_DATA_DIR_AUTO='0', CANITY_PLAN20_PROFILE='0', CANITY_DEPTH_LOCAL='1')
    flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror']
    def cmd(args):
        p=subprocess.run(args,check=False,cwd=ROOT,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        if p.returncode:raise RuntimeError(p.stdout.decode('utf8','replace')+' '+str(args[-3:]))
        return p.stdout.decode('utf8','replace')
    # Cache separately from production and from other agents. Header contents
    # are part of the object identity, so no cross-revision false green.
    inc=hashlib.sha256()
    for f in sorted([*ROOT.glob('include/**/*.h'),*ROOT.glob('src/**/*.inc'),*ROOT.glob('src/**/*.h')]):
        inc.update(f.read_bytes())
    stamp=inc.hexdigest()+str(ROOT)+str(gcc)+' '.join(flags)
    sources=game_sources(ROOT)
    def cc(f):
        f=Path(f);tag=hashlib.sha256((stamp+str(f)).encode()+f.read_bytes()).hexdigest()[:16]
        o=cache/(f.stem+'-'+tag+'.o')
        if not o.exists():cmd([gcc,*flags,'-c',str(f),'-o',str(o)])
        return o
    with concurrent.futures.ThreadPoolExecutor(max_workers=int(os.getenv('CANITY_HUD_JOBS','4'))) as pool:
        objects=list(pool.map(cc,sources))
    rc=cache/'canity_field_res.o';cmd([windres,str(ROOT/'res/canity.rc'),'-O','coff','-o',str(rc)])
    if '--tree-only' in sys.argv:
        # Exercise the actual UI tree input handler with a fresh save, even
        # when cached objects are reused. Never read the player's profile.
        fresh=tempfile.mkdtemp(prefix='run-tree-',dir=cache)
        env.update(LOCALAPPDATA=fresh,APPDATA=fresh,USERPROFILE=fresh,CANITY_DATA_DIR=fresh,CANITY_SAVE_DIR=fresh)
        binary=cache/'run_tree_probe.exe'
        wraps=['PlatAcquireTarget','PlatShowCursor','PlatFocused','UiFitSettingLine','UiTrack','UiRoleText']
        cmd([gcc,*flags,'-DCANITY258_UI_READING','tests/test_tree_visual_native.c',*map(str,objects),str(rc),
             *[f'-Wl,--wrap={w}' for w in wraps],'-lgdi32','-luser32','-lwinmm','-o',str(binary)])
        output=subprocess.run([str(binary)],cwd=fresh,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        print(output.stdout.decode('utf8','replace'),end='',flush=True)
        if output.returncode:raise SystemExit(output.returncode)
        return
    syms='PlatFocused PlatKeyDown PlatShowCursor PlatSetCapture PlatCenterCursor PlatWindowSize PlatPresentFrame UiTrack UiDrawLiteralAtScale UiDrawFloatingText DrawTextWin PlatGpuWallRoute PlatGpuWallDisposition'.split()
    binary=cache/'field_probe.exe'
    cmd([gcc,*flags,'-DCANITY_FIELD_HUD_PROBE','tests/test_hud_captions_native.c',*map(str,objects),str(rc),*[f'-Wl,--wrap={s}' for s in syms],'-lgdi32','-luser32','-lwinmm','-o',str(binary)])
    failed=[]
    for route in ['cpu','combine','fallback','physical_cpu','d3d11']:
        for window in (['0','2'] if route in ('physical_cpu','d3d11') else ['0','1','2']):
            for lang in ['0','1']:
                d=cache/f'{route}-{window}-{lang}';d.mkdir(exist_ok=True)
                try:
                    capture=route in ("physical_cpu","d3d11")
                    output=cmd([str(binary),window,lang,str(d) if capture else "-",route])
                    print(route,output.strip(),flush=True)
                except RuntimeError as exc:
                    failed.append((route,window,lang)); print(str(exc)[:5000],flush=True)
    if failed:raise SystemExit(str(failed))
if __name__=='__main__':run()
