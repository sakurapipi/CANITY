from final5_qa import *
import shutil
import build_connection_final as build
q=t/'../audit_results/Closeout93'
def digest(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def manifest():
 files=[qa/'server.exe',qa/'signal.exe',b/'Player/CANITY.exe',t/'web/dist/standalone.html']
 stamp=dict(source_commit=sha(),tracked_changes=bool(subprocess.check_output(['git','status','--porcelain','--untracked-files=no'])),compile_flags=cfg['flags']+['-Wall','-Wextra','-Werror'],linked_object_sha256={x.name:digest(x) for x in [*(b/'obj').glob('*.o'),b/'peer.a']},artifacts=[dict(path=x.name,size=x.stat().st_size,sha256=digest(x)) for x in files])
 assert not stamp['tracked_changes']
 (qa/'final_build_manifest.json').write_text(json.dumps(stamp,indent=2))
def run(label,args,extra=None,limit=350):
 d=Path(tempfile.mkdtemp(dir=b,prefix='run-'+label))
 with (b/(label+'.log')).open('wb') as log:
  try:rc=subprocess.run([sys.executable,'-X','utf8',*args],cwd=t,env=dict(isolate(d),**(extra or {})),stdout=log,stderr=subprocess.STDOUT,timeout=limit).returncode
  except subprocess.TimeoutExpired:rc=124
 print(label,rc,flush=True)
def adapted(label,src,*pairs):
 code=src.read_text('utf8')
 for a,z in pairs:
  assert a in code,a
  code=code.replace(a,z)
 f=qa/(label+'.py')
 f.write_text("import sys;sys.path.insert(0,"+repr(str(t/'tools'))+")\n"+code.replace('Path(__file__).resolve().parents[1]','Path.cwd()'),encoding='utf8')
 return f
add=[str(x) for x in libs[:-5]]
flags=cfg['flags'][4:]
if 'manifest' in a.only:manifest()
if 'version' in a.only:
 f=adapted('versions',t/'tools/run_connection_version_boundary.py',("ROOT/'src/network/net_lan_socket.c'","ROOT/'../audit_integrate/src/network/net_lan_socket.c'"),("WRAPS,*LIBS","WRAPS,*("+repr(add)+" if tree==ROOT else []),*LIBS"))
 run('versions',[f,'--old-tree',(t/'../worktree').resolve(),'--new-cache',b/'obj','--server',qa/'server.exe','--out',b/'versions.json'])
if 'c5' in a.only:
 f=adapted('c5',t/'tools/run_connection_c5_audit.py',('*flags,prefix+test','*'+repr(flags)+',*flags,prefix+test'),('*wrap,','*wrap,*'+repr(add)+','))
 run('c5',[f,'--cache',b/'obj','--resource',res,'--gcc',build.GCC])
if 'checks' in a.only:
 for tag,src in [('cjk','tests/test_cjk_coverage.py'),('content','tools/content_check.py'),('hotkeys','tools/hotkey_check.py'),('messages','tools/check_connection_message_ids.py')]:run(tag,[src])
if 'perf' in a.only:
 f=adapted('perf',t/'tools/run_connection_visible_perf.py',("root/'work'/'final-build'",repr(b).replace('WindowsPath','Path')),("res=cache/'canity_final_res.o'","res=cache/'res.o'"),("objs=[cache/","cache=cache/'obj';objs=[cache/"),("str(root/'tools/connection_perf_smoke.c')","*"+repr(flags)+",str(root/'tools/connection_perf_smoke.c')"),(",'-lgdi32'",",*"+repr(add)+",'-lgdi32'"))
 run('perf',[f,qa,'--out',b/'perf.json'])
for mode,deep,drift in [('both',0,1),('online',1,1),('reject',1,1),('host-save',0,0),('expedition',0,0)]:
 if mode not in a.only and 'net' not in a.only:continue
 f=adapted('package_clients',q/'frozen_local.py',('canity_connection_server.exe','server.exe'),('*libs,"-o"','*'+repr(add)+',*libs,"-o"'))
 extra={}
 if deep:extra['CANITY_QA_ENDLESS']='1'
 if not drift:extra['CANITY_QA_NO_DRIFT']='1'
 run('net_'+mode,[f,'--gcc',build.GCC,'--package',qa,'--objects',b/'obj','--mode',mode],extra)
