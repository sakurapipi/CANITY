from pathlib import Path as P
import subprocess as sp, concurrent.futures as cf, os,sys
from build_sources import game_sources
from build_connection_final import GCC,WINDRES
r=P(__file__).resolve().parents[1]
os.chdir(r)
b=P("../builds/Final1").resolve()
for d in ["Player","QA","obj"]: (b/d).mkdir(parents=True,exist_ok=True)
def run(*args):sp.run(args,check=True)
client,server=[game_sources(r,t) for t in ["win32","server"]]
def obj(p):return b/"obj"/(p.relative_to(r).as_posix().replace("/","_")+".o")
def cc(p):
 local_header=(r/"src/network/connection_policy.h").stat().st_mtime if p.name in ("net_online_server.c","net_session_lan.c") else 0
 if not obj(p).exists() or local_header>obj(p).stat().st_mtime or p.stat().st_mtime>obj(p).stat().st_mtime or newer>obj(p).stat().st_mtime:
  run(GCC,"-c",p,"-Iinclude","-std=c99","-O2","-Wall","-Wextra","-Werror","-DCANITY_CONNECTION_FINAL=1","-DFINAL1_LOCAL","-o",obj(p))
newer=max(p.stat().st_mtime for p in P("include").rglob("*.h"))
with cf.ThreadPoolExecutor(10) as pool:list(pool.map(cc,set(client+server)))
libs=["-lgdi32","-luser32","-lwinmm","-lws2_32","-lm"]
for name,src in [("client",client),("server",server),("probe",[p for p in client if p.name!="main.c"])]:
 (b/(name+".rsp")).write_text(" ".join(obj(p).as_posix() for p in src))
if "cc" in sys.argv:sys.exit()
run(WINDRES,"res/canity.rc","-O","coff","-o",b/"obj/res.o")
assets=[P("music")/(n+".mp3") for n in "menu explore chase safe victory defeat".split()]+sorted(P("music").glob("*.json"))
(b/"assets.rc").write_text(chr(10).join(f'{501+i} RCDATA "{p.resolve().as_posix()}"' for i,p in enumerate(assets)))
run(WINDRES,b/"assets.rc","-O","coff","-o",b/"obj/assets.o")
run(GCC,"@"+str(b/"client.rsp"),b/"obj/res.o",b/"obj/assets.o",*libs,"-mwindows","-o",b/"Player/CANITY.exe")
run(GCC,"@"+str(b/"server.rsp"),"-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld",*libs,"-o",b/"QA/server.exe")
