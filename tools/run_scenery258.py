"""Run on a matching strict native build; explicitly isolated saves and receipts."""
from pathlib import Path
import os,sys,tempfile,subprocess,json
from build_sources import game_sources
from build_cache import file_digest,include_digest

root=Path(__file__).resolve().parents[1]
cache=root/"work/codex-build"; scan=root/"work/scenery258";scan.mkdir(exist_ok=True,parents=True)
p=json.loads((cache/"compile-profile.json").read_text("utf8")); cfg=p["configuration"]
if cfg['includes']!=include_digest(root): raise SystemExit("stale headers")
sources=game_sources(root);objects=[]
for src in sources:
    key=src.relative_to(root).as_posix()
    if p['sources'].get(key)!=file_digest(src): raise SystemExit("stale source: "+key)
    objects.append(cache/(key.replace('/','_')+'.o'))
gcc=Path(cfg['compiler']['path']);resource=scan/'resources.o'
subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',resource],cwd=root,check=True)
failures=[]
for name in ('native','views'):
    exe=scan/(name+'.exe')
    subprocess.run([gcc,*cfg['flags'],f'tests/test_scenery258_{name}.c',*objects,resource,
       '-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos',
       '-lgdi32','-luser32','-lwinmm','-o',exe],cwd=root,check=True)
    for gpu in ((0,1) if name=='views' else (0,)):
        sid=name+('-combine' if gpu else '-cpu')
        wd=scan/sid;wd.mkdir(exist_ok=True)
        profile=tempfile.mkdtemp(dir=wd,prefix='testslot-')
        env=dict(os.environ,APPDATA=profile,LOCALAPPDATA=profile,CANITY_DATA_DIR=profile,CANITY_DATA_DIR_AUTO='0',
                 CANITY_AUDIO='off',CANITY_PLAN20_PROFILE='1',CANITY_DEPTH_MODE='combine' if gpu else 'cpu')
        r=subprocess.run([exe,str(gpu)],cwd=wd,env=env,capture_output=True,timeout=300)
        data=r.stdout+r.stderr;(wd/'receipt.log').write_bytes(data);print(data.decode('utf8','replace'),flush=True)
        if r.returncode:failures.append((sid,r.returncode))
if failures:sys.exit(str(failures))
