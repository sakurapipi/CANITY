"""Evidence and entry point contracts for the local native candidate package."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import package_playable as pkg


class Plan20Package(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix='canity pack test ')
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)


    def git_fixture(self):
        def run(*args):
            return subprocess.check_output(['git', *args], cwd=self.root, stderr=subprocess.PIPE).strip()
        if not shutil.which('git'):
            self.skipTest('Git executable unavailable')
        run('init', '-q')
        run('config', 'user.name', 'CANITY test')
        run('config', 'user.email', 'test@example.test')
        run('config', 'core.autocrlf', 'true')
        for name, data in {
            '.gitignore': b'/work/\n/dist/\n/tools/_*.py\n',
            'src/model.c': b'int is_ready(void) { return 1; }\n',
            'docs/readme.txt': b'notes\n',
            'tools/test_runner.py': b'# tested\n',
        }.items():
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
        run('add', '.')
        run('-c', 'commit.gpgsign=false', 'commit', '-qm', 'Isolated provenance fixture')
        return run('rev-parse', 'HEAD').decode('ascii')

    def test_commit_provenance_accepts_crlf_and_ignores_non_input_changes(self):
        head = self.git_fixture()
        src = self.root/'src/model.c'
        src.write_bytes(src.read_bytes().replace(b'\n', b'\r\n'))
        unrelated = self.root/'docs/readme.txt'
        unrelated.write_text('scratch draft', encoding='utf-8')
        build_output = self.root/'work/compiled.c'
        build_output.parent.mkdir()
        build_output.write_text('ignored build output', encoding='utf-8')
        self.assertTrue(pkg.verify_source_commit(self.root, head))
        with self.assertRaisesRegex(SystemExit, 'docs/readme.txt'):
            pkg.verify_source_commit(self.root, head, [unrelated])

    def test_commit_provenance_rejects_wrong_head_missing_and_ignored_inputs(self):
        head = self.git_fixture()
        with self.assertRaisesRegex(SystemExit, 'checkout HEAD'):
            pkg.verify_source_commit(self.root, '0'*40)
        extra = self.root/'tools/_additional_fixture.py'
        extra.write_text('# used by evidence', encoding='utf-8')
        with self.assertRaisesRegex(SystemExit, 'tools/_additional_fixture.py'):
            pkg.verify_source_commit(self.root, head)
        extra.unlink()
        (self.root/'tools/test_runner.py').unlink()
        with self.assertRaisesRegex(SystemExit, 'tools/test_runner.py'):
            pkg.verify_source_commit(self.root, head)

    def test_commitless_builds_do_not_require_git(self):
        self.assertFalse(pkg.verify_source_commit(self.root, None))
        with self.assertRaisesRegex(SystemExit, 'Cannot verify'):
            pkg.verify_source_commit(self.root, 'f'*40)

    def test_commit_provenance_rejects_external_packaged_notes(self):
        head = self.git_fixture()
        with tempfile.TemporaryDirectory() as outside:
            notes = Path(outside)/'notes.txt'
            notes.write_text('not in the source checkout', encoding='utf-8')
            with self.assertRaisesRegex(SystemExit, 'external or linked'):
                pkg.verify_source_commit(self.root, head, [notes])


    def test_source_lf_digest_matches_across_checkout_line_endings(self):
        roots = [self.root/'clean', self.root/'mixed']
        first = b"// one\n// two\nthree\n"
        second = b"// one\r\n// two\nthree\r\n"
        for root, version in zip(roots, (first, second)):
            (root/'src').mkdir(parents=True)
            (root/'src/sample.c').write_bytes(version)
            (root/'src/another.h').write_bytes(b"same bytes")
            (root/'src/non-source.o').write_bytes(version)
        (raw_clean, lf_clean), (raw_mixed, lf_mixed) = map(pkg.source_file_hashes, roots)
        self.assertEqual(set(raw_clean), {'src/sample.c', 'src/another.h'})
        self.assertNotEqual(pkg.source_tree_digest(raw_clean), pkg.source_tree_digest(raw_mixed))
        self.assertEqual(pkg.source_tree_digest(raw_clean), pkg.source_tree_digest(lf_clean))
        self.assertEqual(pkg.source_tree_digest(lf_clean), pkg.source_tree_digest(lf_mixed))
        (roots[1]/'src/sample.c').write_bytes(second.replace(b'two', b'new'))
        self.assertNotEqual(pkg.source_tree_digest(lf_clean),
                            pkg.source_tree_digest(pkg.source_file_hashes(roots[1])[1]))

    def test_native_windows_resource_edit_cannot_package_old_executable(self):
        res = self.root/'res/canity.rc'
        res.parent.mkdir()
        res.write_bytes(b'FileVersion 2.5.0.30')
        profile = {'resources': {'embed_music': False, 'inputs': pkg.native_resource_digest(self.root)}}
        pkg.require_current_native_resources(self.root, profile)
        res.write_bytes(b'FileVersion 2.5.0.31')
        with self.assertRaisesRegex(SystemExit, 'Native resources changed'):
            pkg.require_current_native_resources(self.root, profile)

    def test_full_music_cannot_be_asserted_from_lite_or_mismatched_binary(self):
        image = self.root/'candidate.exe'
        tracks = [self.root/'menu.mp3', self.root/'chase.mp3']
        for i, track in enumerate(tracks):
            track.write_bytes(b'MUSIC-FIXTURE-' + bytes([i]))
        image.write_bytes(b'MZ' + b''.join(p.read_bytes() for p in tracks))
        for profile in ({}, {'resources': {'embed_music': False}}):
            with self.assertRaisesRegex(SystemExit, 'embedded-music build'):
                pkg.require_embedded_music(profile, image, tracks)
        full = {'resources': {'embed_music': True}}
        pkg.require_embedded_music(full, image, tracks)
        tracks[1].write_bytes(b're-encoded track, not present in the binary')
        with self.assertRaisesRegex(SystemExit, 'chase.mp3'):
            pkg.require_embedded_music(full, image, tracks)

    def test_web_distribution_always_includes_external_music(self):
        track = self.root/'menu.mp3'
        track.write_bytes(b'fixture audio')
        for single in (False, True):
            for web in (False, True):
                with self.subTest(single=single, web=web):
                    dest = self.root/f'package-{single}-{web}'
                    dest.mkdir()
                    pkg.copy_external_music(dest, [track], single, web)
                    copied = dest/'music/menu.mp3'
                    if web or not single:
                        self.assertEqual(copied.read_bytes(), track.read_bytes())
                    else:
                        self.assertFalse(copied.exists())

    def test_windows_help_matches_contents(self):
        args = ('2.5.1', 47)
        text = pkg.windows_instructions(*args, False, False, True, 2)
        for word in ('index.html', '网页', '手机', 'APK'):
            self.assertNotIn(word, text)
        for stale in ('随包 DLL','v46','evidence/plan20.json','验收摘要.json','import_plan20_profile.py'):
            self.assertNotIn(stale,text)
        for word in ('CANITY v2.5.1','空槽','CANITY_DATA_DIR','--recover-253','纯CPU启动.cmd','GPU Combine 启动.cmd'):
            self.assertIn(word, text)
        self.assertIn('index.html', pkg.windows_instructions(*args, False, True, False, 0))
        self.assertNotIn('evidence/plan20.json', pkg.windows_instructions(*args, True, False, False, 0))

    def test_pack_only_asserts_matching_exe_window(self):
        exe, commit = '0'*64, '1'*40
        a = {'native_window_run':True, 'native_window_evidence':{
               'native_window_run':True, 'source_commit':commit, 'exe_sha256':exe}}
        self.assertTrue(pkg.verified_window(a, exe, commit))
        with self.assertRaises(SystemExit): pkg.verified_window(a, 'f'*64, commit)
        with self.assertRaises(SystemExit): pkg.verified_window(a, exe, 'f'*40)
        self.assertFalse(pkg.verified_window({}, exe, commit))


    def fresh_window_receipt(self, include_bat=True):
        exe, commit, bat = 'a'*64, 'b'*40, 'c'*64
        entries = [{'entry':'direct', 'pid':1024, 'window':'CANITY Preview',
                    'native_window_run':True}]
        if include_bat:
            entries.append(dict(entries[0], entry='launcher', pid=1025))
        proof = {'native_window_run':True, 'source_commit':commit, 'exe_sha256':exe,
                 'entry_schema':1, 'entries':entries}
        if include_bat:
            proof['launcher_sha256'] = bat
        return {'native_window_run':True, 'native_window_evidence':proof}, exe, commit, bat

    def test_window_receipt_distinguishes_legacy_direct_and_both(self):
        a, exe, commit, bat = self.fresh_window_receipt()
        self.assertEqual(pkg.verified_window_coverage(a, exe, commit, bat), 'direct_exe_and_bat')
        direct, *_ = self.fresh_window_receipt(False)
        self.assertEqual(pkg.verified_window_coverage(direct, exe, commit), 'direct_exe')
        del a['native_window_evidence']['entry_schema']  # P21/P22's unversioned entries
        self.assertTrue(pkg.verified_window(a, exe, commit))
        self.assertEqual(pkg.verified_window_coverage(a, exe, commit, bat), 'legacy_window_unscoped')
        self.assertEqual(pkg.verified_window_coverage({}, exe, commit, bat), 'not_run')

    def test_window_receipt_rejects_a_different_or_missing_launcher(self):
        a, exe, commit, bat = self.fresh_window_receipt()
        with self.assertRaisesRegex(SystemExit, 'packaged BAT'):
            pkg.verified_window_coverage(a, exe, commit, 'd'*len(bat))
        with self.assertRaisesRegex(SystemExit, 'packaged BAT'):
            pkg.verified_window_coverage(a, exe, commit)  # single-EXE package

    def test_window_receipt_needs_two_distinct_valid_observations_for_both(self):
        for patch in (
                {'entry':'direct'}, {'entry':'unknown'}, {'pid':1024}, {'pid':False}, {'pid':0},
                {'window':'   '}, {'native_window_run':False}):
            with self.subTest(patch=patch):
                a, exe, commit, bat = self.fresh_window_receipt()
                a['native_window_evidence']['entries'][1].update(patch)
                with self.assertRaisesRegex(SystemExit, 'invalid native entrypoint'):
                    pkg.verified_window_coverage(a, exe, commit, bat)

    def test_lone_bat_or_unversioned_success_claim_cannot_prove_freshness(self):
        a, exe, commit, bat = self.fresh_window_receipt()
        del a['native_window_evidence']['entries'][0]
        with self.assertRaisesRegex(SystemExit, 'include direct EXE'):
            pkg.verified_window_coverage(a, exe, commit, bat)
        a['native_window_run'] = False
        with self.assertRaisesRegex(SystemExit, 'without a successful'):
            pkg.verified_window_coverage(a, exe, commit, bat)
        a['native_window_run'] = True
        a['native_window_evidence']['entry_schema'] = True
        with self.assertRaisesRegex(SystemExit, 'Unsupported'):
            pkg.verified_window_coverage(a, exe, commit, bat)

    def test_package_only_embeds_bound_executed_focused_logs(self):
        log = self.root/'work/codex-build/validation-012.log'
        log.parent.mkdir(parents=True); log.write_bytes(b'12 passed\n')
        folder = self.root / 'package'; folder.mkdir()
        row = {'stage':'plan20 runtime pickup','evidence_type':'native-runtime', 'returncode':0,
               'seconds':0.61,'log':log.relative_to(self.root).as_posix(),
               'log_sha256':hashlib.sha256(log.read_bytes()).hexdigest()}
        count = pkg.copy_focused_evidence(self.root,folder,[{'stage':'compile plan20 fixture'},row])
        self.assertEqual(count,1)
        [copied] = json.loads((folder/'evidence/plan20.json').read_text('utf-8'))['runs']
        self.assertEqual(copied['stage'],row['stage'])
        self.assertEqual((folder/copied['log']).read_bytes(),log.read_bytes())
        log.write_bytes(b'different later run')
        with self.assertRaises(SystemExit): pkg.copy_focused_evidence(self.root,folder,[row])
        with self.assertRaises(SystemExit): pkg.copy_focused_evidence(self.root,folder,[dict(row,log='../private.log')])

    def test_acceptance_cannot_drop_or_repeat_a_focused_arm(self):
        rows = ([{'stage':'plan20 runtime '+arm} for arm in pkg.ARMS] +
                [{'stage':'plan20 fixture '+name} for name in ('economy', 'ghost')])
        pkg.require_focused_stages(rows)
        with self.assertRaises(SystemExit): pkg.require_focused_stages(rows + rows[:1])
        with self.assertRaises(SystemExit): pkg.require_focused_stages([r for r in rows if r['stage']!='plan20 runtime sealed'])

    @unittest.skipUnless(os.name == 'nt', 'Windows launcher contract')
    def test_bat_and_native_share_implicit_and_explicit_environment(self):
        gcc = os.environ.get('CANITY_GCC') or shutil.which('gcc')
        if not gcc: self.skipTest('No Windows C compiler')
        pack = self.root/'pack with spaces'; pack.mkdir()
        cwd = self.root/'other cwd'; cwd.mkdir()
        (pack/'probe.c').write_text('#include <stdio.h>\n#include <stdlib.h>\n'
            'int main(void){const char *p=getenv("CANITY_DATA_DIR");'
            'FILE *f=fopen(getenv("CANITY_PACK_PROBE"),"wb"); if(!f)return 1;'
            'fprintf(f,"%s",p?p:"(unset)"); fclose(f); return 23;}\n',encoding='ascii')
        exe = pack/'canity.exe'; launcher = pack/'start game.bat'
        subprocess.run([gcc, str(pack/'probe.c'),'-o',str(exe)],check=True,capture_output=True)
        pkg.write_windows_launcher(launcher)
        env = dict(os.environ,CANITY_PACK_PROBE=str(cwd/'observed.txt'))
        env.pop('CANITY_DATA_DIR',None)
        for case in (None,r'check & spaces\profile'):
            if case is not None: env['CANITY_DATA_DIR']=case
            for cmd in ([str(exe)], [os.environ['COMSPEC'], '/d', '/c', 'call', str(launcher)]):
                with self.subTest(case=case,cmd=cmd[0]):
                    observed = Path(env['CANITY_PACK_PROBE']); observed.unlink(missing_ok=True)
                    self.assertEqual(subprocess.run(cmd,env=env,cwd=cwd,timeout=15,
                                                    capture_output=True).returncode,23)
                    self.assertEqual(observed.read_text('ascii'),case or '(unset)')
        self.assertFalse((pack/'saves').exists())


if __name__ == '__main__': unittest.main()
