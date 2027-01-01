"""Focused authoritative world slice. Build from this checkout; no network, no user saves."""
from pathlib import Path
import os, shutil, subprocess, tempfile, sys
from concurrent.futures import ThreadPoolExecutor
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
out=root/"work"/"coop-slice"
out.mkdir(exist_ok=True,parents=True)
gcc=shutil.which("gcc") or str(Path.home()/"tools/w64devkit/w64devkit/bin/gcc.exe")
flags=["-std=c99","-Wall","-Wextra","-Werror","-O2","-DCANITY_CONNECTION_FINAL=1","-Iinclude"]
extra=[p for d in ("include","src") for p in (root/d).rglob("*") if p.suffix in (".h",".inc")]
t=max(p.stat().st_mtime_ns for p in extra)
def compile(src):
    obj=out/("_".join(src.relative_to(root).parts)+".o")
    if not obj.exists() or obj.stat().st_mtime_ns < max(t,src.stat().st_mtime_ns):
        opts=["-Dmain=ConnectionHeadlessMain"] if src.name=="server_main.c" else []
        subprocess.run([gcc,*flags,*opts,"-c",src,"-o",obj],cwd=root,check=True)
    return obj
with ThreadPoolExecutor(4) as pool:
    objs=list(pool.map(compile,[*game_sources(root,"server"),root/"tools"/"connection_coop_slice.c"]))
exe=out/"connection_coop_slice.exe"
rsp=out/"objects.rsp"
rsp.write_text("\n".join('"'+p.as_posix()+'"' for p in objs))
subprocess.run([gcc,"@"+str(rsp),"-Wl,--wrap=PlatKeyDown,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld","-lgdi32","-luser32","-lwinmm","-lws2_32","-lm","-o",exe],cwd=root,check=True)
with tempfile.TemporaryDirectory(dir=out) as tmp:
    env=dict(os.environ, LOCALAPPDATA=tmp,APPDATA=tmp, USERPROFILE=tmp, CANITY_SAVE_DIR=tmp)
    subprocess.run([exe],env=env,cwd=tmp,check=True)
