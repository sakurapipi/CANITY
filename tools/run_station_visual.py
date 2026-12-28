"""Capture CANITY station doors and an admitted follower in CPU and D3D11.
Run after tools/build_validate.py. No user save, game window or network needed."""
import os, json, subprocess, tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import include_digest, file_digest

root=Path(__file__).resolve().parents[1]
cache=root/'work/codex-build'
profile=json.loads((cache/'compile-profile.json').read_text('utf8'))
cfg=profile['configuration']; gcc=Path(cfg['compiler']['path'])
if include_digest(root)!=cfg['includes']: raise SystemExit('Native cache headers changed; rebuild first.')
objs=[]
for src in game_sources(root):
    k=src.relative_to(root).as_posix(); obj=cache/(k.replace('/','_')+'.o')
    if not obj.is_file() or file_digest(src)!=profile['sources'].get(k): raise SystemExit('Rebuild '+k)
    objs.append(obj)
out=root/'work/station-visual';out.mkdir(parents=True,exist_ok=True)
res=out/'station-resource.o';parent=out/'profiles';parent.mkdir(exist_ok=True)
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
subprocess.run([gcc.with_name('windres.exe'),'res/canity.rc','-O','coff','-o',res],check=True,cwd=root,env=env)
for mode in ('cpu','combine','portable'):
    wd=out/mode;wd.mkdir(exist_ok=True);exe=wd/'station-visual.exe'
    subprocess.run([gcc,*cfg['flags'],'tests/test_station_portal_visual.c',*objs,*([res] if mode!='portable' else []),
        '-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos',
        '-lgdi32','-luser32','-lwinmm','-o',exe],check=True,cwd=root,env=env)
    with tempfile.TemporaryDirectory(dir=parent) as home:
        e=dict(env,CANITY_DEPTH_MODE='combine' if mode=='combine' else 'cpu',CANITY_DATA_DIR=home,
               CANITY_PLAN20_PROFILE='1',CANITY_DATA_DIR_AUTO='0',APPDATA=home,LOCALAPPDATA=home,CANITY_AUDIO='off')
        subprocess.run([exe,'1' if mode=='combine' else '0'],check=True,cwd=wd,env=e,timeout=120)
