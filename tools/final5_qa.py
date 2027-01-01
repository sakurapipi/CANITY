from pathlib import Path
import argparse,subprocess,hashlib,json,sys,os,tempfile,time
t=root=Path.cwd().resolve(); b=(t/'../builds/Final5').resolve();sys.path.insert(0,str(t/'tools'))
def sha():return subprocess.check_output(['git','rev-parse','HEAD'],cwd=t,text=True).strip()
a=argparse.Namespace(sha=sha(),only=sys.argv[1:])
cfg={'flags':'-Iinclude -std=c99 -O2 -DCANITY_CONNECTION_FINAL=1 -DFINAL1_LOCAL -DCANITY_CREW2 -DCANITY_PEER3'.split()}
gcc='gcc';rsp=b/'probe.rsp';res=b/'obj/res.o';env=dict(os.environ,CANITY_NET_LOOPBACK_ONLY='1')
libs=[b/'obj/assets.o',b/'peer.a',*'-liphlpapi -ldnsapi -lcrypt32 -lbcrypt -lsecur32 -luserenv -lntdll -lgdi32 -luser32 -lwinmm -lws2_32 -lm'.split()]

import shutil,concurrent.futures as cf
qa=b/'QA'
def isolate(d):
 return dict(env,CANITY_DATA_DIR=str(d),CANITY_SAVE_DIR=str(d),CANITY_DATA_DIR_AUTO='0',USERPROFILE=str(d),APPDATA=str(d),LOCALAPPDATA=str(d),CANITY_AUDIO='off')
def cc(tag,src=None,server=False,omit='',wrap='',flags=(),rename=True,flat=False):
 exe=qa/(tag+'.exe');src=src or t/'tools'/(tag+'.c')
 objects=[x for x in ((b/'server.rsp') if server else rsp).read_text().split() if not (omit and omit in x)]
 if server:
  old=next(x for x in objects if 'server_main.c.o' in x);objects.remove(old)
  if rename:
   obj=qa/(tag+'.o');subprocess.run(['objcopy','--redefine-sym','main=CanityAuditUnusedDedicatedMain',old,obj],check=True);objects.append(obj.as_posix())
  wrap='PlatFocused PlatShowCursor PlatSetCapture PlatSetCursorPos PlaySfx AudioPlayWorld '+wrap
 ls=qa/(tag+'.rsp');ls.write_text(' '.join(objects))
 cmd=[gcc,*cfg['flags'],'-Itools','-Itests',*flags,src,'@'+str(ls),*['-Wl,--wrap='+x for x in wrap.split()],*([res] if not server and not flat else []),*libs,'-o',exe]
 with (qa/(tag+'.link')).open('wb') as log:subprocess.run(cmd,stderr=log,stdout=log,check=True)
 return exe
def run(tag):
 d=Path(tempfile.mkdtemp(prefix='canity-candidate-rules-'+tag+'-',dir=qa))
 args=[];extra={}
 if tag=='connection_lan_finish':extra=dict(omit='net_session_lan.c.o',wrap='PlatFocused PlatKeyDown ActionIsDown')
 elif tag in ['connection_multiroom_scope','final1_retry','seat']:extra=dict(omit='net_online_server.c.o',wrap='OnlineLedgerCommitTx' if tag=='final1_retry' else '',flags=['-DMULTIROOM_CANDIDATE=1'])
 elif tag=='connection_native_archive':
  extra=dict(wrap='PlatFocused PlatShowCursor PlatSetCapture PlatSetCursorPos')
  shutil.copy(t/'tests/fixtures/saves/sav_v2_4_1.sav',d/'canity0.sav')
 elif tag!='final1_assets':extra=dict(server=True,wrap='PlatKeyDown' if tag=='connection_coop_slice' else '',rename=tag not in ['connection_final_audit','connection_net_soak'])
 if tag in ('connection_economy_focused','final1_retry'):args=[d]
 if tag=='connection_final_audit':args=[qa/'matrix.json']
 if tag in ['seat','edge']:extra.update(src=t/'../audit_results/Closeout93'/(tag+'.c'))
 try:
  if tag=='final1_assets':shutil.copytree(t/'ArtSource/Characters',d/'ArtSource/Characters',ignore=shutil.ignore_patterns('*.blend','*.glb'))
  exe=cc(tag,**extra)
  if tag=='connection_lan_finish':return
  if tag=='connection_net_soak':
   import run_connection_net_qa as net
   net.OUT=d;net.build_binaries=lambda:(qa/'server.exe',exe);os.environ.update(isolate(d));os.chdir(d);net.main()
  for i in range(2 if tag=='connection_native_archive' else 1):
   p=subprocess.run([exe,*args],cwd=d,env=isolate(d),capture_output=True,timeout=600)
   log=p.stdout+p.stderr;(qa/(tag+str(i)+'.log')).write_bytes(log)
   print(tag,i,p.returncode,log.decode('utf8','replace')[-170:],flush=True)
 except Exception as ex:print(tag,str(ex)[:140],flush=True)
if __name__=='__main__':
 with cf.ThreadPoolExecutor(max_workers=3) as pool:
  list(pool.map(run,a.only or 'connection_final_audit connection_coop_slice connection_economy_focused connection_special_focused connection_multiroom_scope final1_rules final4_rules final1_assets final1_retry connection_native_archive connection_lan_finish edge seat'.split()))
