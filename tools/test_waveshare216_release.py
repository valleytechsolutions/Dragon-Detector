"""Check production manifests against the 2.16 flash layout and browser fixture."""
import csv
import json
import unittest
from unittest.mock import patch
import build_release


class Waveshare216ReleaseTests(unittest.TestCase):
    def test_exact_board_and_partition_layout(self):
        name, hardware = build_release.BOARDS['waveshare_216']
        self.assertEqual(name, 'Waveshare ESP32-S3-Touch-AMOLED-2.16')
        table = build_release.ROOT / 'hardware' / hardware / 'partitions.csv'
        rows = {row[0].strip(): row for row in csv.reader(table.read_text().splitlines())
                if row and not row[0].startswith('#')}
        self.assertEqual(int(rows['app0'][3], 0), 0x10000)
        self.assertEqual(int(rows['app0'][4], 0), 0x400000)
        self.assertEqual(int(rows['spiffs'][3], 0), 0x810000)
        self.assertEqual(int(rows['spiffs'][4], 0), 0x7f0000)

    def test_production_manifests_match_browser_fixture(self):
        fixture = json.loads((build_release.ROOT / 'tests/fixtures/waveshare-216-0.14.16-manifests.json').read_text(encoding='utf-8'))
        segments = [('bootloader.bin', 0), ('partitions.bin', 0x8000),
                    ('boot_app0.bin', 0xe000), ('firmware.bin', 0x10000)]
        with patch.object(build_release, 'VERSION', '0.14.16'):
            for mode in ('factory', 'update'):
                manifest = build_release.release_manifest('waveshare_216', mode, segments, [('littlefs.bin', 0x810000)])
                self.assertEqual(manifest, fixture[mode])
                self.assertEqual(manifest['release_channel'], 'experimental')
                self.assertEqual(manifest['hardware_validation'], 'release-hardware-unverified')
                self.assertFalse(manifest['sdResources']['required'])
                files = [part['path'] for part in manifest['builds'][0]['parts']]
                self.assertEqual('littlefs.bin' in files, mode == 'factory')

    def test_existing_profiles_keep_their_channels(self):
        for board in ('waveshare_175', 'waveshare_175_gps', 'elecrow_21'):
            manifest = build_release.release_manifest(board, 'update', [('firmware.bin', 0x10000)], [])
            self.assertNotIn('release_channel', manifest)
        beta = build_release.release_manifest('guition_185_beta', 'update', [('firmware.bin', 0x10000)], [])
        self.assertEqual(beta['release_channel'], 'beta')
        self.assertEqual(beta['beta_iteration'], 1)


if __name__ == '__main__':
    unittest.main()
