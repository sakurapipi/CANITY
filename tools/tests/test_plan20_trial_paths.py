"""Check profile isolation and what counts as a verified native trial."""
from contextlib import redirect_stdout, redirect_stderr
from io import StringIO
import importlib.util
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
TOOLS = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("trial_runner", TOOLS / "run_plan20_trials.py")
trials = importlib.util.module_from_spec(spec)
with patch.object(sys, "path", [str(TOOLS), *sys.path]):
    spec.loader.exec_module(trials)


class TrialPaths(unittest.TestCase):
    def test_accepted_root_is_passed_to_child_and_persists(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(trials.subprocess, "run") as spawn:
            root = Path(tmp) / "profile with spaces"
            expected = root / "plan20-trial-ghost"
            expected.mkdir(parents=True)
            marker = expected / "progress"; marker.write_bytes(b"keep")
            spawn.return_value.returncode = 23
            self.assertEqual(trials.run(TOOLS / "canity.exe", root, "ghost"), 23)
            self.assertEqual(spawn.call_args.kwargs["env"]["CANITY_DATA_DIR"], str(expected))
            self.assertEqual(marker.read_bytes(), b"keep")



    def test_manual_off_is_reachable_and_does_not_share_a_treatment_profile(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(trials.subprocess, "run") as spawn:
            root = Path(tmp)
            inherited = {"CANITY_PLAN20_TRIAL": "ghost", "CANITY_DATA_DIR_AUTO": "1",
                         "CANITY_DATA_DIR": str(root / "do-not-touch")}
            spawn.return_value.returncode = 0
            for arm in ("off", "ghost"):
                with patch.dict(os.environ, inherited), patch.object(sys, "argv", [
                    "run_plan20_trials.py", sys.executable, "--trial", arm, "--root", str(root)
                ]):
                    self.assertEqual(trials.main(), 0)
                env = spawn.call_args.kwargs["env"]
                self.assertEqual(env["CANITY_DATA_DIR"], str(root / ("plan20-trial-" + arm)))
                self.assertNotIn("CANITY_DATA_DIR_AUTO", env)
                self.assertEqual(env.get("CANITY_PLAN20_TRIAL"), None if arm == "off" else "ghost")
            self.assertFalse((root / "do-not-touch").exists())

    def test_harness_rejects_silent_wrong_zero_or_stale_receipt(self):
        cases = ((0, b"fixture detail\r\nghost: 21 checks passed\r\n", 0),
                 (0, b"", 1), (0, b"off: 21 checks passed\n", 1),
                 (0, b"ghost: 0 checks passed", 1),
                 (0, b"ghost: 21 checks passed\nother suite", 1),
                 (17, b"ghost: 21 checks passed", 17))
        with tempfile.TemporaryDirectory() as tmp, patch.object(trials.subprocess, "run") as spawn:
            for code, stdout, expected in cases:
                with self.subTest(code=code, stdout=stdout), redirect_stdout(StringIO()), redirect_stderr(StringIO()):
                    spawn.return_value = subprocess.CompletedProcess([], code, stdout=stdout)
                    self.assertEqual(trials.run(Path(sys.executable), Path(tmp), "ghost", test=True), expected)

    def test_cli_file_as_root_reports_an_actionable_error(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "existing file"
            root.write_bytes(b"unchanged")
            result = subprocess.run([sys.executable, str(spec.origin), str(root),
                                     "--trial", "ghost", "--root", str(root)],
                                    capture_output=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn(b"writable profile folder", result.stderr)
            self.assertNotIn(b"Traceback", result.stderr)
            self.assertEqual(root.read_bytes(), b"unchanged")

    @unittest.skipUnless(os.name == "nt", "native Windows path limits")
    def test_win32_snapshot_boundary_is_checked_before_creating_profile(self):
        # Synthetic absolute ASCII paths: this validator is side-effect-free.
        # The real account name and test workspace must not affect the byte boundary.
        for size, rejected in ((234, False), (235, True)):
            root = Path("C:/" + "x" * (size - 3))
            self.assertEqual(len(str(root)), size)
            if rejected:
                with self.assertRaisesRegex(ValueError, "too long"):
                    trials.validate_native_save_directory(root)
            else:
                trials.validate_native_save_directory(root)

    @unittest.skipUnless(os.name == "nt", "native Windows code page")
    def test_unreadable_explicit_or_temp_root_is_refused_before_launch(self):
        char = "\U0001f3ae"
        try: supported = char.encode("mbcs", "strict").decode("mbcs", "strict") == char
        except UnicodeError: supported = False
        if supported: self.skipTest("test character is natively supported")
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp)
            invalid_exe = base / "canity.exe"; invalid_exe.write_bytes(b"fixture; not an executable")
            for mode in ("explicit", "default", "harness"):
                bad = base / (mode + char)
                options = ["--trial", "ghost"]
                env = dict(os.environ, PYTHONIOENCODING="ascii", PYTHONDONTWRITEBYTECODE="1")
                if mode == "explicit":
                    options.extend(["--root", str(bad)])
                else:
                    bad.mkdir()
                    for key in ("TEMP", "TMP", "TMPDIR"): env[key] = str(bad)
                    if mode == "harness": options = ["--test-harness"]
                with self.subTest(mode=mode):
                    res = subprocess.run([sys.executable, str(spec.origin), str(invalid_exe), *options],
                                         env=env, capture_output=True)
                    self.assertEqual(res.returncode, 1)
                    self.assertIn(b"Windows code page", res.stderr)
                    self.assertNotIn(b"Traceback", res.stderr)
                    self.assertIn(b"--root", res.stderr)
                    self.assertEqual(list(bad.glob("*")), [])
                    if mode == "explicit": self.assertFalse(bad.exists())
