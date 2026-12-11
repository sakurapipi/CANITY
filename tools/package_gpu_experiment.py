"""Stage only the private local D3D11 experiment; never touches Desktop or publishes."""
from pathlib import Path
import json, os, shutil, subprocess, sys
from build_sources import game_sources
from build_cache import file_digest, include_digest, inputs_digest
root=Path(__file__).resolve().parents[1]
out=root/'dist'/'GPU-Assist-Experiment'
runtime=out/'Runtime';runtime.mkdir(parents=True,exist_ok=True)
summary=json.loads((root/'work/codex-build/validation-summary.json').read_text())
if not (summary['passed'] and summary['source_inputs_sha256']==inputs_digest(root,game_sources(root)) and summary['include_sha256']==include_digest(root)):
    sys.exit('Clean current C99 build required (tools/build_validate.py --build-only).')
gcc=os.getenv('CANITY_GCC') or shutil.which('gcc')
if not gcc:sys.exit('Set CANITY_GCC to the local Win64 compiler')
launcher=out/'Start GPU Auto.exe'
subprocess.run([gcc,'-std=c99','-O2','-Wall','-Wextra','-Werror',str(root/'tools/launch_gpu_experiment.c'),'-mwindows','-o',str(launcher)],check=True)
shutil.copyfile(launcher,out/'Start CPU Only.exe')
shutil.copyfile(root/'canity_verify.exe',runtime/'CANITY-GPU-Experiment.bin')
music=runtime/'music';music.mkdir(exist_ok=True)
for p in sorted(list((root/'music').glob('*.mp3'))+list((root/'music').glob('*.json'))):
    shutil.copyfile(p,music/p.name)
for rel in ['LICENSE','l10n/OFL-NotoSansSC.txt','third_party/minimp3/minimp3-LICENSE.txt']:
    p=root/rel;shutil.copyfile(p,runtime/p.name)
shutil.copyfile(root/'docs/GPU-ASSIST-EXPERIMENT.md',out/'README.md')
files=[p for p in out.rglob('*') if p.is_file() and p.name!='manifest.json' and 'TestProfile' not in p.relative_to(out).parts]
manifest={'experiment_only':True,'base':'23ad5e6','head':subprocess.check_output(['git','rev-parse','HEAD'],cwd=root,text=True).strip(),
          'build_sources':summary['source_inputs_sha256'],'build_includes':summary['include_sha256'],
          'files':{str(p.relative_to(out)):file_digest(p) for p in sorted(files)}}
(out/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
print(out, '\npayload_sha256=',manifest['files'][str(Path('Runtime/CANITY-GPU-Experiment.bin'))])
