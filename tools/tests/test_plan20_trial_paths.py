"""Manual trials must never launch into a profile the native game cannot read."""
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
