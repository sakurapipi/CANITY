"""Read-only hash comparison of recorded original Final packages & selected old linker response files."""
import argparse,hashlib,json,zipfile
from pathlib import Path
def sha(f):
    with f.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()
def main():
    ap=argparse.ArgumentParser();ap.add_argument('original',type=Path);ap.add_argument('package',type=Path);ap.add_argument('--out',type=Path,required=True);a=ap.parse_args()
    tree=a.original.resolve();package=a.package.resolve();m=json.loads((package/'final_build_manifest.json').read_text(encoding='utf8'))
    result={'artifacts':{},'archives':{},'link_inputs':{}}
    for row in m['artifacts']:
        p=package/row['path'];assert p.parent==package
        assert p.stat().st_size==row['size'] and sha(p)==row['sha256'];result['artifacts'][p.name]=row['sha256']
        if p.suffix=='.zip':
            with zipfile.ZipFile(p) as z:
                assert z.testzip() is None
                for n in z.namelist():
                    local=(package/n).resolve();assert local.is_relative_to(package/p.stem)
                    with z.open(n) as f:assert hashlib.file_digest(f,'sha256').hexdigest()==sha(local)
                result['archives'][p.name]=len(z.namelist())
    names=['matrix-audit/audit_objs.rsp','net-soak/srv.rsp','perf-smoke-v2/perf.rsp','solo-regression-v2/objs.rsp']
    for n in names:
        rsp=tree/'work/final-qa'/n;same=0;diff=[];missing=[]
        for line in rsp.read_text(encoding='utf8').splitlines():
            if not line.strip():continue
            inp=Path(line.strip().strip('"')).resolve();target=tree/'work/final-build'/inp.name
            if not (inp.is_relative_to(tree) and inp.is_file() and target.is_file()):missing.append(inp.name);continue
            if sha(inp)==sha(target):same+=1
            else:diff.append(inp.name)
        result['link_inputs'][n]=dict(same=same,different=diff,missing=missing)
    a.out.parent.mkdir(parents=True,exist_ok=True);a.out.write_text(json.dumps(result,indent=2),encoding='utf8');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
