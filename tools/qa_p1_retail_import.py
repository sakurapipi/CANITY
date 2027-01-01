"""Re-link an unchanged 2.5.9 native writer into a disposable folder.
The old checkout, its real saves and its EXE are never modified or launched.
Only cached compile outputs whose source+header digests still match are used."""
import argparse,os,sys,subprocess,tempfile,hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'tools'))
from build_cache import file_digest,include_digest
from build_sources import game_sources
ap=argparse.ArgumentParser();ap.add_argument('old',type=Path);ap.add_argument('preview_test',type=Path);a=ap.parse_args()
old=a.old.resolve(); test=a.preview_test.resolve(); cache=old/'work/codex-build'
profile=json.loads((cache/'compile-profile.json').read_text(encoding='utf-8'))
assert include_digest(old)==profile['configuration']['includes']
sources=game_sources(old);assert all(file_digest(s)==profile['sources'][s.relative_to(old).as_posix()] for s in sources)
gcc=Path(profile['configuration']['compiler']['path']);flags=profile['configuration']['flags']
objects=[cache/(s.relative_to(old).as_posix().replace('/','_')+'.o') for s in sources]
assert all(o.is_file() for o in objects)
with tempfile.TemporaryDirectory(prefix='p1-save-proof-retail-') as tmp:
    d=Path(tmp);pub=d/'synthetic-retail';user=d/'isolated-import';pub.mkdir();user.mkdir()
    env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'],APPDATA=str(d),LOCALAPPDATA=str(d),
        TEMP=str(d),TMP=str(d),CANITY_DATA_DIR=str(pub),CANITY_DATA_DIR_AUTO='0',CANITY_DEPTH_LOCAL='1',
        CANITY_QA_SAVE_UNICODE='1',CANITY_PLAN20_PROFILE='0')
    exe=d/'retail-writer.exe';rsp=d/'inputs.rsp';rsp.write_text('\n'.join('"'+o.as_posix()+'"' for o in objects))
    wrap=d/'input.c';wrap.write_text('void __wrap_PlatShowCursor(int v){(void)v;} void __wrap_PlatSetCapture(int v){(void)v;} void __wrap_PlatSetCursorPos(int x,int y){(void)x;(void)y;}')
    subprocess.run([gcc,old/'tests/test_save_unicode_native.c',wrap,'@'+str(rsp),old/'res/canity_res.o',*flags,'-lgdi32','-luser32','-lwinmm','-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos','-o',exe],cwd=old,env=env,check=True)
    subprocess.run([exe,'write'],env=env,cwd=d,check=True)
    src=pub/'canity0.sav';before=file_digest(src)
    cmd=['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',str(ROOT/'tools/import_p1_copy.ps1'),'-Source',str(src)]
    subprocess.run(cmd,env=dict(env,CANITY_DATA_DIR=str(user)),cwd=d,check=True)
    dest=user/'CANITY-2.6-Preview-1';assert file_digest(dest/'canity0.sav')==before
    assert subprocess.run(cmd,env=dict(env,CANITY_DATA_DIR=str(user)),cwd=d,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode!=0
    subprocess.run([test,'old'],env=dict(env,CANITY_DATA_DIR=str(dest)),cwd=d,check=True)
    assert file_digest(src)==before
    print('T11 genuine native 2.5.9 writer -> P1 copy-only import -> unmodified old floor -> P1 next floor. Source SHA-256 unchanged:',before)
