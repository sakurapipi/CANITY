"""C5 native focused rerun, never a full regression. Build a matching complete Win32
object set first. Uses disposable local profiles, synthetic inputs and no microphone.
Optional --case limits this to one affected area, e.g. --case pixels.
"""
import argparse, os, subprocess, tempfile
from pathlib import Path
from build_sources import game_sources

ROOT=Path(__file__).resolve().parents[1]
def main():
    a=argparse.ArgumentParser();a.add_argument('--cache',required=True,type=Path)
    a.add_argument('--resource',required=True,type=Path,help='production Windows .o including volume shader')
    a.add_argument('--gcc',default='gcc');a.add_argument('--case',choices=['all','field','voice','pixels','lobby'],default='all')
    cfg=a.parse_args();cache=cfg.cache.resolve();res=cfg.resource.resolve()
    assert res.is_file() and cache.is_dir()
    (ROOT/'work').mkdir(exist_ok=True);out=Path(tempfile.mkdtemp(prefix='c5-focused-',dir=ROOT/'work'))
    print('Artifacts and per-case logs:',out,flush=True)
    desktop=game_sources(ROOT,'win32');results=[]
    specs={'field':('test_connection_field_state.c','net_session_lan.c'),'voice':('test_connection_c5_voice.c','coop_comms_voice.c'),
           'pixels':('test_connection_c5_pixels.c',''),'lobby':('connection_audit_lobby.c','ui_multiplayer.c')}
    for case,(test,exclude) in specs.items():
        if cfg.case!='all' and case!=cfg.case:continue
        objs=[cache/(s.relative_to(ROOT).as_posix().replace('/','_')+'.o') for s in desktop if s.name not in ('main.c',exclude)]
        missing=[str(s) for s in objs if not s.is_file()]
        if missing:raise FileNotFoundError('Matching cache lacks '+', '.join(missing))
        rsp=out/(case+'.rsp');rsp.write_text('\n'.join('"'+s.as_posix()+'"' for s in objs+[res]),encoding='utf8')
        exe=out/(case+'.exe')
        wrap=['-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlatFocused'] if case in ('field','pixels') else []
        if case=='lobby':
            names='NetNowMs NetOnlineGetState NetOnlineIsManager NetOnlineIsAuthenticated NetOnlineInRoom NetOnlineGetRoster NetOnlineGetLocalPid NetOnlineRefreshPublicList NetOnlineCreateRoom NetOnlineUpdateRules NetOnlineSetLocalRole ForceCursor NetLanDiscoverStart'.split()
            wrap=['-Wl,--wrap='+name for name in names]
        prefix='tools/' if case=='lobby' else 'tests/'
        flags=['-DC5_HAND_STREAM=1','-Wl,--wrap=PlatVolumeDraw'] if case=='pixels' else []
        subprocess.run([cfg.gcc,'-Iinclude','-Itests','-std=c99','-O2','-Wall','-Wextra','-Werror','-Wno-unused-function',
                        '-DCANITY_CONNECTION_FINAL=1',*flags,prefix+test,'@'+str(rsp),*wrap,'-lwinmm','-luser32','-lgdi32',
                        '-lws2_32','-lm','-o',exe],cwd=ROOT,check=True)
        for arg in (['0','1'] if case=='pixels' else [None]):
            key=case+(arg or '');d=out/(key+'_profile');d.mkdir()
            env={**os.environ,'CANITY_NET_LOOPBACK_ONLY':'1','CANITY_DATA_DIR':str(d),'LOCALAPPDATA':str(d),'APPDATA':str(d),'USERPROFILE':str(d)}
            env.pop('CANITY_DATA_DIR_AUTO',None)
            command=[str(exe)]+([arg] if arg is not None else [])
            with (out/(key+'.log')).open('wb') as log:
                result=subprocess.run(command,cwd=d,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=60,creationflags=0x08000000)
            print(key,(out/(key+'.log')).read_text(encoding='utf8',errors='replace').strip(),flush=True)
            results.append(result.returncode)
    return int(any(results))
if __name__=='__main__':raise SystemExit(main())
