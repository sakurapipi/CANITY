from pathlib import Path
import argparse,subprocess,hashlib,json,sys,os,tempfile,time
t=root=Path.cwd().resolve(); b=(t/'../builds/Final5').resolve();sys.path.insert(0,str(t/'tools'))
def sha():return subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip()
a=argparse.Namespace(sha=sha(),only=sys.argv[1:])
cfg={'flags':'-Iinclude -std=c99 -O2 -DCANITY_CONNECTION_FINAL=1 -DFINAL1_LOCAL -DCANITY_CREW2 -DCANITY_PEER3'.split()}
gcc='gcc';rsp=b/'probe.rsp';res=b/'obj/res.o';env=dict(os.environ,CANITY_NET_LOOPBACK_ONLY='1')
libs=[b/'obj/assets.o',b/'peer.a',*'-liphlpapi -ldnsapi -lcrypt32 -lbcrypt -lsecur32 -luserenv -lntdll -lgdi32 -luser32 -lwinmm -lws2_32 -lm'.split()]
out=b/'native';out.mkdir(exist_ok=True)
s=(t/'tools/run_p6_native_existing.py').read_text('utf8')
exec(s[s.index('basewrap='):].replace("'-lgdi32','-luser32','-lwinmm'","*libs"))
