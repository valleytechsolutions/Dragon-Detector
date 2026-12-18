import sys
from pathlib import Path
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from release_links import resolve_document_link


class ReleaseLinksTest(unittest.TestCase):
    def test_download_uses_supplied_staging_directory_not_stale_source(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory) / "source"
            stage = Path(directory) / "release/firmware"
            document = root / "docs/board.md"
            for filename in ("firmware.zip", "factory-0x0.bin", "SHA256SUMS.txt", "factory.json"):
                actual = resolve_document_link(root, document, "../firmware/board/" + filename, stage)
                self.assertEqual(actual, stage / "board" / filename)
                self.assertFalse(actual.exists())

    def test_code_links_stay_in_source(self):
        root = Path.cwd()
        for filename in ("include/board_pins.h", "src/radio.cpp", "include/generated.json"):
            self.assertEqual(resolve_document_link(root, root / "docs/board.md", "../firmware/" + filename, root / "stage"),
                             root / "firmware" / filename)

    def test_encoded_download_and_fragment(self):
        root = Path.cwd()
        self.assertEqual(resolve_document_link(root, root / "docs/board.md", "../firmware/board/firmware%20package.zip#download", root / "stage"),
                         root / "stage/board/firmware package.zip")

    def test_non_download_and_parent_escape_remain_normal_links(self):
        root = Path.cwd()
        for target in ("../README.md", "../firmware/board/../../README.md", "../firmware/board/nested/image.bin"):
            self.assertEqual(resolve_document_link(root, root / "docs/board.md", target, root / "stage"),
                             (root / "docs" / target).resolve())


if __name__ == "__main__":
    unittest.main()
