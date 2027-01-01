"""Build local split/offline Web from a frozen native source and bind the
artifacts to the successful same-source regression. Never publish.
A provisional build may overlap independent native test execution, but can
only be finalized after all native stages pass and every identity still matches.
"""
from pathlib import Path
import argparse,json,shutil,sys,subprocess
from build_sources import game_sources
from build_cache import file_digest,include_digest,inputs_digest,native_resource_digest,validation_digest
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--verified-revision',required=True);p.add_argument('--out',type=Path,required=True);p.add_argument('--diagnostic',action='store_true');p.add_argument('--finalize-diagnostic',type=Path);a=p.parse_args()
if a.diagnostic and a.finalize_diagnostic:p.error('Choose build-only diagnostic or finalize, not both')
out=a.out.resolve();out.mkdir(parents=True,exist_ok=False)
def git(*args):return subprocess.check_output(['git',*args],cwd=root,text=True).strip()
def guard():
 if git('rev-parse','HEAD')!=a.verified_revision or git('status','--porcelain','--untracked-files=no'):
  raise SystemExit('Refusing a dirty/mismatched local source')
guard()
cache=root/'work/codex-build';profile_path=cache/'compile-profile.json';report_path=cache/'validation-summary.json'
sources=game_sources(root);profile=json.loads(profile_path.read_text(encoding='utf8'))
def source_identity():
 return dict(native_source_inputs=inputs_digest(root,sources),native_include_sha256=include_digest(root),native_resource_sha256=native_resource_digest(root,True),validation_inputs_sha256=validation_digest(root),native_compile_profile_sha256=file_digest(profile_path))
identity=source_identity()
if profile['configuration']['includes']!=identity['native_include_sha256']:raise SystemExit('Stale native header profile')
if not profile['resources']['embed_music'] or profile['resources']['inputs']!=identity['native_resource_sha256']:raise SystemExit('Stale/nonembedded native resource profile')
for src in sources:
 if profile['sources'].get(src.relative_to(root).as_posix())!=file_digest(src):raise SystemExit('Stale native game source profile: '+str(src))
exe=root/'canity_verify.exe';native=file_digest(exe)
def frozen_report():
 report=json.loads(report_path.read_text(encoding='utf8'))
 if not (report['passed'] and report['embed_music'] and report['acceptance_tests_run'] and report.get('stages') and all(x['returncode']==0 for x in report['stages'])):
  raise SystemExit('Final embedded native build and all successful regression stages required')
 for key,field in [('source_inputs_sha256','native_source_inputs'),('include_sha256','native_include_sha256'),('validation_inputs_sha256','validation_inputs_sha256')]:
  if report[key]!=identity[field]:raise SystemExit('Final native regression identity mismatch: '+key)
 return report
if not a.diagnostic:frozen_report()
def artifacts():
 dist=root/'web/dist';all_files=[dist/x for x in ['index.html','index.wasm','index.js','standalone.html']]
 if not all(q.is_file() and q.stat().st_size for q in all_files):raise SystemExit('Incomplete Web build')
 files={str(p.relative_to(root)):file_digest(p) for p in [exe,*all_files]}
 for q in sorted((dist/'music').iterdir()):
  if q.is_file():files[str(q.relative_to(root))]=file_digest(q)
 return files
if a.finalize_diagnostic:
 prior_path=a.finalize_diagnostic.resolve();prior=json.loads(prior_path.read_text(encoding='utf8'))
 if prior.get('git')!=a.verified_revision or prior.get('diagnostic') is not True or prior.get('full_native_regression_pass') is not False or any(prior.get(k)!=v for k,v in identity.items()):
  raise SystemExit('Provisional receipt is not the exact same frozen build')
 if prior.get('artifacts')!=artifacts():raise SystemExit('Provisional artifacts changed')
 for tag in ['split','offline']:
  pp=prior_path.parent/(tag+'.log')
  if prior.get('web_build_logs',{}).get(tag)!=file_digest(pp):raise SystemExit('Provisional build log changed')
  shutil.copyfile(pp,out/pp.name)
else:
 for tag,opts in [('split',[]),('offline',['--single'])]:
  with (out/(tag+'.log')).open('wb') as f:
   rc=subprocess.run([sys.executable,'-X','utf8','tools/build_web.py',*opts],cwd=root,stdout=f,stderr=subprocess.STDOUT).returncode
  if rc:raise SystemExit(f'{tag} Web build failed ({rc})')
  guard()
  if file_digest(exe)!=native or source_identity()!=identity:raise SystemExit('Frozen native/source identity changed during Web build')
guard()
if source_identity()!=identity or file_digest(exe)!=native:raise SystemExit('Frozen build identity changed')
if not a.diagnostic:frozen_report()
r=dict(git=a.verified_revision,diagnostic=a.diagnostic,full_native_regression_pass=not a.diagnostic,native_summary_sha256=None if a.diagnostic else file_digest(report_path),**identity,artifacts=artifacts(),web_build_logs={tag:file_digest(out/(tag+'.log')) for tag in ['split','offline']})
if a.finalize_diagnostic:r['provisional_receipt_sha256']=file_digest(a.finalize_diagnostic.resolve())
(out/'build-receipt.json').write_text(json.dumps(r,indent=2),encoding='utf8')
print('Local build receipt',a.verified_revision,len(r['artifacts']),'artifacts','provisional' if a.diagnostic else 'full native verified')
