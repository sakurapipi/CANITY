"""Targeted reversible installer checks; only generated, temporary fixture files."""
import argparse, json, shutil, subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

def test(script:Path):
    with TemporaryDirectory(prefix='canity-install-probe-') as tmp:
        root=Path(tmp);pkg=root/'package'; dst=root/'isolated'; pkg.mkdir();dst.mkdir()
        (pkg/'music/suite').mkdir(parents=True)
        for name in ('CANITY_2.6.0_Connection.exe','README_Client.txt','music/suite/sample.ogg'):
            (pkg/name).write_bytes(('new:'+name).encode())
        target=pkg/'install_or_rollback.ps1';shutil.copyfile(script,target)
        def run(action,ok=True):
            p=subprocess.run(['powershell','-NoProfile','-NonInteractive','-ExecutionPolicy','Bypass','-File',str(target),
                              '-Action',action,'-TargetDir',str(dst)],capture_output=True,text=True,errors='replace')
            assert (p.returncode==0)==ok,(action,p.stdout,p.stderr)
        old={'CANITY_2.6.0_Connection.exe':b'previous exe','README_Client.txt':b'previous notes','canity0.sav':b'original save','sibling.exe':b'keep'}
        for name,val in old.items():(dst/name).write_bytes(val)
        def check_old():
            for name,val in old.items():assert (dst/name).read_bytes()==val,name
        run('Install');assert (dst/'README_Client.txt').read_bytes()==(pkg/'README_Client.txt').read_bytes()
        run('Rollback');check_old();assert not (dst/'music').exists()
        # Preexisting custom asset with same name is restored along with unrelated sibling.
        (dst/'music/suite').mkdir(parents=True);(dst/'music/other.ogg').write_bytes(b'custom');(dst/'music/suite/sample.ogg').write_bytes(b'previous sample')
        run('Install');(pkg/'README_Client.txt').write_bytes(b'update two')
        run('Install');assert (dst/'README_Client.txt').read_bytes()==b'update two'
        (dst/'README_Client.txt').write_bytes(b'user edits')
        run('Rollback',False);assert (dst/'README_Client.txt').read_bytes()==b'user edits'
        (dst/'README_Client.txt').write_bytes(b'update two');run('Rollback')
        assert (dst/'README_Client.txt').read_bytes()==b'new:README_Client.txt'
        run('Rollback');check_old();assert (dst/'music/suite/sample.ogg').read_bytes()==b'previous sample' and (dst/'music/other.ogg').read_bytes()==b'custom'
        run('Rollback',False)
        return {'fresh_music_removed':True,'existing_readme_and_music_restored':True,'saves_and_unrelated_files_preserved':True,'stacked_install_rollback':True,'postinstall_edit_preserved':True}
if __name__=='__main__':
    a=argparse.ArgumentParser();a.add_argument('script',type=Path);args=a.parse_args();print(json.dumps(test(args.script)))
