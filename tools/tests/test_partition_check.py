"""Regress the private game-header boundary on isolated source trees."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import partition_check


class PrivateGameHeaderTests(unittest.TestCase):
    def findings(self, files):
        with tempfile.TemporaryDirectory() as root, patch.object(partition_check, 'ROOT', root):
            for name, source in files.items():
                path = Path(root, name)
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(source, encoding='utf-8')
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


if __name__ == '__main__':
    unittest.main()
