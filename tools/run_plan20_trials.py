"""Start one isolated CANITY design experiment, or run the native assertion harness."""
import argparse
from pathlib import Path
import os
import re
import subprocess
import sys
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
    env = dict(os.environ, CANITY_DATA_DIR=str(directory), CANITY_PLAN20_PROFILE="1")
    env.pop('CANITY_DATA_DIR_AUTO', None)
    env.pop('CANITY_PLAN20_TRIAL', None)
    if mode not in ('off', 'economy'):
        env['CANITY_PLAN20_TRIAL'] = 'rescue' if mode == 'mismatch' else mode
    return directory, env

def run(exe, root, mode, test=False):
    directory, env = isolated_env(root, mode)
    if not test:
        return subprocess.run([str(exe)], cwd=exe.parent, env=env, check=False).returncode
    result = subprocess.run([str(exe), mode], cwd=directory, env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, check=False)
    if result.stdout:
        print(result.stdout.decode('utf-8', errors='replace').replace('\r\n', '\n'), end='', flush=True)
    if result.returncode:
        return result.returncode
    if not has_arm_receipt(mode, result.stdout):
        print(f'{mode}: missing final native assertion receipt for this arm.', file=sys.stderr)
        return 1
    return 0


def has_arm_receipt(mode, output):
    """Require the final non-blank native harness line, not merely a clean exit."""
    lines = output.rstrip().splitlines()
    return bool(lines and re.fullmatch(re.escape(mode.encode('ascii')) +
                                       rb': [1-9][0-9]* checks passed', lines[-1]))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('exe', type=Path)
    group = p.add_mutually_exclusive_group(required=True)
    group.add_argument('--trial', choices=('off', *MODES),
                       help='off starts the same candidate with an isolated control profile and no prototype flag')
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
