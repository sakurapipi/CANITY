"""Targeted: real dedicated + two unmodified protocol/UI clients, 127.0.0.1 only.
Positioned fixture in server simulation and controller input adapter, not synthetic packets.
Pass --cache for a strict, current game/server object cache."""
import argparse,os,random,socket,subprocess,sys,tempfile,time
from pathlib import Path
from build_sources import game_sources
R=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser();p.add_argument('--cache',type=Path,required=True);p.add_argument('--gcc',default='gcc')
    args=p.parse_args();cache=args.cache.resolve();out=Path(tempfile.mkdtemp(prefix='field-online-',dir=R/'work'))
    print('EVIDENCE',out,flush=True)
    srcs=game_sources(R,'server');objs=[cache/(p.relative_to(R).as_posix().replace('/','_')+'.o') for p in srcs]
    assert all(p.is_file() for p in objs)
    wrap='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld'
    def link(name,fixture,objects,wr):
        rsp=out/(name+'.rsp');rsp.write_text('\n'.join('"'+p.as_posix()+'"' for p in objects));exe=out/(name+'.exe')
        subprocess.run([args.gcc,'-Iinclude','-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_CONNECTION_FINAL=1',
            fixture,'@'+str(rsp),wr,'-lgdi32','-luser32','-lwinmm','-lws2_32','-lm','-o',str(exe)],cwd=R,check=True);return exe
    srv=link('server','tests/connection_field_server_fixture.c',objs,wrap+',--wrap=CoopSimStep')
    peer=link('peer','tests/connection_field_peer.c',[o for s,o in zip(srcs,objs) if s.name!='server_main.c'],wrap+',--wrap=CoopInputSampleDesktop,--wrap=CoopSimPredictLocal,--wrap=CoopImmersionSetTxHooks,--wrap=CoopVoiceReceiveFrame')
    # Windows tends to hand the two spawned clients adjacent ephemeral ports.
    # port+2 may thus be occupied before the first room needs its socket.
    for _ in range(128):
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as lobby, socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as room:
            port=random.SystemRandom().randrange(20000,43000)
            try:
                lobby.bind(('127.0.0.1',port));room.bind(('127.0.0.1',port+2))
            except OSError: continue
            break
    else: raise RuntimeError('no two free isolated loopback ports for the fixture')
    processes=[];files=[]
    def spawn(key,cmd):
        d=out/key;d.mkdir(exist_ok=True);f=(out/(key+'.log')).open('w');files.append(f)
        env={**os.environ,'CANITY_NET_LOOPBACK_ONLY':'1','CANITY_DATA_DIR':str(d),'LOCALAPPDATA':str(d),'APPDATA':str(d),'USERPROFILE':str(d)};env.pop('CANITY_DATA_DIR_AUTO',None)
        c=subprocess.Popen(list(map(str,cmd)),cwd=d,env=env,stdout=f,stderr=subprocess.STDOUT,creationflags=0x08000000);processes.append(c);return c
    try:
        spawn('svr',[srv,'--online-server','--dir-port',port,'--game-port-base',port+2,'--data-dir',out/'svr','--seconds',30]);time.sleep(.35)
        addr='127.0.0.1:'+str(port);sign=[addr,out/'room.code',out/'pickup.ok']
        a=spawn('manager',[peer,0,*sign]);time.sleep(.25);b=spawn('guest',[peer,1,*sign])
        rb=b.wait(32);ra=a.wait(12);assert ra==0 and rb==0,(ra,rb)
    finally:
        for c in processes:
            if c.poll() is None:c.terminate()
            c.wait(5)
        for f in files:f.close()
        for key in ['svr','manager','guest']:print(key,(out/(key+'.log')).read_text(errors='replace')[-700:])
if __name__=='__main__':main()
