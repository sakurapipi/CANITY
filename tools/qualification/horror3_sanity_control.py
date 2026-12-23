"""Create an exact candidate minus *only* this round's visual perception patch.
This prevents unrelated new architecture, creatures or localization from
invalidating the calm/off/HUD A/B controls. Never changes the worktree.
"""
from pathlib import Path
import argparse,subprocess,zipfile,tempfile
R=Path(__file__).resolve().parents[2]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('out',type=Path);ap.add_argument('--patch-commit',default='b17ccf32b3');a=ap.parse_args()
 out=a.out.resolve();out.mkdir(exist_ok=False,parents=True)
 rev=subprocess.check_output(['git','rev-parse','HEAD'],cwd=R,text=True).strip()
 with tempfile.TemporaryDirectory() as temp:
  arc=Path(temp)/'tree.zip'
  subprocess.run(['git','archive','-o',arc,rev,'include','src','res'],cwd=R,check=True)
  with zipfile.ZipFile(arc) as z:z.extractall(out)
  patch=subprocess.check_output(['git','diff','--binary',a.patch_commit+'^',a.patch_commit,'--','src/render.c','src/domain/render/render_workers.inc','src/domain/render/render_sanity_fold.inc'],cwd=R)
  for opts in [['--check'],[]]:
   subprocess.run(['git','apply','--no-index','--reverse',*opts,'-'],cwd=out,input=patch,check=True)
 (out/'control-provenance.txt').write_text(f'Exact git archive {rev} src/include/res, reverse only perception patch {a.patch_commit} for the render translation unit. No other source difference. Runtime actual native perspectives are compared by tools/verify_perception_fold.py.\n',encoding='utf8')
 print(out)
if __name__=='__main__':main()
