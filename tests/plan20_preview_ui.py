"""Offline source contracts for release identity and Plan 2.0 UI."""
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]


def source(path):
    return (ROOT / path).read_text(encoding="utf-8")


class PreviewUi(unittest.TestCase):
    def test_release_identity(self):
        header = source("include/common.h")
        version = re.search(r'^#define CANITY_VERSION_STR "([^"]+)"', header, re.M)[1]
        identity = re.fullmatch(r"(\d+\.\d+\.\d+)(?:-(?:rc([1-9]\d*)|rce|beta|preview\.([1-9]\d*)))?", version)
        self.assertIsNotNone(identity, version)
        base, rc, preview = identity.groups()
        display = re.search(r'^#define CANITY_DISPLAY_VERSION (.+)$', header, re.M)[1]
        if display == '"v" CANITY_VERSION_STR':
            title_prefix = 'CANITY | '
        else:
            major, minor, patch = base.split(".")
            suffix = "Beta" if version.endswith("-beta") else "RCE" if version.endswith("-rce") else f"RC{rc}" if rc else "Final"
            if preview:
                self.assertEqual(display, f'"{major}.{minor} Preview {preview}"' if patch == "0" else f'"{base} Preview {preview}"')
            else:
                self.assertEqual(display, f'"{major}.{minor}{patch} {suffix}"')
            title_prefix = 'CANITY '
        self.assertIn(f'CreateWindowEx(0, CLASS_NAME, "{title_prefix}" CANITY_DISPLAY_VERSION',
                      source("src/main.c"))
        menu = source("src/domain/ui/ui_menu.c")
        self.assertRegex(menu, r'UiFitSettingLine\([^\n]*CANITY_DISPLAY_VERSION,UI_INK_DIM,1\);')
        self.assertRegex(menu, r'DrawTextSmallLiteralWin\([^\n]*CANITY_DISPLAY_VERSION,UI_INK_DIM\);')
        resource = source("res/canity.rc")
        numeric_version = base.replace(".", ",") + "," + ("6" if version.endswith("-beta") else rc or preview or "0")
        self.assertRegex(resource, r'(?m)^\s*FILEFLAGS\s+0x0+L$')
        for name in ("FILEVERSION", "PRODUCTVERSION"):
            self.assertRegex(resource, rf'(?m)^\s*{name}\s+{numeric_version}$')
        for name in ("FileVersion", "ProductVersion"):
            self.assertRegex(resource, rf'VALUE\s+"{name}",\s*"{re.escape(version)}"')

    def test_refund_and_tier_text_are_the_localized_runtime_values(self):
        ui = source("src/domain/ui/ui_menu.c")
        tbl = {e: z for e, z, *_ in
               (line.split("\t") for line in source("l10n/zh.tsv").splitlines()
                if "\t" in line and not line.startswith("#"))}
        generated = source("src/lang_table.inc")
        facts = ["STARTING MIN.", "ON DEATH AT THIS TIER", "%d%% of remaining run gold",
                 "Contract + starting gold set the minimum tier.",
                 "Spending later cannot lower that tier.", "Gold is taken at departure.",
                 "The contract minimum still applies at 0 gold."]
        for en in facts:
            self.assertIn(f'Tr("{en}","{tbl[en]}")', ui)
            self.assertIn(f'{{ "{en}", "{tbl[en]}" }}', generated)
        self.assertEqual(tbl[facts[2]], "剩余局内金币的 %d%%")
        self.assertNotIn("失败本金返还", generated)
        bank = ui.split("static void DrawBankPage(void) {", 1)[1].split("/* All four", 1)[0]
        self.assertIn("tier=PreviewThreatTier()", bank)
        self.assertIn("ThreatTierRefundPercent(tier)", bank)
        self.assertIn("ThreatTierLabel(tier)", bank)
        # Match the real wallet's death branch, not a separate design formula.
        wallet = source("src/wallet.c").split("int WalletPreviewSettle(", 1)[1].split("return gain;", 1)[0]
        self.assertRegex(wallet, r'carryGold > 0 \? carryGold : 0\) \* ThreatTierRefundPercent\(CurrentRunThreatTier\(\)\)')
        atlas = set(re.findall(r'U\+([0-9A-F]+) ', source("src/cjk_glyphs.c")))
        self.assertFalse({f'{ord(c):04X}' for en in facts for c in tbl[en] if ord(c) > 127} - atlas)


if __name__ == "__main__":
    unittest.main()
