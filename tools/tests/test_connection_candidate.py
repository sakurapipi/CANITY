"""Cross-check a local candidate and launch only its native single-player shell on a hidden desktop.
No internet services or existing user profiles; the packaged client is never installed globally.
"""
import argparse, hashlib, json, os, subprocess, sys, tempfile, zipfile
from pathlib import Path

def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def main():
    ap=argparse.ArgumentParser();ap.add_argument('candidate',type=Path);ap.add_argument('--out',type=Path,required=True);args=ap.parse_args()
    release=args.candidate.resolve();manifest=json.loads((release/'final_build_manifest.json').read_text())
    repo=Path(__file__).resolve().parents[2];out={'source':manifest.get('source_commit'),'files':{},'archives':{}}
    if not out['source'] or manifest.get('tracked_changes') is not False:raise ValueError('Final verification requires known clean source.')
    if out['source']!=subprocess.check_output(['git','rev-parse','HEAD'],cwd=repo,text=True).strip():raise ValueError('Use the matching checkout for the packaged artifact audit.')
    for a in manifest['artifacts']:
        p=release/a['path']; assert p.is_file() and p.parent==release and p.stat().st_size==a['size'] and digest(p)==a['sha256'],a
        out['files'][p.name]={'size':a['size'],'sha256':a['sha256']}
        if p.suffix=='.zip':
            with zipfile.ZipFile(p) as z:
                names=z.namelist(); assert len(names)==len(set(names)) and z.testzip() is None
                for n in names:
                    local=(release/n).resolve();assert local.is_relative_to(release/p.stem) and local.is_file()
                    with z.open(n) as f:assert hashlib.file_digest(f,'sha256').hexdigest()==digest(local)
                out['archives'][p.name]=len(names)
    p=release/'CANITY_2.6.0_Connection.exe'; h=release/'CANITY_2.6.0_Connection_Offline.html'
    assert len(out['files'])==5 and p.is_file() and h.is_file()
    assert b'href="./CANITY_2.6.0_Connection.exe"' in h.read_bytes()
    sys.path.insert(0,str(repo/'tools'));from build_connection_final import GCC
    with tempfile.TemporaryDirectory(prefix='canity-final-targeted-') as td:
        scratch=Path(td); driver=scratch/'desktop-smoke.exe'
        subprocess.run([GCC,'-std=c99','-O2','-Wall','-Wextra','-Werror','-municode',
                        str(repo/'tools/connection_winmain_smoke.c'),'-luser32','-o',str(driver)],check=True)
        profile=scratch/'user';profile.mkdir();env=dict(os.environ,USERPROFILE=str(profile),APPDATA=str(profile),LOCALAPPDATA=str(profile),CANITY_AUDIO='off')
        # Previous profiles contain only synthetic markers; never read an actual save.
        sentinels=[]
        for name in ('CANITY-2.6-Preview-7-Training','CANITY-2.6-Preview-6','CANITY-2.53-Local'):
            q=profile/name/'canity0.sav';q.parent.mkdir();q.write_bytes(b'isolated previous build marker');sentinels.append(q)
        stdout=subprocess.check_output([str(driver),str(p),str(profile),'CANITY-2.6.0-Connection','Connection'],env=env,cwd=scratch,text=True,errors='replace')
        assert all(f.read_bytes()==b'isolated previous build marker' for f in sentinels)
        out['winmain']=stdout.strip()
        target=scratch/'user install';target.mkdir()
        # Real package install then undo in scratch, including every supplied file.
        readme=target/'README_Client.txt';readme.write_bytes(b'keep'); extra=target/'unrelated.sav';extra.write_bytes(b'keep2')
        package=release/'CANITY_2.6.0_Connection_Client_Win64';script=package/'install_or_rollback.ps1'
        def install(action):
            return subprocess.check_output(['powershell','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',str(script),
                                            '-Action',action,'-TargetDir',str(target)],env=env,text=True,errors='replace',cwd=scratch)
        install('Install')
        installed=[*list((package/'music').rglob('*')),package/p.name,package/'README_Client.txt']
        for f in installed:
            if f.is_file():assert digest(target/f.relative_to(package))==digest(f)
        install('Rollback')
        assert not (target/'music').exists() and not (target/p.name).exists()
        assert readme.read_bytes()==b'keep' and extra.read_bytes()==b'keep2'
        out['real_install_and_rollback']='byte-matched all installed payloads; original README and unrelated save unchanged'
    args.out.write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))
if __name__=='__main__':main()
