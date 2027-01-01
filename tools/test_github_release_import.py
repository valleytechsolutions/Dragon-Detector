"""Check official and local release imports and opaque board-specific license sources."""
from io import BytesIO
from pathlib import Path
import hashlib
import importlib.util
import json
import sys
import tempfile
import types
import unittest
from unittest.mock import patch
import zipfile

import fetch_github_release as importer


def package(board='waveshare_206', extra=(), version='0.14.16'):
    firmware = b'Harmless release-import test fixture'
    files = {
        'firmware.bin': firmware,
        'SHA256SUMS.txt': (hashlib.sha256(firmware).hexdigest()+'  firmware.bin\n').encode(),
        'build-info.json': json.dumps({'board':board,'version':version}).encode(),
        'memory-budget.json': b'{}',
    }
    for mode in ('factory','update'):
        files[mode+'.json'] = json.dumps({'name':f'Dragon Detector — {importer.BOARDS[board][0]} ({mode})',
            'version':version,'builds':[{'chipFamily':'ESP32-S3','parts':[{'path':'firmware.bin','offset':0x10000}]}]}).encode()
    output = BytesIO()
    with zipfile.ZipFile(output,'w',zipfile.ZIP_DEFLATED) as archive:
        for name,data in list(files.items())+list(extra): archive.writestr(name,data)
    data = output.getvalue()
    return data,hashlib.sha256(data).hexdigest()


class ReleaseImportTests(unittest.TestCase):
    def stage(self, folder, board='waveshare_206', extra=()):
        data,digest = package(board,extra)
        importer.stage_board(data,digest,f'dragon-detector-{board}-0.14.16.zip',board,'0.14.16',folder)
        return folder/board,data

    def test_required_206_source_archive_remains_opaque(self):
        source = BytesIO()
        with zipfile.ZipFile(source,'w') as archive:
            archive.writestr('../never-expanded.txt',b'Fixture source content')
        payload = source.getvalue()
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            folder,data = self.stage(root,extra=[('helix-mp3-source.zip',payload)])
            self.assertEqual((folder/'helix-mp3-source.zip').read_bytes(),payload)
            self.assertEqual((folder/'dragon-detector-waveshare_206.zip').read_bytes(),data)
            self.assertEqual(list(root.rglob('never-expanded.txt')),[])

    def test_other_nested_archives_and_paths_still_fail_before_staging(self):
        for name in ('other-source.zip','HELIX-MP3-SOURCE.ZIP','../helix-mp3-source.zip',
                     'sources/helix-mp3-source.zip','CON.txt'):
            with self.subTest(name=name),tempfile.TemporaryDirectory() as temporary:
                root = Path(temporary)
                with self.assertRaisesRegex(ValueError,'flat board files'):
                    self.stage(root,extra=[(name,b'fixture')])
                self.assertEqual(list(root.iterdir()),[])

    def test_source_exception_is_limited_to_206(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            with self.assertRaisesRegex(ValueError,'flat board files'):
                self.stage(root,board='spotpear',extra=[('helix-mp3-source.zip',b'fixture')])
            self.assertEqual(list(root.iterdir()),[])

    def test_source_size_bound_and_duplicate_guard(self):
        for payload in (b'',b'x'*(importer.MAX_SOURCE_ARCHIVE_BYTES+1)):
            with self.subTest(size=len(payload)),tempfile.TemporaryDirectory() as temporary:
                with self.assertRaisesRegex(ValueError,'source archive size'):
                    self.stage(Path(temporary),extra=[('helix-mp3-source.zip',payload)])
                self.assertEqual(list(Path(temporary).iterdir()),[])
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaisesRegex(ValueError,'Duplicate ZIP entry'):
                self.stage(Path(temporary),extra=[('helix-mp3-source.zip',b'a'),('HELIX-MP3-SOURCE.ZIP',b'b')])

    def test_standard_package_still_imports(self):
        with tempfile.TemporaryDirectory() as temporary:
            folder,_ = self.stage(Path(temporary),board='m5dial')
            self.assertEqual((folder/'firmware.bin').read_bytes(),b'Harmless release-import test fixture')

    def release(self, version, extras=(), missing=None):
        assets = {f'dragon-detector-{board}-{version}.zip':package(board,version=version)
                  for board in importer.STABLE_BOARDS}
        checksums = {name:digest for name,(_,digest) in assets.items()}
        checksums.update({name:'0'*64 for name in extras})
        if missing: del checksums[f'dragon-detector-{missing}-{version}.zip']
        sums = ''.join(f'{digest}  {name}\n' for name,digest in checksums.items()).encode()
        fetched = []
        def fetch(url, limit, contexts):
            name = url.rsplit('/',1)[1]
            fetched.append(name)
            return sums if name == 'SHA256SUMS.txt' else assets[name][0]
        return assets,fetch,fetched

    def test_complete_release_stages_only_standard_boards(self):
        for version in ('0.14.16','0.14.17'):
            extras = [f'dragon-detector-{board}-{version}-beta.1.zip' for board in
                      ('guition_185_beta','waveshare_c5_169','esp_mosaico')]
            extras += [f'dragon-detector-chain_captain-{version}-development.zip',
                       f'dragon-detector-waveshare_p4_knob-{version}.zip','BUILD-SOURCES.json']
            with self.subTest(version=version),tempfile.TemporaryDirectory() as temporary:
                assets,fetch,fetched = self.release(version,extras)
                with patch.object(importer,'fetch',side_effect=fetch),patch.object(importer,'contexts',return_value=[]):
                    importer.stage_release(version,Path(temporary))
                self.assertEqual({p.name for p in Path(temporary).iterdir()},set(importer.STABLE_BOARDS))
                self.assertEqual(set(fetched),set(assets)|{'SHA256SUMS.txt'})

    def test_unknown_or_missing_release_assets_fail_before_download(self):
        for extras,missing in [(['unexpected.zip'],None),
            (['dragon-detector-esp_mosaico-0.14.15-beta.1.zip'],None),
            (['dragon-detector-esp_mosaico-0.14.16.zip'],None),([], 'waveshare_216')]:
            with self.subTest(extras=extras,missing=missing),tempfile.TemporaryDirectory() as temporary:
                _,fetch,fetched = self.release('0.14.16',extras,missing)
                with patch.object(importer,'fetch',side_effect=fetch),patch.object(importer,'contexts',return_value=[]):
                    with self.assertRaisesRegex(ValueError,'Wrong asset list'):
                        importer.stage_release('0.14.16',Path(temporary))
                self.assertEqual(fetched,['SHA256SUMS.txt'])
                self.assertEqual(list(Path(temporary).iterdir()),[])

    def local_release(self, folder, version='0.14.17', extras=(), unlisted=()):
        """A folder like the CI release job's release/: every stable ZIP and SHA256SUMS.txt."""
        assets,_,_ = self.release(version)
        sums = {name:digest for name,(_,digest) in assets.items()}
        for name,data in assets.items(): (folder/name).write_bytes(data[0])
        for name,data in extras:
            (folder/name).write_bytes(data); sums[name] = hashlib.sha256(data).hexdigest()
        for name in unlisted: (folder/name).write_bytes(b'not listed')
        (folder/'SHA256SUMS.txt').write_text(''.join(f'{digest}  {name}\n' for name,digest in sums.items()))
        return assets

    def stage_local(self, release, version='0.14.17', published=None):
        """Stage a local copy; only the published SHA256SUMS.txt (by default the copy's own) may be downloaded."""
        staged = release.parent/'staged'
        sums = release/'SHA256SUMS.txt'
        if published is None: published = sums.read_bytes() if sums.is_file() else b''
        def download(url,limit,contexts):
            self.assertEqual(url,f'{importer.RELEASES}/v{version}/SHA256SUMS.txt','a local copy downloads only the published list')
            if isinstance(published,Exception): raise published
            return published
        with patch.object(importer,'fetch',side_effect=download),patch.object(importer,'contexts',return_value=[]):
            importer.stage_release(version,staged,release)
        return staged

    def test_local_copy_stages_the_same_verified_boards_without_downloading_them(self):
        with tempfile.TemporaryDirectory() as temporary:
            release = Path(temporary)/'release'; release.mkdir()
            build_sources = b'{"fixture": true}'
            assets = self.local_release(release,extras=[('BUILD-SOURCES.json',build_sources)])
            staged = self.stage_local(release)
            self.assertEqual({p.name for p in staged.iterdir()},set(importer.STABLE_BOARDS))
            for name,(data,digest) in assets.items():
                board = name.removeprefix('dragon-detector-').removesuffix('-0.14.17.zip')
                self.assertEqual((staged/board/f'dragon-detector-{board}.zip').read_bytes(),data)
                self.assertIn(f'{digest}  dragon-detector-{board}.zip',(staged/board/'SHA256SUMS.txt').read_text())

    def test_local_release_refuses_tampered_missing_unlisted_or_wrong_files(self):
        cases = [
            ('tampered ZIP', lambda r: (r/'dragon-detector-m5dial-0.14.17.zip').write_bytes(b'changed'), 'SHA-256 mismatch'),
            ('missing ZIP', lambda r: (r/'dragon-detector-watcher-0.14.17.zip').unlink(), 'Missing release file'),
            ('unlisted file', lambda r: (r/'notes.txt').write_bytes(b'x'), 'not listed'),
            ('changed separate package', lambda r: (r/'BUILD-SOURCES.json').write_bytes(b'{}'), 'SHA-256 mismatch for BUILD-SOURCES.json'),
            ('folder in place of a package', lambda r: ((r/'BUILD-SOURCES.json').unlink(),(r/'BUILD-SOURCES.json').mkdir()), 'Not a release file'),
            ('board missing from the list', lambda r: (r/'SHA256SUMS.txt').write_text(''.join(
                line+'\n' for line in (r/'SHA256SUMS.txt').read_text().splitlines() if 'waveshare_216' not in line)), 'Wrong asset list'),
        ]
        for label,damage,message in cases:
            with self.subTest(label),tempfile.TemporaryDirectory() as temporary:
                release = Path(temporary)/'release'; release.mkdir()
                self.local_release(release,extras=[('BUILD-SOURCES.json',b'{"fixture": true}')])
                damage(release)
                with self.assertRaisesRegex(ValueError,message):
                    self.stage_local(release)
        with tempfile.TemporaryDirectory() as temporary:
            with self.assertRaisesRegex(ValueError,'Missing release file'):
                self.stage_local(Path(temporary)/'absent')

    def test_local_copy_must_have_the_published_release_list(self):
        # A draft (404) or a copy whose list was edited would serve ZIPs that differ from the published release.
        for label,published,message in (('draft or missing release',ValueError('Could not download SHA256SUMS.txt: HTTP Error 404'),'Could not download'),
                                        ('edited list',b'other list\n','differs from the SHA256SUMS.txt of the published GitHub release v0.14.17')):
            with self.subTest(label),tempfile.TemporaryDirectory() as temporary:
                release = Path(temporary)/'release'; release.mkdir()
                self.local_release(release)
                with self.assertRaisesRegex(ValueError,message):
                    self.stage_local(release,published=published)
                self.assertFalse((release.parent/'staged').exists() and any((release.parent/'staged').iterdir()))

    def test_unpublished_local_release_is_verified_without_any_download(self):
        # A web-flasher-only release has no GitHub release: nothing may be downloaded, every ZIP is still checked.
        with tempfile.TemporaryDirectory() as temporary:
            release = Path(temporary)/'release'; release.mkdir()
            self.local_release(release)
            staged = release.parent/'staged'
            with patch.object(importer,'fetch',side_effect=AssertionError('no download')),patch.object(importer,'contexts',return_value=[]):
                importer.stage_release('0.14.17',staged,release,unpublished=True)
            self.assertEqual({p.name for p in staged.iterdir()},set(importer.STABLE_BOARDS))
            (release/'dragon-detector-m5dial-0.14.17.zip').write_bytes(b'changed')
            with patch.object(importer,'fetch',side_effect=AssertionError('no download')),patch.object(importer,'contexts',return_value=[]):
                with self.assertRaisesRegex(ValueError,'SHA-256 mismatch'):
                    importer.stage_release('0.14.17',release.parent/'staged-2',release,unpublished=True)
                with self.assertRaisesRegex(ValueError,'needs a local release folder'):
                    importer.stage_release('0.14.17',release.parent/'staged-3',None,unpublished=True)

    def test_site_builder_passes_the_local_release_folder_on(self):
        # The site builder renders guides with Markdown; this check never reaches that step.
        stub = {} if importlib.util.find_spec('markdown') else {'markdown': types.ModuleType('markdown')}
        with patch.dict(sys.modules,stub):
            import build_static_site as site
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            for board in site.BETA_BOARDS:
                (root/'beta'/board).mkdir(parents=True); (root/'beta'/board/'SHA256SUMS.txt').write_text('')
            calls = []
            def assemble(output,*_): output.mkdir(); (output/'index.html').write_text('fixture')
            with patch.object(site,'stage_release',side_effect=lambda *args: calls.append(args)),patch.object(site,'assemble',side_effect=assemble):
                site.build(root/'site',root/'beta',root/'release')
                site.build(root/'site-github',root/'beta')
                site.build(root/'site-unpublished',root/'beta',root/'release',True)
            self.assertEqual([call[2] for call in calls],[root/'release',None,root/'release'])
            self.assertEqual([call[3:] for call in calls],[(),(),(True,)])
            self.assertTrue((root/'site'/'index.html').is_file())


if __name__ == '__main__':
    unittest.main(verbosity=2)
