"""Localization build gate regression (no system font or Pillow required)."""
import sys
import unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'l10n'))
from cjk_coverage import strip_comments_and_collect,read_atlas,required_origins,verify

class CoverageTest(unittest.TestCase):
    def test_c_literals_and_escapes(self):
        source=r'''
            /* "a missing glyph: ?" */
            const char *s="\u9752" /* comment */ "\u6846";
            const char *t="\xe7\x83" "\x9f"; // byte-split UTF-8
            const char *u="\347\201\254";
            const char *escaped="quote: \" / comment: /* test */ \\";
            int x='"'; // not a C string
        '''
        self.assertEqual(strip_comments_and_collect(source),set(map(chr,(0x9752,0x6846,0x70df,0x706c))))
    def test_live_atlas(self):
        a=read_atlas(ROOT/'src/cjk_glyphs.c');r=required_origins(ROOT)
        self.assertEqual(set(r)-set(a),set())
        # Assert the actual atlas contains the bitmap data at all sizes,
        # particularly the previously invisible dial/hud/steam wording.
        for cp in [0x9752,0x6846,0x84b8,0x853d,0x8584,0x88c2]:
            self.assertEqual(set(a[cp]),{1,2,3,4})
            for scale,bits in a[cp].items():
                self.assertEqual(len(bits),12*scale)
                self.assertTrue(any(bits))
        self.assertTrue(verify(ROOT,quiet=True))

if __name__=='__main__':
    unittest.main()
