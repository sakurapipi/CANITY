"""Build the public Windows x64 player (Go, MinGW-w64, Python 3 and CGO).
Uses frozen Connection rules; public packaging strips development paths and symbols.
Run: python tools/build_release260.py <empty-output-directory>
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import os, sys, subprocess as sp
from build_sources import game_sources
from build_connection_final import GCC, WINDRES
r=Path(__file__).resolve().parents[1]
b=Path(sys.argv[1]).resolve()
if b.exists() and any(b.iterdir()): raise SystemExit("Specify an empty output directory")
objdir=b/'obj';objdir.mkdir(parents=True,exist_ok=True)
os.chdir(r)
def run(*args,**kw):sp.run(list(map(str,args)),check=True,**kw)
env=dict(os.environ, CGO_ENABLED='1', CC=str(GCC))
run("go","build","-trimpath","-buildvcs=false","-ldflags=-s -w","-buildmode=c-archive","-o",b/'peer.a',".",cwd=r/"p2p",env=env)
def compile_one(p):
 rel=p.relative_to(r); dest=objdir/(rel.as_posix().replace('/','_')+'.o')
 run(GCC,"-c",rel,"-Iinclude","-std=c99","-O2","-Wall","-Wextra","-Werror","-DCANITY_CONNECTION_FINAL=1","-DFINAL1_LOCAL","-DCANITY_CREW2","-DCANITY_PEER3",f"-ffile-prefix-map={r}=.", "-o",dest)
 return dest
with ThreadPoolExecutor(min(os.cpu_count() or 1,10)) as pool:objs=list(pool.map(compile_one,game_sources(r,'win32')))
assets=[Path('music')/(n+'.mp3') for n in ('menu','explore','chase','safe','victory','defeat')]+sorted(Path('music').glob('*.json'))
assets += [Path('ArtSource/Characters')/(n+'.bin') for n in ('Survivor','Mason','Lumen','Ward','Survivor_lod','Mason_lod','Lumen_lod','Ward_lod')]
(b/'assets.rc').write_text('\n'.join(f'{501+i if i<len(assets)-8 else 600+i-len(assets)+8} RCDATA "{p.resolve().as_posix()}"' for i,p in enumerate(assets)),encoding='utf-8')
for rc,dest in [(r/'res/canity.rc',b/'res.o'),(b/'assets.rc',b/'assets.o')]:run(WINDRES,rc,'-O','coff','-o',dest)
(b/'client.rsp').write_text(' '.join('"'+obj.as_posix()+'"' for obj in objs),encoding='utf-8')
run(GCC,'@'+str(b/'client.rsp'),b/'res.o',b/'assets.o',b/'peer.a',*('-l'+n for n in 'iphlpapi dnsapi crypt32 bcrypt secur32 userenv ntdll gdi32 user32 winmm ws2_32 m'.split()),'-Wl,--strip-all','-mwindows','-o',b/'CANITY.exe')
