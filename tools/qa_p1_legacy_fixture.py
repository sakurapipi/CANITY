"""Targeted compatibility; compare real v2.5.9 native writer with a P1 reader.
Re-use a verified build cache without modifying either checkout. For a scoped
change rebuild only the differing translation units in the isolated directory.
All profiles and saves are synthetic and remain isolated for further UI QA."""
import argparse, hashlib, json, os, shutil, subprocess
from pathlib import Path
from build_cache import file_digest, include_digest
from build_sources import game_sources
ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser()
ap.add_argument('--retail',required=True,type=Path)
ap.add_argument('--preview-cache',required=True,type=Path)
ap.add_argument('--out',required=True,type=Path)
ap.add_argument('--writer-only',action='store_true')
ap.add_argument('--pre-fix',action='store_true')
a=ap.parse_args();out=a.out.resolve();out.mkdir(exist_ok=True,parents=True)
test=ROOT/'tests/test_p1_legacy_compat.c'
def link(src,cached,output,role,retail=False):
    cache=cached/'work/codex-build';profile=json.loads((cache/'compile-profile.json').read_text(encoding='utf8'))
    assert include_digest(cached)==profile['configuration']['includes']
    def hdr(root):
        return {q.relative_to(root).as_posix():q.read_bytes().replace(b'\r\n',b'\n')
          for part in ('include','src','third_party') for q in (root/part).rglob('*')
          if q.is_file() and (q.suffix=='.h' or (q.suffix=='.inc' and part!='third_party'))}
    if src!=cached:assert hdr(src)==hdr(cached) # identical after git's CRLF conversion
    gcc=Path(profile['configuration']['compiler']['path']);flags=profile['configuration']['flags']
    env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ['PATH'])
    objs=[]
    for s in game_sources(src):
        rel=s.relative_to(src).as_posix();name=rel.replace('/','_')+'.o';o=cache/name
        old=cached/rel
        assert file_digest(old)==profile['sources'].get(rel)
        if s.read_bytes().replace(b'\r\n',b'\n')!=old.read_bytes().replace(b'\r\n',b'\n'):
            assert not retail and rel=='src/domain/rooms/environment_256.c'
            o=out/(role+'-'+name)
            subprocess.run([gcc,*flags,'-c',rel,'-o',o],cwd=src,env=env,check=True)
        else:assert o.is_file()
        objs.append(o)
    rsp=out/(role+'.rsp');rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in objs))
    exe=out/output;defs=['-DP1_RETAIL_WRITER=1'] if retail else []
    subprocess.run([gcc,*flags,*defs,test,'@'+str(rsp),cached/'res/canity_res.o','-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=UiDrawLiteralAtScale','-lgdi32','-luser32','-lwinmm','-o',exe],cwd=src,env=env,check=True)
    return exe
def environment(d):
    return dict(os.environ,APPDATA=str(d),LOCALAPPDATA=str(d),TEMP=str(d),TMP=str(d),CANITY_DATA_DIR=str(d),CANITY_DATA_DIR_AUTO='0',CANITY_DEPTH_LOCAL='1',CANITY_PLAN20_PROFILE='0',CANITY_AUDIO='off')
ref=out/'reference.bin';ret=out/'retail';ret.mkdir(exist_ok=True)
old=ret/'canity0.sav'
if not old.exists():
    exe=link(a.retail.resolve(),a.retail.resolve(),'retail-writer.exe','writer',True)
    subprocess.run([exe,ref],cwd=ret,env=environment(ret),check=True)
assert old.is_file() and ref.is_file();original=hashlib.sha256(old.read_bytes()).hexdigest();print('retail SHA-256',original,flush=True)
if a.writer_only:raise SystemExit(0)
role='before' if a.pre_fix else 'after-fixed'
folder=out/role;folder.mkdir(exist_ok=False);profile=folder/'CANITY-2.6-Preview-1'
subprocess.run(['powershell','-NoProfile','-ExecutionPolicy','Bypass','-File',ROOT/'tools/import_p1_copy.ps1','-Source',old],env=environment(folder),cwd=folder,check=True)
assert hashlib.sha256((profile/'canity0.sav').read_bytes()).hexdigest()==original
src=a.preview_cache.resolve() if a.pre_fix else ROOT
exe=link(src,a.preview_cache.resolve(),role+'.exe',role)
p=subprocess.run([exe,ref],cwd=profile,env=environment(profile),stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
(out/(role+'.log')).write_bytes(p.stdout);print(p.stdout.decode('utf8','replace'))
assert hashlib.sha256(old.read_bytes()).hexdigest()==original
if a.pre_fix:
    assert p.returncode and b'legacyPidErrors=' in p.stdout and b"NO TARGET" in p.stdout
    print('Confirmed prior bug in production HUD from the real retail save')
else:assert p.returncode==0
