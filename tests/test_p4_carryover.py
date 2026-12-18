"""Offline validation and transactional replacement tests for the P4 release fetcher."""
from contextlib import ExitStack
import importlib.util
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

SPEC = importlib.util.spec_from_file_location('p4_carryover', Path(__file__).parents[1] / 'tools/fetch_p4_knob_carryover.py')
p4 = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(p4)


def fixture_files():
    files = {name: ('fixture ' + name).encode() for name in p4.FILE_SHA256}
    files['build-info.json'] = json.dumps(dict(board=p4.BOARD, version=p4.VERSION,
        release_tag=p4.TAG, source_commit=p4.SOURCE_COMMIT, source_dirty=False,
        flash_size=32 * p4.MIB)).encode()
    for name, layout in p4.LAYOUTS.items():
        files[name] = json.dumps(dict(version=p4.VERSION, release_channel='beta', beta_iteration=2,
            application_sha256=p4.sha256(files['firmware.bin']), builds=[dict(chipFamily='ESP32-P4',
                parts=[dict(path=path, offset=offset) for path, offset in layout])])).encode()
    files['SHA256SUMS.txt'] = ''.join(p4.sha256(data) + '  ' + name + '\n'
        for name, data in files.items() if name.endswith('.bin')).encode()
    return files


def archive(files):
    result = io.BytesIO()
    with zipfile.ZipFile(result, 'w', zipfile.ZIP_DEFLATED) as z:
        for name, data in files.items():
            z.writestr(name, data)
    return result.getvalue()


class CarryoverTests(unittest.TestCase):
    def setUp(self):
        self.files = fixture_files()
        self.blob = archive(self.files)
        self.stack = ExitStack()
        self.stack.enter_context(patch.object(p4, 'ARCHIVE_SHA256', p4.sha256(self.blob)))
        self.stack.enter_context(patch.object(p4, 'FILE_SHA256', {n:p4.sha256(d) for n,d in self.files.items()}))
        self.addCleanup(self.stack.close)
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.target = Path(temp.name) / 'waveshare_p4_knob'
        self.target.mkdir()
        (self.target / 'old.bin').write_bytes(b'previous package')

    def assert_previous(self):
        self.assertEqual({p.name:p.read_bytes() for p in self.target.iterdir()}, {'old.bin': b'previous package'})

    def test_complete_replacement_removes_stale_files_and_is_idempotent(self):
        self.assertEqual(p4.stage_archive(self.blob, self.target), 16)
        expected = dict(self.files, **{p4.ARCHIVE_NAME: self.blob})
        self.assertEqual({p.name:p.read_bytes() for p in self.target.iterdir()}, expected)
        with patch.object(p4, '_write', side_effect=AssertionError('no rewrite expected')):
            self.assertEqual(p4.stage_archive(self.blob, self.target), 16)

    def test_bad_archive_checksum_leaves_previous_package(self):
        with self.assertRaisesRegex(ValueError, 'official Beta 2 checksum'):
            p4.stage_archive(self.blob + b'corruption', self.target)
        self.assert_previous()

    def test_member_checksum_checked_independently(self):
        altered = archive(dict(self.files, **{'firmware.bin': b'changed'}))
        with patch.object(p4, 'ARCHIVE_SHA256', p4.sha256(altered)):
            with self.assertRaisesRegex(ValueError, 'member checksum'):
                p4.stage_archive(altered, self.target)
        self.assert_previous()

    def test_traversal_rejected_even_with_matching_outer_hash(self):
        files = dict(self.files)
        files['../outside.bin'] = files.pop('firmware.bin')
        altered = archive(files)
        with patch.object(p4, 'ARCHIVE_SHA256', p4.sha256(altered)):
            with self.assertRaisesRegex(ValueError, 'unsafe path'):
                p4.stage_archive(altered, self.target)
        self.assertFalse((self.target.parent / 'outside.bin').exists())
        self.assert_previous()

    def test_incorrect_slot_rejected_with_valid_hashes(self):
        files = dict(self.files)
        manifest = json.loads(files['update-app1.json'])
        manifest['builds'][0]['parts'][0]['offset'] = 0x10000
        files['update-app1.json'] = json.dumps(manifest).encode()
        altered = archive(files)
        with patch.object(p4, 'ARCHIVE_SHA256', p4.sha256(altered)), patch.object(p4, 'FILE_SHA256', {n:p4.sha256(d) for n,d in files.items()}):
            with self.assertRaisesRegex(ValueError, 'flash layout'):
                p4.stage_archive(altered, self.target)
        self.assert_previous()

    def test_partial_write_failure_keeps_previous_package(self):
        original_write = p4._write
        calls = 0
        def fail_after_two(path, data):
            nonlocal calls
            calls += 1
            if calls == 3:
                raise OSError('simulated disk full')
            original_write(path, data)
        with patch.object(p4, '_write', side_effect=fail_after_two):
            with self.assertRaisesRegex(OSError, 'disk full'):
                p4.stage_archive(self.blob, self.target)
        self.assert_previous()
        self.assertEqual(list(self.target.parent.glob('.p4-carryover-*')), [])

    def test_install_rename_failure_rolls_back_previous_package(self):
        original_replace = p4._replace
        def fail_install(source, target):
            if source.name == 'package':
                raise OSError('simulated rename failure')
            original_replace(source, target)
        with patch.object(p4, '_replace', side_effect=fail_install):
            with self.assertRaisesRegex(OSError, 'rename failure'):
                p4.stage_archive(self.blob, self.target)
        self.assert_previous()

    def test_failed_rollback_preserves_backup_for_recovery(self):
        original_replace = p4._replace
        def fail_install_and_restore(source, target):
            if source.name in ('package', 'previous'):
                raise OSError('simulated destination unavailable')
            original_replace(source, target)
        with patch.object(p4, '_replace', side_effect=fail_install_and_restore):
            with self.assertRaisesRegex(RuntimeError, 'previous package preserved'):
                p4.stage_archive(self.blob, self.target)
        backups = list(self.target.parent.glob('.p4-carryover-*/previous/old.bin'))
        self.assertEqual(len(backups), 1)
        self.assertEqual(backups[0].read_bytes(), b'previous package')


if __name__ == '__main__':
    unittest.main()
