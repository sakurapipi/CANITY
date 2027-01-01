"""Native P1 throwable/contact/drill gate, in an isolated disposable profile.
Run only the focused gate; does not call the full regression or launch the game UI.
CANITY_GCC must point to mingw gcc (or gcc on PATH)."""
import os, sys, subprocess, concurrent.futures, hashlib, shutil, tempfile
from pathlib import Path
from build_sources import game_sources
from build_cache import include_digest
source=Path(__file__).resolve().parents[1]
root=Path(os.environ.get("CANITY_EFFECTS_SOURCE",source)).resolve()
gcc=Path(os.environ.get("CANITY_GCC") or shutil.which("gcc") or "gcc")
work=source/"work"/"p1-effects";work.mkdir(exist_ok=True,parents=True)
flags=["-std=c99","-O2","-DCANITY_LOCAL_RENEWAL=1","-DCANITY_LOCAL_256_RC5=1","-Wall","-Wextra","-Werror","-Iinclude"]
env=dict(os.environ,PATH=str(gcc.parent)+os.pathsep+os.environ["PATH"])
def invoke(cmd, cwd=root, e=env):
    subprocess.run(list(map(str,cmd)),cwd=cwd,env=e,check=True)
def digest(p):return hashlib.sha256(p.read_bytes()).digest()
hdr=include_digest(root)
# .inc fragments are compilation inputs too; per-TU recursive quoted includes prevent stale tests.
import re
from functools import lru_cache
@lru_cache(None)
def fragments(src):
    total=b""
    for name in re.findall(rb'^\s*#\s*include\s*"([^"]+\.inc)"',src.read_bytes(),re.M):
        p=src.parent/name.decode()
        if not p.is_file():p=root/"include"/name.decode()
        if p.is_file():total+=digest(p)+fragments(p)
    return total
def cc(src):
    key=hashlib.sha256(digest(src)+fragments(src)+str([hdr,flags,gcc,gcc.stat().st_mtime]).encode()).hexdigest()
    obj=work/(src.relative_to(root).as_posix().replace("/","_")+".o")
    sig=obj.with_suffix(".key")
    if not(obj.exists() and sig.exists() and sig.read_text()==key):
        invoke([gcc,*flags,"-c",src,"-o",obj]);sig.write_text(key)
    return obj
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:objs=list(pool.map(cc,game_sources(root)))
if "--objects-only" in sys.argv:sys.exit(0)
res=work/"resources.o";exe=work/"p1-effects.exe"
invoke([gcc.with_name("windres.exe"),"res/canity.rc","-O","coff","-o",res])
rsp=work/"objects.rsp";rsp.write_text("\n".join('"'+p.as_posix()+'"' for p in objs))
invoke([gcc,*flags,source/"tests/test_effects_p1.c","@"+str(rsp),res,"-lgdi32","-luser32","-lwinmm","-o",exe])
with tempfile.TemporaryDirectory(dir=work) as wd:
    isolated={**env,**{k:wd for k in ["APPDATA","LOCALAPPDATA","USERPROFILE","CANITY_DATA_DIR","CANITY_SAVE_DIR"]},"CANITY_DATA_DIR_AUTO":"0","CANITY_PLAN20_PROFILE":"1","CANITY_AUDIO":"off"}
    p=subprocess.run([str(exe)],cwd=wd,env=isolated,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=90)
    (work/"targeted.log").write_bytes(p.stdout)
    print(p.stdout.decode("utf8","replace"));sys.exit(p.returncode)

