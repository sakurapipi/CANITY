"""No original save is modified by the explicit v46 profile-copy tool."""
import importlib.util
from pathlib import Path
import os
import subprocess
import sys
import struct
import tempfile
import unittest
spec=importlib.util.spec_from_file_location("candidate_import",Path(__file__).parents[1]/"import_plan20_profile.py")
imp=importlib.util.module_from_spec(spec);spec.loader.exec_module(imp)
def v46(active=0,slot=1):
    b=bytearray(18576);struct.pack_into("<II",b,0,0x43414E32,46)
    struct.pack_into("<i",b,76,active);struct.pack_into("<i",b,11744,slot)
    return b
def envelope(b):
    p=struct.pack("<IIIHHI",1,1,0,255,1,len(b))+b
    h=2166136261
    for val in p:h=((h ^ val)*16777619)&0xffffffff
    return struct.pack("<IIIII",0x56415343,1,123,h,len(p))+p
class ImportTest(unittest.TestCase):
    def test_copy_does_not_replace_or_modify_source(self):
        for c in [bytes(v46()),envelope(v46())]:
            with self.subTest(container=c[:4]),tempfile.TemporaryDirectory() as tmp:
                original=Path(tmp)/"canity1.sav";dest=Path(tmp)/"candidate"
                original.write_bytes(c);p=imp.copy_profile(original,dest)
                self.assertEqual(p.name,"canity-p20-1.sav");self.assertEqual(p.read_bytes(),c)
                with self.assertRaises(ValueError):imp.copy_profile(original,dest)
                self.assertEqual(original.read_bytes(),c)
                with self.assertRaises(ValueError):imp.copy_profile(original,original.parent)
    @unittest.skipUnless(os.name=="nt", "native Windows ANSI profile path")
    def test_unreadable_destination_is_rejected_before_copy(self):
        suffix="\U0001f3ae"
        try: representable=suffix.encode("mbcs").decode("mbcs")==suffix
        except UnicodeError: representable=False
        if representable: self.skipTest("this Windows ANSI code page can represent the test character")
        with tempfile.TemporaryDirectory() as t:
            source=Path(t)/"source.sav"; original=envelope(v46(slot=2));source.write_bytes(original)
            parent=Path(t)/("candidate-"+suffix);dest=parent/"saves"
            run=subprocess.run([sys.executable,str(spec.origin),str(source),str(dest)],
                               env=dict(os.environ,PYTHONIOENCODING="ascii"),capture_output=True)
            self.assertEqual(run.returncode,1)
            self.assertIn(b"Windows code page",run.stderr)
            self.assertTrue(run.stderr.isascii())
            self.assertFalse(parent.exists())
            self.assertEqual(source.read_bytes(),original)

    def test_success_with_ascii_redirect_and_unicode_source(self):
        with tempfile.TemporaryDirectory() as t:
            # The native game never opens the source: only the target matters.
            source=Path(t)/"source-\U0001f3ae.sav"; original=envelope(v46(slot=1));source.write_bytes(original)
            # On Windows use a non-ASCII but natively representable directory if possible.
            name="candidate"
            for ch in ("\u5b58", "\u00e9", "\u0422"):
                try: ok=os.name!="nt" or ch.encode("mbcs").decode("mbcs")==ch
                except UnicodeError: ok=False
                if ok: name+=ch;break
            dest=Path(t)/name
            run=subprocess.run([sys.executable,str(spec.origin),str(source),str(dest)],
                               env=dict(os.environ,PYTHONIOENCODING="ascii"),capture_output=True)
            self.assertEqual(run.returncode,0,run.stderr)
            self.assertIn(b"Copied",run.stdout)
            self.assertEqual((dest/"canity-p20-1.sav").read_bytes(),original)
            self.assertEqual(source.read_bytes(),original)


    @unittest.skipUnless(os.name=="nt", "native Windows save path boundary")
    def test_import_uses_native_compatible_staging_path(self):
        with tempfile.TemporaryDirectory() as tmp:
            parent=Path(tmp)
            if len(str(parent)) >= 233:
                self.skipTest("temp path already reaches the Windows save limit")
            source=parent/"v46.sav"; original=bytes(v46()); source.write_bytes(original)
            dest=parent/("x"*(234-len(str(parent))-1))
            self.assertEqual(len(str(dest)),234)
            result=imp.copy_profile(source,dest)
            self.assertEqual(result.read_bytes(),original)
            self.assertEqual(list(dest.iterdir()),[result])
            self.assertEqual(source.read_bytes(),original)

    def test_refused_inputs(self):
        data=envelope(v46());broken=data[:-1]+bytes([data[-1]^1])
        for b in [v46(1),v46(slot=8),data[:40],broken,b"x"*32]:
            with self.subTest(length=len(b)),self.assertRaises(ValueError):imp.inspect_v46(b)
