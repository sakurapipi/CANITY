"""Regress private headers and API ownership on isolated source trees."""
import sys
import tempfile
import unittest
from contextlib import contextmanager
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import partition_check


@contextmanager
def source_tree(files):
    with tempfile.TemporaryDirectory() as root, patch.object(partition_check, 'ROOT', root):
        for name, source in files.items():
            path = Path(root, name)
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(source, encoding='utf-8')
        yield


class PrivateGameHeaderTests(unittest.TestCase):
    def findings(self, files):
        with source_tree(files):
            return sorted((path, line) for path, line, _ in partition_check.check_game_h_is_private([]))

    def test_private_transitive_routes_are_blocked(self):
        self.assertEqual(self.findings({
            'src/feature.c': '#include "feature.h"\n',
            'include/feature.h': '#pragma once\n# include "./game.h"\n',
            'src/detail.inc': '#include <../include/game.h>\n',
            'src/domain/private.h': '#/**/include "GAME.H"\n',
        }), [('include/feature.h', 2), ('src/detail.inc', 1), ('src/domain/private.h', 1)])

    def test_owner_is_an_exact_file_not_a_prefix(self):
        files = {name: '#include "game.h"\n' for name in
                 ('src/game.c', 'tests/test_runtime.c', 'src/game.copy.c', 'src/feature.c')}
        self.assertEqual(self.findings(files), [('src/feature.c', 1), ('src/game.copy.c', 1)])

    def test_comments_strings_and_unrelated_names_are_not_includes(self):
        self.assertFalse(self.findings({'src/domain.c':
            '/* text\n#include "game.h"\n*/\n// #include <game.h>\n'
            'const char *doc = "#include <game.h>";\n#include "endgame.h"\n'}))

    def test_physical_line_numbers_survive_line_continuations(self):
        self.assertEqual(self.findings({'include/view.h':
            '// comment continues \\\n#include "game.h"\n'
            '#inc\\\nlude "ga\\\nme.h"\n#include <world_api.h>\n#include "game.h"\n'}),
            [('include/view.h', 3), ('include/view.h', 7)])


class SymbolOwnershipTests(unittest.TestCase):
    def findings(self, files, *headers):
        owners = {header: partition_check.SYMBOL_OWNERS[header] for header in headers}
        with source_tree(files), patch.object(partition_check, 'SYMBOL_OWNERS', owners):
            return partition_check.check_symbol_ownership()

    def test_platform_variants_stay_in_their_real_owner_paths(self):
        implementation = 'int AudioReady(void) { return 1; }\n'
        files = {
            'include/audio.h': 'int AudioReady(void);\n',
            'src/audio.c': implementation, 'src/audio_web.c': implementation,
        }
        self.assertEqual(self.findings(files, 'audio.h'), [])
        files['src/platform/audio.c'] = implementation
        self.assertEqual(self.findings(files, 'audio.h'), [('AudioReady', 'audio.h', 'src/platform/audio.c')])

    def test_typed_multiline_public_definition_in_fragment_is_not_invisible(self):
        self.assertEqual(self.findings({
            'include/tutorial.h': 'extern const Scene *\n TutorialScene(int stage);\n',
            'src/loop_tutorial.c': 'const Scene *TutorialScene(int stage) { return 0; }\n',
            'src/platform/compat.inc': 'const Scene *\n TutorialScene(int stage) { return 0; }\n',
        }, 'tutorial.h'), [('TutorialScene', 'tutorial.h', 'src/platform/compat.inc')])

    def test_comments_macros_prototypes_and_static_helpers_do_not_define_public_api(self):
        files = {
            'include/calibration.h': '/*\nint Unused(void);\n*/\nint Calibrate(void);\n',
            'src/loop_calibration.c': 'int Calibrate(void) { return 1; }\n',
            'src/loop_items.c':
                '// int Calibrate(void) { return 0; }\n'
                '/*\nint Calibrate(void) { return 0; }\n*/\n'
                '#define BODY int Calibrate(void) { return 0; }\n'
                'int Calibrate(void);\nstatic\nint Calibrate(void) { return 0; }\n',
        }
        self.assertEqual(self.findings(files, 'calibration.h'), [])
        del files['src/loop_calibration.c']
        self.assertEqual(self.findings(files, 'calibration.h'), [('Calibrate', 'calibration.h', None)])

    def test_registered_header_cannot_disappear_without_updating_the_boundary(self):
        self.assertEqual(self.findings({}, 'tutorial.h'), [(None, 'tutorial.h', None)])


if __name__ == '__main__':
    unittest.main()
