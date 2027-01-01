"""Local targeted test: real dedicated process + four distinct native loopback clients.
Each uses a fresh per-process save directory. No public network, microphone or foreground.
Controlled encounter poses, unmodified networking, server AI, inputs and CPU rendering.
Run against the integrated source including the owner WEBBED field schema."""
from pathlib import Path
import json,subprocess as sp
import argparse,concurrent.futures,hashlib,os,random,socket,subprocess,tempfile,time,shutil,contextlib
from build_sources import game_sources
R=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--gcc',default=shutil.which('gcc') or str(Path.home()/'tools/w64devkit/w64devkit/bin/gcc.exe'));ap.add_argument('--build-only',action='store_true');a=ap.parse_args()
 work=R/'work';work.mkdir(exist_ok=True);out=Path(tempfile.mkdtemp(prefix='special-four-',dir=work));print('EVIDENCE',out,flush=True)
 flags=['-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_CONNECTION_FINAL=1']
 wrap='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld'
 assert not sp.check_output(['git','status','--porcelain','--','src','include'],cwd=R,text=True).strip(),'test needs clean tracked production sources'
 def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
 def git(*args):return sp.check_output(['git',*args],cwd=R,text=True).strip()
 receipt={'source_commit':git('rev-parse','HEAD'),'source_tree':git('rev-parse','HEAD^{tree}'),'source_clean':True,
          'machine':os.environ.get('COMPUTERNAME',''),'compiler':sp.check_output([a.gcc,'-dumpfullversion'],text=True).strip(),
          'fixtures':{str(s):sha(R/s) for s in ('tests/connection_special_room_fixture.c','tests/connection_special_peer.c','tools/run_connection_special_room.py')}}
 sig=hashlib.sha256((str(a.gcc)+str(Path(a.gcc).stat().st_mtime_ns)+repr(flags)).encode()).hexdigest()[:12];cache=work/('special-obj-'+sig);cache.mkdir(exist_ok=True)
 def build(src):
  rel=src.relative_to(R).as_posix();obj=cache/(rel.replace('/','_')+'.o');d=obj.with_suffix('.d');stale=True
  if obj.exists() and d.exists():
   deps=d.read_text().replace(chr(92)+chr(10),' ').split(': ',1)[-1].split()
   try:stale=not deps or any((R/f).stat().st_mtime_ns>obj.stat().st_mtime_ns for f in deps)
   except OSError:pass
  if stale:subprocess.run([a.gcc,*flags,'-MMD','-MF',d,'-c',rel,'-o',obj],cwd=R,check=True)
  return obj
 srcs=game_sources(R,'server')
 with concurrent.futures.ThreadPoolExecutor(3) as pool:objs=list(pool.map(build,srcs))
 def link(name,test,oset,extra):
  rsp=out/(name+'.rsp');rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in oset));exe=out/(name+'.exe')
  subprocess.run([a.gcc,*flags,'tests/'+test,'@'+str(rsp),wrap+extra,'-lgdi32','-luser32','-lwinmm','-lws2_32','-lm','-o',exe],cwd=R,check=True);return exe
 srv=link('srv','connection_special_room_fixture.c',objs,',--wrap=CoopSimStep')
 cli=link('cli','connection_special_peer.c',[o for s,o in zip(srcs,objs) if s.name!='server_main.c'],',--wrap=NetReadVisibleActors,--wrap=NetReceiveFieldState,--wrap=CoopInputSampleDesktop,--wrap=WardenX,--wrap=ScavengerX,--wrap=SpiderX,--wrap=DrawTextSmallLiteralWin')
 if a.build_only:return
 for _ in range(100):
  port=random.SystemRandom().randrange(18100,40100)
  try:
   with contextlib.ExitStack() as stack:
    for p in [port,port+2]:
     sk=stack.enter_context(socket.socket(socket.AF_INET,socket.SOCK_DGRAM));sk.bind(('127.0.0.1',p))
   break
  except OSError:continue
 else:raise RuntimeError('no available pair of local UDP ports')
 processes=[];streams=[]
 def spawn(key,argv):
  data=out/key;data.mkdir(exist_ok=True);log=(out/(key+'.log')).open('w');streams.append(log)
  env={**os.environ,'CANITY_NET_LOOPBACK_ONLY':'1','CANITY_DATA_DIR':str(data),'APPDATA':str(data),'LOCALAPPDATA':str(data),'USERPROFILE':str(data)}
  p=subprocess.Popen(list(map(str,argv)),cwd=data,env=env,stdout=log,stderr=subprocess.STDOUT,creationflags=0x08000000);processes.append(p);return p
 try:
  spawn('server',[srv,'--online-server','--dir-port',port,'--game-port-base',port+2,'--data-dir',out/'server','--seconds',48]);time.sleep(.55)
  peers=[]
  for i in range(4):
   peers.append(spawn('p'+str(i),[cli,i,'127.0.0.1:'+str(port),out/'room.code',out/'complete']));time.sleep(.22)
  codes=[p.wait(46) for p in peers];assert codes==[0]*4,codes
  log=(out/'server.log').read_text(errors='replace');assert 'STAGED seats=4' in log and 'CAPTURE target0=' in log and 'INPUT live-struggle #2' in log,log
  receipt['client_exit']=codes;receipt['artifacts']={str(f.relative_to(out)):sha(f) for f in [srv,cli,out/'server.log',*[out/f'p{i}.log' for i in range(4)],*[out/f'p{i}'/'observed.ppm' for i in range(4)]]}
  (out/'receipt.json').write_text(json.dumps(receipt,indent=2),encoding='utf8')
  print('PASS four actual client processes: physical LOS, cabin and wall exclusion, protected observer, private web/authoritative action, native DIB render; staged positions, same PC',flush=True)
 finally:
  for p in processes:
   if p.poll() is None:p.terminate()
   p.wait(8)
  for f in streams:f.close()
  for key in ('server','p0','p1','p2','p3'):
   f=out/(key+'.log')
   if f.is_file():print(key,f.read_text(errors='replace')[-750:],flush=True)
if __name__=='__main__':main()

