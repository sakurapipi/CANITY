"""Focused native, offscreen lobby UX check; local-only, disposable profile.
Optional --reference PATH reuses identical source/header objects from a final Win32 build.
--baseline replays against that checkout to verify which checks caught old behavior.
"""
import argparse, os, time, socket, shutil, subprocess, sys, tempfile
from pathlib import Path
from build_sources import game_sources
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--reference',type=Path);p.add_argument('--baseline',action='store_true');p.add_argument('--live',action='store_true')
a=p.parse_args(); base=a.reference.resolve() if a.reference else None
if a.baseline and not base:p.error('--baseline requires --reference')
target=base if a.baseline else root
cc=shutil.which('gcc') or str(Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe')
flags=['-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(target/'include'),'-DCANITY_CONNECTION_FINAL=1']
wrap='NetNowMs NetOnlineGetState NetOnlineIsManager NetOnlineIsAuthenticated NetOnlineInRoom NetOnlineGetRoster NetOnlineGetLocalPid NetOnlineRefreshPublicList NetOnlineCreateRoom NetOnlineUpdateRules NetOnlineSetLocalRole ForceCursor NetLanDiscoverStart'.split()
def run(args):subprocess.run(list(map(str,args)),cwd=target,check=True)
def eq(fp,bp):return bp.is_file() and fp.read_bytes().replace(b'\r\n',b'\n')==bp.read_bytes().replace(b'\r\n',b'\n')
refs=base/'work/final-build' if base else None
same_headers=bool(base) and all(eq(f,base/f.relative_to(target)) for f in (target/'include').rglob('*.h') if f.name!='net_resume_clock.h' or (base/f.relative_to(target)).exists()) and all(eq(f,base/f.relative_to(target)) for f in (target/'src').rglob('*.inc'))
with tempfile.TemporaryDirectory(prefix='canity-lobby-audit-') as temp:
 t=Path(temp); objs=[]; ui='src/domain/ui/ui_multiplayer.c'
 for source in game_sources(target,'win32'):
  rel=source.relative_to(target).as_posix()
  if rel==ui:continue
  name=rel.replace('/','_')+'.o'
  if same_headers and (refs/name).is_file() and eq(source,base/rel):objs.append(refs/name);continue
  o=t/name;run([cc,*flags,'-c',source,'-o',o]);objs.append(o)
 if not a.baseline:
  run([cc,*flags,'-c',target/ui,'-o',t/'production_ui.o'])
  run([cc,*flags,'-c',target/'src/network/net_online_server.c','-o',t/'production_server.o'])
 test=(root/'tools/connection_audit_lobby.c').read_text('utf8').replace('../src/domain/ui/ui_multiplayer.c',(target/ui).as_posix())
 (t/'test.c').write_text(test,'utf8')
 exe=t/'lobby.exe';rsp=t/'link.rsp';rsp.write_text('\n'.join('"'+str(f).replace('\\','/')+'"' for f in objs),'utf8')
 run([cc,*flags,t/'test.c','@'+str(rsp),'-Wl,'+','.join('--wrap='+w for w in wrap),'-lgdi32','-luser32','-lwinmm','-lws2_32','-lm','-o',exe])
 profile=t/'profile';profile.mkdir();env=dict(os.environ, CANITY_DATA_DIR=str(profile),APPDATA=str(profile),LOCALAPPDATA=str(profile),CANITY_AUDIO='off')
 q=subprocess.run([str(exe)],env=env,cwd=t,timeout=90)
 if q.returncode or not a.live:sys.exit(q.returncode)
 # Retain all production protocol logic. Change ONLY test socket binding and
 # advertisement to localhost so no other computer can connect or receive data.
 sockrel='src/network/net_lan_socket.c'
 raw=(target/sockrel).read_text('utf8').replace('htonl(INADDR_ANY)','htonl(INADDR_LOOPBACK)')
 start=raw.index('void NetGetLocalIpv4String'); end=raw.index('int NetSocketOpen',start)
 raw=raw[:start]+'void NetGetLocalIpv4String(char *b,size_t n){if(b&&n)snprintf(b,n,"127.0.0.1");}\n'+raw[end:]
 (t/'loop_socket.c').write_text(raw,'utf8');run([cc,*flags,'-c',t/'loop_socket.c','-o',t/'loop_only.o'])
 liveobjs=[f for f in objs if f.name!=sockrel.replace('/','_')+'.o']+[t/'loop_only.o',t/'production_ui.o']
 rsp.write_text('\n'.join('"'+str(f).replace(chr(92),'/')+'"' for f in liveobjs),'utf8')
 live=t/'loopback.exe';run([cc,*flags,root/'tools/connection_lobby_loopback.c','@'+str(rsp),'-lgdi32','-luser32','-lwinmm','-lws2_32','-lm','-o',live])
 marker=t/'code';done=t/'done'
 with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
  sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
 def profile_env(name):
  folder=t/name;folder.mkdir();return dict(env,CANITY_DATA_DIR=str(folder),APPDATA=str(folder),LOCALAPPDATA=str(folder),USERNAME='audit-'+name)
 proc=subprocess.Popen([str(live),'host',str(port),str(marker),str(done)],cwd=t,env=profile_env('manager'))
 try:
  for i in range(550):
   if marker.exists() and marker.stat().st_size>0:break
   if proc.poll() is not None:sys.exit(proc.returncode)
   time.sleep(.05)
  if not marker.exists():raise RuntimeError('Lobby room was not ready')
  g=subprocess.run([str(live),'guest',str(port),str(marker),str(done)],cwd=t,env=profile_env('member'),timeout=45)
  h=proc.wait(timeout=12);sys.exit(g.returncode or h)
 finally:
  if proc.poll() is None:proc.terminate();proc.wait()
