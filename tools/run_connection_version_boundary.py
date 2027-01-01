"""Positive admission and explicit compatibility rejection; only normal, isolated player APIs.
Uses existing trusted release build objects. Only the socket adapter is overlaid on the
original (7b8fcba) arm so its server cannot listen/send beyond 127.0.0.1. The new server
is the actual packaged EXE unless --development-protocol-only is selected explicitly.
"""
import argparse,json,os,socket,subprocess,tempfile,time
from pathlib import Path
from build_sources import game_sources
from build_connection_final import GCC
ROOT=Path(__file__).resolve().parents[1]
WRAPS='-Wl,--wrap=PlatFocused,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos,--wrap=PlaySfx,--wrap=AudioPlayWorld'
LIBS=['-lgdi32','-luser32','-lwinmm','-lws2_32','-lm']
FLAGS=['-std=c99','-O2','-Wall','-Wextra','-Werror','-DCANITY_CONNECTION_FINAL=1']
def compile_arm(tag,tree,cache,out,adapter,development):
    srcs=game_sources(tree,'server'); cache=cache.resolve(); objs=[]; svr=[]
    output=out/tag;output.mkdir()
    def cc(*parts):subprocess.run([GCC,*map(str,parts)],check=True,cwd=tree)
    for src in srcs:
        k=src.relative_to(tree).as_posix().replace('/','_')+'.o';obj=cache/k
        if adapter and src.name=='net_lan_socket.c':
            obj=output/k;cc(*FLAGS,'-I'+str(tree/'include'),'-c',adapter,'-o',obj)
        if development and src.name=='net_protocol.c':
            obj=output/k;cc(*FLAGS,'-I'+str(tree/'include'),'-c',src,'-o',obj)
        assert obj.is_file(),obj
        svr.append(obj)
        if src.name!='server_main.c':objs.append(obj)
    def rsp(name,files):
        p=output/(name+'.rsp');p.write_text('\n'.join('"'+x.as_posix()+'"' for x in files));return '@'+str(p)
    peer=output/'peer.exe';cc(*FLAGS,'-I'+str(tree/'include'),ROOT/'tools/connection_version_peer.c',rsp('client',objs),WRAPS,*LIBS,'-o',peer)
    srv=output/'server.exe'
    if adapter or development:cc(rsp('server',svr),WRAPS,*LIBS,'-o',srv)
    return peer,srv
def main():
    p=argparse.ArgumentParser();p.add_argument('--old-tree',type=Path,required=True);p.add_argument('--new-cache',type=Path,required=True)
    p.add_argument('--server',type=Path);p.add_argument('--out',type=Path,required=True)
    p.add_argument('--confinement-adapter',type=Path,help='For development-only checks from an older worktree without a loopback-only adapter')
    p.add_argument('--development-protocol-only',action='store_true');a=p.parse_args();base=a.old_tree.resolve()
    assert subprocess.check_output(['git','rev-parse','HEAD'],text=True,cwd=base).strip().startswith('7b8fcba2')
    if not a.development_protocol_only:
        assert a.server and a.server.is_file()
        m=json.loads((a.server.parent/'final_build_manifest.json').read_text())
        assert subprocess.check_output(['git','rev-parse','HEAD'],cwd=ROOT,text=True).strip()==m['source_commit'] and not m['tracked_changes']
    if a.confinement_adapter and not a.development_protocol_only:raise ValueError('override is development-only')
    adapter=a.confinement_adapter.resolve() if a.confinement_adapter else ROOT/'src/network/net_lan_socket.c'
    assert 'CANITY_NET_LOOPBACK_ONLY' in adapter.read_text(encoding='utf8'), 'requires the loopback-only adapter'
    (ROOT/'work').mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='compat-',dir=ROOT/'work') as temp:
        tmp=Path(temp);old=compile_arm('original',base,base/'work/final-build',tmp,adapter,False)
        new=compile_arm('candidate',ROOT,a.new_cache,tmp,adapter if a.development_protocol_only else None,a.development_protocol_only)
        if not a.development_protocol_only:new=(new[0],a.server.resolve())
        arms={'original':old,'candidate':new};witnesses=[]
        for route in ['lan','online']:
            for server,client in [('original','original'),('original','candidate'),('candidate','original'),('candidate','candidate')]:
                where=tmp/f'{route}-{server}-{client}';where.mkdir()
                def env(d):
                    d.mkdir();return dict(os.environ,LOCALAPPDATA=str(d),APPDATA=str(d),USERPROFILE=str(d),CANITY_DATA_DIR=str(d),CANITY_DATA_DIR_AUTO='0',CANITY_NET_LOOPBACK_ONLY='1')
                with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
                args=['--lan-host','--port',str(port)] if route=='lan' else ['--online-server','--dir-port',str(port),'--game-port-base',str(min(port+2,65000)),'--data-dir',str(where/'server')]
                with (where/'server.log').open('w') as f:
                    proc=subprocess.Popen([str(arms[server][1]),*args,'--seconds','12'],cwd=where,env=env(where/'server'),stdout=f,stderr=subprocess.STDOUT,creationflags=0x08000000)
                    try:
                        time.sleep(.55);assert proc.poll() is None
                        cp=subprocess.run([str(arms[client][0]),route,f'127.0.0.1:{port}','join' if client==server else 'reject'],cwd=where,env=env(where/'client'),capture_output=True,text=True,errors='replace',timeout=9)
                        print(route,server,client,cp.stdout.strip(),flush=True);assert cp.returncode==0,(cp.stdout,cp.stderr)
                        witnesses.append(dict(route=route,server=server,client=client,observation=cp.stdout.strip()))
                    finally:proc.terminate();proc.wait(timeout=5)
        a.out.write_text(json.dumps({'scope':'desktop protocol controllers via loopback; original socket constrained; directory admission is not an online playthrough','development_only':a.development_protocol_only,'checks':witnesses},indent=2))
if __name__=='__main__':main()
