"""Isolated, narrow audit. Inputs and saves are temporary. Never launches a public server."""
from pathlib import Path
import os, subprocess, shutil, sys, tempfile, concurrent.futures
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
gcc=shutil.which("gcc") or str(Path.home()/"tools/w64devkit/w64devkit/bin/gcc.exe")
work=Path(os.environ.get("CANITY_ECON_BUILD",root/"work"/"economy-focused")).resolve()
work.mkdir(parents=True,exist_ok=True)
test="connection_special_focused" if sys.argv[1:]==["--special"] else "connection_economy_focused"
srcs=game_sources(root,"server")+[root/"tools"/(test+".c")]
stamp=max(p.stat().st_mtime for p in (root/"include").rglob("*.h"))
def obj(src):
    out=work/(src.relative_to(root).as_posix().replace("/","_")+".o")
    if not out.exists() or out.stat().st_mtime<max(stamp,src.stat().st_mtime):
        flags=["-Dmain=ignored_server_entry"] if src.name=="server_main.c" else []
        subprocess.run([gcc,"-Iinclude","-std=c99","-O2","-Wall","-Wextra","-Werror","-DCANITY_CONNECTION_FINAL=1",*flags,"-c",src,"-o",out],cwd=root,check=True)
    return out
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool: objects=list(pool.map(obj,srcs))
exe=work/(test+".exe")
subprocess.run([gcc,*objects,"-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld","-lgdi32","-luser32","-lwinmm","-lws2_32","-lm","-o",exe],cwd=root,check=True)
with tempfile.TemporaryDirectory(prefix="isolated-",dir=work) as data:
    env={**os.environ,"CANITY_DATA_DIR":data,"APPDATA":data,"LOCALAPPDATA":data,"USERPROFILE":data}
    sys.exit(subprocess.run([exe,data],cwd=data,env=env).returncode)


