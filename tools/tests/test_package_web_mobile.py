"""Local mobile packaging must refuse incomplete browser distributions."""
from pathlib import Path
import hashlib
import json
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package_web_mobile as pkg


class TestWebPackage(unittest.TestCase):
    def setUp(self):
        t=tempfile.TemporaryDirectory()
        self.addCleanup(t.cleanup)
        self.root=Path(t.name)
        self.pack=self.root/'native'
        self.pack.mkdir()
        (self.root/'work').mkdir()
        (self.root/'work/latest_playable_path.txt').write_text(str(self.pack), encoding='utf-8')
        self.info={'handoff':'notes.md', 'web_included':False, 'acceptance_tests_run':True}

    def test_native_latest_does_not_create_a_broken_mobile_package(self):
        (self.pack/'build-info.json').write_text(json.dumps(self.info), encoding='utf-8')
        with patch.object(pkg, 'ROOT', self.root), self.assertRaisesRegex(SystemExit, 'Windows-only'):
            pkg.main()
        self.assertFalse(list(self.root.glob('native_*')))

    def test_web_assets_must_match_the_source_package(self):
        for name in pkg.REQUIRED_WEB_FILES:
            (self.pack/name).write_bytes(name.encode('ascii'))
        music=self.pack/'music'
        music.mkdir()
        for scene in ('menu', 'explore', 'chase', 'safe', 'victory', 'defeat'):
            (music/f'{scene}.mp3').write_bytes(scene.encode('ascii'))
        self.info['web_included']=True
        self.info['web_sha256']={name:hashlib.sha256(name.encode('ascii')).hexdigest()
                                for name in pkg.REQUIRED_WEB_FILES}
        pkg.require_web_package(self.pack, self.info)
        (self.pack/'index.wasm').write_bytes(b'stale')
        with self.assertRaisesRegex(SystemExit, 'index.wasm'):
            pkg.require_web_package(self.pack, self.info)

    def test_valid_web_pack_does_not_inherit_native_acceptance(self):
        from zipfile import ZipFile
        for name in pkg.REQUIRED_WEB_FILES:
            (self.pack/name).write_bytes(name.encode('ascii'))
        music=self.pack/'music'
        music.mkdir()
        for scene in ('menu', 'explore', 'chase', 'safe', 'victory', 'defeat'):
            (music/f'{scene}.mp3').write_bytes(scene.encode('ascii'))
        self.info.update(web_included=True, web_sha256={
            name:hashlib.sha256(name.encode('ascii')).hexdigest() for name in pkg.REQUIRED_WEB_FILES},
            source='fixture', source_tree_sha256='test', built_at='today', save_version=47,
            game_version='Fixture Preview', map_size=[36,36], container_slots=12, sprite_capacity=64)
        (self.pack/'build-info.json').write_text(json.dumps(self.info), encoding='utf-8')
        with patch.object(pkg, 'ROOT', self.root):
            pkg.main()
        with ZipFile(next(self.root.glob('native_*.zip'))) as archive:
            files={Path(name).name: name for name in archive.namelist()}
            self.assertTrue(set(pkg.REQUIRED_WEB_FILES).issubset(files))
            self.assertNotIn('build-info.json', files)
            self.assertNotIn('标准化创作工作流.md', files)
        receipt=next(self.root.glob('native_*_QA/build-info.json'))
        self.assertFalse(json.loads(receipt.read_text(encoding='utf-8'))['acceptance_tests_run'])
