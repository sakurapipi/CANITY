"""Stage verified local binaries only; no publishing, uploader or source archive.
Run after compiling Windows (--embed-music), local HTTP Web, then offline single.
Destination must not already exist. Provide the exact verified Git revision.
"""
import argparse,hashlib,json,shutil,subprocess,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('destination',type=Path);ap.add_argument('--verified-revision',required=True);ap.add_argument('--receipt',type=Path,required=True);ap.add_argument('--acceptance',type=Path,required=True);a=ap.parse_args()
def git(*args):return subprocess.check_output(['git',*args],cwd=ROOT,text=True).strip()
sha=git('rev-parse',a.verified_revision);stager=git('rev-parse','HEAD')
changes=git('diff','--name-only',sha,stager).splitlines()
if changes or git('status','--porcelain','--untracked-files=no'):raise SystemExit('Refusing to stage a different or dirty source revision')
receipt=json.loads(a.receipt.read_text(encoding='utf8'))
if receipt.get('git')!=sha or receipt.get('diagnostic') or not receipt.get('full_native_regression_pass'):
    raise SystemExit('A successful frozen same-source native/Web receipt is required')
acceptance=json.loads(a.acceptance.read_text(encoding='utf8'))
if acceptance.get('git')!=sha or acceptance.get('open_blockers')!=[] or not acceptance.get('native_main_pass'):
    raise SystemExit('Final acceptance revision mismatch or an unresolved blocker remains')
for key,count in [('retained_native',12),('retained_web',9),('historical_cold',18)]:
    if acceptance.get(key)!={'passed':count,'total':count}:
        raise SystemExit('Incomplete retained acceptance: '+key)
if len(acceptance.get('item_ledger',[]))!=40:
    raise SystemExit('36 original acceptance IDs, with 40 subcondition rows, required')
if acceptance.get('parity_native')!={'passed':21,'total':21}:
    raise SystemExit('Regional parity native suite must complete all 21 processes')
pc=acceptance.get('parity_cold',{});pw=acceptance.get('parity_web',{})
if any(pc.get(k,0)<v for k,v in [('cold_roundtrip',12),('protected_fault',21),('live_external_protection',2)]):
    raise SystemExit('Regional parity native cold/corruption proof missing')
if set(pw)!={'positive-chrome','positive-msedge','protected-chrome','protected-msedge'} or any(not q.get('passed') for q in pw.values()):
    raise SystemExit('Both browsers must verify positive and protected same-artifact regional saves')
dist=ROOT/'web/dist';native=ROOT/'canity_verify.exe';dst=a.destination.resolve()
files={native:'CANITY_2.6_Preview_6.exe',dist/'standalone.html':'CANITY_2.6_Preview_6_web.html',
    ROOT/'tools/import_p6_copy.ps1':'import_p6_copy.ps1',ROOT/'LICENSE':'LICENSE'}
for f in ['index.html','index.js','index.wasm']:files[dist/f]=f
for n in ['menu','explore','chase','safe','victory','defeat']:
    for ext in ['mp3','chart.json']:files[dist/'music'/(n+'.'+ext)]='music/'+n+'.'+ext
files[dist/'music/score-manifest.json']='music/score-manifest.json'
for src in files:
    if not src.is_file() or src.stat().st_size==0:raise SystemExit('Missing artifact: '+str(src))
    if src==native or dist in src.parents:
        want=receipt['artifacts'].get(str(src.relative_to(ROOT)))
        if want!=hashlib.sha256(src.read_bytes()).hexdigest():raise SystemExit('Artifact is absent or changed since frozen build: '+str(src))
if b'2.6 Preview 6' not in (dist/'index.html').read_bytes() or b'2.6 Preview 6' not in (dist/'standalone.html').read_bytes(): raise SystemExit('Stale Web build')
if '2.6 Preview 6'.encode('utf-16le') not in native.read_bytes(): raise SystemExit('Stale Windows version resource')
bundle=dst.with_name(dst.name+'.zip'); checksums=dst.with_name(dst.name+'.sha256')
if bundle.exists() or checksums.exists():raise SystemExit('Refusing to overwrite an existing archive or digest')
if dst.exists():raise SystemExit('Refusing to overwrite a previously staged package: '+str(dst))
dst.mkdir(parents=True);inventory=[]
for src,name in files.items():
    to=dst/name;to.parent.mkdir(exist_ok=True);shutil.copyfile(src,to);b=to.read_bytes()
    inventory.append({'path':name,'size':len(b),'sha256':hashlib.sha256(b).hexdigest()})
    if src.read_bytes()!=b:raise OSError('Copy mismatch: '+str(to))
manifest={'version':'2.6.0-preview.6','local_only':True,'git':sha,'packaging_tool_revision':stager,'build_receipt_sha256':hashlib.sha256(a.receipt.read_bytes()).hexdigest(),'full_native_regression_sha256':receipt['native_summary_sha256'],'acceptance_sha256':hashlib.sha256(a.acceptance.read_bytes()).hexdigest(),'files':inventory}
(dst/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'path':str(dst),'git':sha,'files':len(inventory),'native':inventory[0],'offline':inventory[1]},ensure_ascii=True))

with zipfile.ZipFile(bundle,'x',compression=zipfile.ZIP_DEFLATED,compresslevel=6) as archive:
    for item in sorted(dst.rglob('*')):
        if item.is_file():archive.write(item,item.relative_to(dst).as_posix())
with zipfile.ZipFile(bundle) as archive:
    assert archive.testzip() is None
    for entry in inventory:
        assert hashlib.sha256(archive.read(entry['path'])).hexdigest()==entry['sha256']
checksums.write_text(hashlib.file_digest(bundle.open('rb'),'sha256').hexdigest()+'  '+bundle.name+'\n',encoding='ascii')
print(checksums.read_text().strip())
