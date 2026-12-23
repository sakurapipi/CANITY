"""Run after tools/build_validate.py --build-only on the assembled Windows checkout."""
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
from build_sources import game_sources


def main():
    compiler = os.environ.get('CANITY_GCC') or shutil.which('gcc')
    if not compiler:
        sys.exit('Set CANITY_GCC or put gcc on PATH.')
    env = os.environ.copy()
    env['PATH'] = str(Path(compiler).resolve().parent) + os.pathsep + env.get('PATH', '')
    cache = ROOT / 'work' / 'codex-build'
    # The probe includes render.c to measure the actual embedded mesh vertices.
    objects = [cache / (s.relative_to(ROOT).as_posix().replace('/', '_') + '.o')
               for s in game_sources(ROOT) if s != ROOT / 'src' / 'render.c']
    resource = ROOT / 'res' / 'canity_res.o'
    if not all(x.is_file() for x in [*objects, resource]):
        sys.exit('Build the candidate first with tools/build_validate.py --build-only.')
    with tempfile.TemporaryDirectory(prefix='CANITY-creature-test-') as temp:
        profile = Path(temp, 'profile')
        profile.mkdir()
        env.update(CANITY_DATA_DIR=str(profile), CANITY_DATA_DIR_AUTO='0')
        exe = Path(temp, 'creature-test.exe')
        subprocess.run([compiler, 'tests/test_renewal_creatures_native.c', '-Iinclude',
                        '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', *objects,
                        resource, '-lgdi32', '-luser32', '-lwinmm', '-o', exe],
                       env=env, cwd=ROOT, check=True)
        subprocess.run([exe], env=env, cwd=temp, check=True)


if __name__ == '__main__':
    main()
