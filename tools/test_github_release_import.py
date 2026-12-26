"""Check official release imports and opaque board-specific license sources."""
from io import BytesIO
from pathlib import Path
import hashlib
import json
import tempfile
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


if __name__ == '__main__':
    unittest.main(verbosity=2)
