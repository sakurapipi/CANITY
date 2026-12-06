"""Start one isolated CANITY design experiment, or run the native assertion harness."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile
if __package__:
    from .import_plan20_profile import validate_native_save_directory
else:
    from import_plan20_profile import validate_native_save_directory

MODES = ('ghost','sealed','rescue','slow120','slow30','slow15','slow8','warden','warden-control','mimic')
ARMS = ('off', 'mismatch', *MODES, 'economy')  # last arm exercises live settlement with no trial flag

def isolated_env(root, mode):
    # The game additionally requires the trial name to equal this exact directory suffix.
    directory = root / ('plan20-trial-' + mode)
    # The native save layer uses the Windows ANSI code page; Python's ability to
    # create a Unicode folder is not proof that this game can load its profile.
    validate_native_save_directory(directory)
    directory.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ, CANITY_DATA_DIR=str(directory))
    env.pop('CANITY_DATA_DIR_AUTO', None)
    env.pop('CANITY_PLAN20_TRIAL', None)
    if mode not in ('off', 'economy'):
        env['CANITY_PLAN20_TRIAL'] = 'rescue' if mode == 'mismatch' else mode
    return directory, env

def run(exe, root, mode, test=False):
    directory, env = isolated_env(root, mode)
    return subprocess.run([str(exe), *([mode] if test else [])], cwd=directory if test else exe.parent, env=env, check=False).returncode

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument('--trial', choices=MODES)
    group.add_argument('--test-harness', action='store_true', help='exe is the binary built from tests/plan20_prototypes_native.c')
    p.add_argument('--root', type=Path, help='parent directory for a persistent opt-in profile (manual runs only)')
    a = p.parse_args()
    try:
        exe=a.exe.resolve(strict=True)
        return dispatch(a, exe, p)
    except OSError as error:
        p.exit(1, f"Cannot start experiment: {error}. Select an existing Windows game EXE and a writable profile folder.\n")
    except ValueError as error:
        p.exit(1, f"{error} For a manual trial, pass --root with a supported path; for the test harness, set TEMP/TMP.\n")

def dispatch(a, exe, p):
    if a.test_harness:
        if a.root is not None: p.error('test runs use fresh temp directories only')
        with tempfile.TemporaryDirectory(prefix='canity-native-trials-') as temp:
            return int(any([run(exe, Path(temp), mode, True) != 0 for mode in ARMS]))
    root=(a.root or Path(tempfile.gettempdir())/'CANITY-Plan20-Lab').resolve()
    return run(exe, root, a.trial)

if __name__ == '__main__':
    raise SystemExit(main())
