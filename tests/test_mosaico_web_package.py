"""Cross-check the native package format against the production browser gates."""
import importlib.util
import json
from pathlib import Path
import subprocess
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("package_fixture", ROOT / "tests/test_mosaico_package.py")
fixture_module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(fixture_module)


class MosaicoWebPackageTest(unittest.TestCase):
    def setUp(self):
        self.fixture = fixture_module.MosaicoPackageTest()
        self.fixture.setUp()
        self.addCleanup(self.fixture.doCleanups)
        self.fixture.output = self.fixture.root / "betas/esp-mosaico-v1.2"
        self.fixture.run_package()

    def check(self, *boards):
        return subprocess.run(["node", str(ROOT / "tools/check_web_manifests.mjs"),
                               "--firmware-dir", str(self.fixture.root / "firmware"), *boards],
                              cwd=ROOT, capture_output=True, text=True)

    def test_native_package_accepted_without_legacy_manifest_directory(self):
        result = self.check("esp_mosaico")
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("PASS dedicated browser package validation: esp_mosaico", result.stdout)
        self.assertFalse((self.fixture.root / "firmware/esp_mosaico").exists())
        result = self.check("esp_mosaico", "m5dial")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("m5dial", result.stderr)

    def test_corrupted_archive_and_unexpected_update_are_rejected(self):
        release = json.loads((self.fixture.output / "release.json").read_text())
        archive = self.fixture.output / release["archive"]["path"]
        original = archive.read_bytes()
        archive.write_bytes(original[:-1] + bytes([original[-1] ^ 1]))
        result = self.check("esp_mosaico")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("ZIP checksum mismatch", result.stderr)
        archive.write_bytes(original)
        (self.fixture.output / "update.json").write_text("{}")
        result = self.check("esp_mosaico")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("cannot expose a legacy Update", result.stderr)


if __name__ == "__main__":
    unittest.main()
