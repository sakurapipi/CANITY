from pathlib import Path as P
import subprocess as sp, concurrent.futures as cf, os,sys
from build_sources import game_sources
from build_connection_final import GCC,WINDRES
r=P(__file__).resolve().parents[1]
os.chdir(r)
b=P("../builds/Final5").resolve()
for d in ["Player","QA","obj"]: (b/d).mkdir(parents=True,exist_ok=True)
def run(*args):sp.run(args,check=True)
if "link" not in sys.argv:
 for target,src in [(b/"QA/signal.exe","./signal"),(b/"peer.a",".")]:
  sp.run(["go","build",*(["-buildmode=c-archive"] if src=="." else []),"-o",target,src],cwd=r/"p2p",check=True)
client,server=[game_sources(r,t) for t in ["win32","server"]]
def obj(p):return b/"obj"/(p.relative_to(r).as_posix().replace("/","_")+".o")
def cc(p):
 if p.name=="net_session_lan.c":dependency=p.with_name("host_recovery.inc").stat().st_mtime
 elif p.name=="render.c":dependency=(r/"src/domain/render/volume_equipment.inc").stat().st_mtime
 elif p.name=="ui_multiplayer.c":dependency=p.with_name("friend_room.inc").stat().st_mtime
 elif p.name=="coop_render_avatars.c":
  dependency=p.with_name("crew_final2.inc").stat().st_mtime
 else:dependency=0
 local_header=(r/"src/network/connection_policy.h").stat().st_mtime if p.name in ("net_online_server.c","net_session_lan.c") else 0
 if not obj(p).exists() or dependency>obj(p).stat().st_mtime or local_header>obj(p).stat().st_mtime or p.stat().st_mtime>obj(p).stat().st_mtime or newer>obj(p).stat().st_mtime:
  run(GCC,"-c",p,"-Iinclude","-std=c99","-O2","-Wall","-Wextra","-Werror","-DCANITY_CONNECTION_FINAL=1","-DFINAL1_LOCAL","-DCANITY_CREW2","-DCANITY_PEER3","-o",obj(p))
newer=max(p.stat().st_mtime for p in P("include").rglob("*.h"))
with cf.ThreadPoolExecutor(10) as pool:list(pool.map(cc,set(client+server)))
libs=[b/"peer.a","-liphlpapi","-ldnsapi","-lcrypt32","-lbcrypt","-lsecur32","-luserenv","-lntdll","-lgdi32","-luser32","-lwinmm","-lws2_32","-lm"]
for name,src in [("client",client),("server",server),("probe",[p for p in client if p.name!="main.c"])]:
 (b/(name+".rsp")).write_text(" ".join(obj(p).as_posix() for p in src))
if "cc" in sys.argv:sys.exit()
run(WINDRES,"res/canity.rc","-O","coff","-o",b/"obj/res.o")
assets=[P("music")/(n+".mp3") for n in "menu explore chase safe victory defeat".split()]+sorted(P("music").glob("*.json"))
assets += [P("ArtSource/Characters")/(name+".bin") for name in ("Survivor","Mason","Lumen","Ward","Survivor_lod","Mason_lod","Lumen_lod","Ward_lod")]
(b/"assets.rc").write_text(chr(10).join(f'{(501+i if i<len(assets)-8 else 600+i-len(assets)+8)} RCDATA "{p.resolve().as_posix()}"' for i,p in enumerate(assets)))
run(WINDRES,b/"assets.rc","-O","coff","-o",b/"obj/assets.o")
run(GCC,"@"+str(b/"client.rsp"),b/"obj/res.o",b/"obj/assets.o",*libs,"-mwindows","-o",b/"Player/CANITY.exe")
run(GCC,"@"+str(b/"server.rsp"),"-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld",*libs,"-o",b/"QA/server.exe")
