"""Stage verified local binaries only; no publishing, uploader or source archive.
Run after compiling Windows (--embed-music), local HTTP Web, then offline single.
Destination must not already exist. Provide the exact verified Git revision.
"""
import argparse,hashlib,json,shutil,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
ap=argparse.ArgumentParser();ap.add_argument('destination',type=Path);ap.add_argument('--verified-revision',required=True);a=ap.parse_args()
def git(*args):return subprocess.check_output(['git',*args],cwd=ROOT,text=True).strip()
sha=git('rev-parse',a.verified_revision);stager=git('rev-parse','HEAD')
changes=git('diff','--name-only',sha,stager).splitlines()
if any(p!='tools/package_preview5_local.py' for p in changes) or git('status','--porcelain','--untracked-files=no'):raise SystemExit('Refusing to stage a different or dirty source revision')
dist=ROOT/'web/dist';native=ROOT/'canity_verify.exe';dst=a.destination.resolve()
files={native:'CANITY_2.6_Preview_5.exe',dist/'standalone.html':'CANITY_2.6_Preview_5_web.html',
    ROOT/'tools/import_p5_copy.ps1':'import_p5_copy.ps1',ROOT/'LICENSE':'LICENSE'}
for f in ['index.html','index.js','index.wasm']:files[dist/f]=f
for n in ['menu','explore','chase','safe','victory','defeat']:
    for ext in ['mp3','chart.json']:files[dist/'music'/(n+'.'+ext)]='music/'+n+'.'+ext
files[dist/'music/score-manifest.json']='music/score-manifest.json'
for src in files:
    if not src.is_file() or src.stat().st_size==0:raise SystemExit('Missing artifact: '+str(src))
if b'2.6 Preview 5' not in (dist/'index.html').read_bytes() or b'2.6 Preview 5' not in (dist/'standalone.html').read_bytes(): raise SystemExit('Stale Web build')
if '2.6 Preview 5'.encode('utf-16le') not in native.read_bytes(): raise SystemExit('Stale Windows version resource')
if dst.exists():raise SystemExit('Refusing to overwrite a previously staged package: '+str(dst))
dst.mkdir(parents=True);inventory=[]
for src,name in files.items():
    to=dst/name;to.parent.mkdir(exist_ok=True);shutil.copyfile(src,to);b=to.read_bytes()
    inventory.append({'path':name,'size':len(b),'sha256':hashlib.sha256(b).hexdigest()})
    if src.read_bytes()!=b:raise OSError('Copy mismatch: '+str(to))
manifest={'version':'2.6.0-preview.5','local_only':True,'git':sha,'packaging_tool_revision':stager,'files':inventory}
(dst/'build-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'path':str(dst),'git':sha,'files':len(inventory),'native':inventory[0],'offline':inventory[1]},ensure_ascii=True))
