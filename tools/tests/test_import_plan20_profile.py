"""No original save is modified by the explicit v46 profile-copy tool."""
import importlib.util
from pathlib import Path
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
    def test_refused_inputs(self):
        data=envelope(v46());broken=data[:-1]+bytes([data[-1]^1])
        for b in [v46(1),v46(slot=8),data[:40],broken,b"x"*32]:
            with self.subTest(length=len(b)),self.assertRaises(ValueError):imp.inspect_v46(b)
