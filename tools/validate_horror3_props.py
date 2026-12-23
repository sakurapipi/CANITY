"""WCG66 native encounter-art acceptance. Obtain current build objects with build_validate.py
first, or explicitly point at the same baseline build for all untouched objects. No shared
object cache writes. This script links real D3D resources; a CPU fallback cannot pass.
"""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--objects', type=Path, default=root / 'work/codex-build')
parser.add_argument('--resource', type=Path, default=root / 'res/canity_res.o')
parser.add_argument('--out', type=Path, default=root / 'work/depth-test-props')
parser.add_argument('--only', choices=['rooms', 'props'], help='Only for a focused rerun; default covers both.')
a = parser.parse_args()
out, resource = a.out.resolve(), a.resource.resolve()
if 'depth-test' not in str(out) or not resource.is_file():
    raise SystemExit('Use an isolated depth-test directory and native game resource.')
out.mkdir(parents=True, exist_ok=True)
flags = [os.environ.get('CANITY_GCC') or shutil.which('gcc') or 'gcc', '-std=c99',
         '-O2', '-Wall', '-Wextra', '-Werror', '-Iinclude']
objs = sorted(a.objects.resolve().glob('src*.o'))
sources_needed = {'src_render.c.o', 'src_domain_sprites_sprite_room_devices.c.o'}
if not {'src_loop_frame.c.o', *sources_needed}.issubset({p.name for p in objs}):
    raise SystemExit('Missing game platform objects. Build the native game first.')
sources = {'src_render.c.o': 'src/render.c',
           'src_domain_sprites_sprite_room_devices.c.o': 'src/domain/sprites/sprite_room_devices.c'}
for name, source in sources.items():
    subprocess.run([*flags, '-c', source, '-o', out/name], cwd=root, check=True)
link = ['-Wl,--wrap=PlatShowCursor,--wrap=PlatSetCapture,--wrap=PlatSetCursorPos',
        '-lgdi32', '-luser32', '-lwinmm']
for tag, src, embedded in [('rooms', 'tests/test_horror_room_flow.c', 'src_loop_frame.c.o'),
                           ('props', 'tests/test_horror3_props.c', 'src_render.c.o')]:
    if a.only and a.only != tag:
        continue
    selected = [out/p.name if p.name in sources else p for p in objs if p.name != embedded]
    subprocess.run([*flags, src, *selected, resource, *link, '-o', out/(tag+'.exe')], cwd=root, check=True)
    # Never inherit saved maps, a previous run's display preferences or its logs.
    profile = Path(tempfile.mkdtemp(prefix='profile-'+tag+'-', dir=out))
    env = dict(os.environ, CANITY_DATA_DIR=str(profile), CANITY_DATA_DIR_AUTO='0',
               CANITY_GPU_WALL_TEST_LOG='1', CANITY_DEPTH_MODE='combine')
    fle = out/(tag+'-run.txt')
    with fle.open('w') as log:
        run = subprocess.run([out/(tag+'.exe')], cwd=out, env=env, stdout=log, stderr=subprocess.STDOUT)
    print(fle.read_text(errors='replace').splitlines()[-1:], flush=True)
    run.check_returncode()
