"""Validate the real Mosaico packager without a device or build toolchain."""
import hashlib
import importlib.util
import io
import json
from pathlib import Path
import re
import struct
import tempfile
import unittest
import zipfile

SPEC = importlib.util.spec_from_file_location("mosaico_package", Path(__file__).resolve().parents[1] / "tools/package_mosaico_release.py")
package = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(package)
# The release under test is the one this tree builds (DRAGON_VERSION), so the
# browser gate in tests/test_mosaico_web_package.py checks the package it ships.
VERSION = re.search(r'^#define DRAGON_VERSION "([0-9.]+)"$', (Path(__file__).resolve().parents[1] /
                    "firmware/include/dragon_version.h").read_text(encoding="utf-8"), re.M).group(1)


def image(project=None, version=VERSION, extra=b"", chip=32):
    header = bytearray(24)
    header[0:4] = bytes([0xE9, 1, 2, 0x4F])
    struct.pack_into("<H", header, 12, chip)
    struct.pack_into("<H", header, 17, 99)
    header[23] = 1
    segment = bytearray(256)
    if project:
        struct.pack_into("<I", segment, 0, 0xABCD5432)
        segment[16:16 + len(version)] = version.encode()
        segment[48:48 + len(project)] = project.encode()
    segment.extend(extra)
    result = header + struct.pack("<II", 0x3F000000, len(segment)) + segment
    checksum = 0xEF
    for byte in segment:
        checksum ^= byte
    result.extend(bytes(((len(result) // 16) * 16 + 15) - len(result)))
    result.append(checksum)
    return bytes(result) + hashlib.sha256(result).digest()


def table(entries=None):
    result = bytearray()
    for kind, subtype, offset, size, label, flags in entries or package.PARTITIONS:
        result.extend(struct.pack("<HBBII16sI", 0x50AA, kind, subtype, offset, size, label.encode(), flags))
    result.extend(b"\xEB\xEB" + b"\xFF" * 14 + hashlib.md5(result).digest())
    result.extend(b"\xFF" * (0xC00 - len(result)))
    return bytes(result)


class MosaicoPackageTest(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.build = self.root / "build"
        self.build.mkdir()
        (self.build / "bootloader").mkdir()
        (self.build / "partition_table").mkdir()
        self.output = self.root / "release"
        self.args = {
            "flash_settings": {"flash_mode": "dio", "flash_size": "16MB", "flash_freq": "80m"},
            "extra_esptool_args": {"chip": "esp32s31", "stub": False},
            "flash_files": {"0x2000": "bootloader/bootloader.bin", "0x8000": "partition_table/partition-table.bin",
                            "0xe000": "ota_data_initial.bin", "0x10000": "DragonDetectorMosaico.bin", "0xd10000": "spiffs.bin"}}
        for role, offset in (("bootloader", "0x2000"), ("partition-table", "0x8000"), ("otadata", "0xe000"), ("app", "0x10000"), ("spiffs", "0xd10000")):
            self.args[role] = {"offset": offset, "file": self.args["flash_files"][offset], "encrypted": "false"}
        self.write_args()
        self.description = {"project_name": "DragonDetectorMosaico", "target": "esp32s31", "project_version": VERSION}
        self.write_description()
        (self.build / "bootloader/bootloader.bin").write_bytes(image())
        (self.build / "partition_table/partition-table.bin").write_bytes(table())
        (self.build / "ota_data_initial.bin").write_bytes(b"\xFF" * 0x2000)
        (self.build / "spiffs.bin").write_bytes(b"\0" * 16 + b"littlefs" + b"\xFF" * (0x2F0000 - 24))
        self.app = self.build / "DragonDetectorMosaico.bin"
        self.app.write_bytes(image(package.PROJECT))

    def write_args(self):
        (self.build / "flasher_args.json").write_text(json.dumps(self.args))

    def write_description(self):
        (self.build / "project_description.json").write_text(json.dumps(self.description))

    def run_package(self):
        notices = {name: b"Synthetic package test fixture only.\n" for name in package.NOTICE_NAMES}
        source = io.BytesIO()
        with zipfile.ZipFile(source, "w") as archive:
            archive.writestr("esp-libhelix-mp3/README.txt", b"Synthetic decoder source fixture.")
        notices["helix-mp3-source.zip"] = source.getvalue()
        reference = io.BytesIO()
        with zipfile.ZipFile(reference, "w") as archive:
            archive.writestr("README.txt", b"Synthetic notice fixture.")
        notices["third-party-notices.zip"] = reference.getvalue()
        return package.package(self.build, self.output, VERSION,
                               provenance={"source_commit": "a" * 40, "source_dirty": True, "source_snapshot_sha256": "b" * 64},
                               notices=notices)

    def rejects(self, message):
        with self.assertRaisesRegex(package.PackageError, message):
            self.run_package()
        self.assertFalse(self.output.exists(), "Rejected inputs must not produce a partial release")

    def test_roundtrip_checksums_offsets_fresh_only_and_nand_preservation(self):
        release = self.run_package()
        self.assertEqual(package.validate_release(self.output), release)
        self.assertFalse(release["physical_validation"])
        self.assertEqual(release["installation_modes"], ["fresh"])
        self.assertEqual(release["hardware_revision"], "1.2")
        self.assertEqual(release["flash_size"], 0x1000000)
        self.assertEqual([p["offset"] for p in release["parts"]], [0x2000, 0x8000, 0xE000, 0x10000, 0xD10000])
        for part in release["parts"]:
            data = (self.output / part["path"]).read_bytes()
            self.assertEqual((len(data), hashlib.sha256(data).hexdigest()), (part["size"], part["sha256"]))
        archive_path = self.output / release["archive"]["path"]
        self.assertEqual(hashlib.sha256(archive_path.read_bytes()).hexdigest(), release["archive"]["sha256"])
        with zipfile.ZipFile(archive_path) as archive:
            self.assertIsNone(archive.testzip())
            self.assertNotIn("release.json", archive.namelist())
            self.assertNotIn("update.json", archive.namelist())
            for line in archive.read("SHA256SUMS.txt").decode().splitlines():
                expected, name = line.split("  ", 1)
                self.assertEqual(hashlib.sha256(archive.read(name)).hexdigest(), expected)
            info = json.loads(archive.read("build-info.json"))
            self.assertFalse(info["nand_erased"])
            self.assertFalse(info["update_available"])
            self.assertEqual(info["hardware_validation"], "physically-unverified")
            manifest = json.loads(archive.read("factory.json"))
            self.assertEqual(manifest["builds"][0]["chipFamily"], "ESP32-S31")
        with self.assertRaisesRegex(package.PackageError, "already exists"):
            self.run_package()

    def test_diagnostic_build_rejected(self):
        self.description["project_name"] = "MosaicoBringup"
        self.write_description()
        self.rejects("main Mosaico")

    def test_disguised_diagnostic_binary_rejected(self):
        self.app.write_bytes(image("MosaicoBringup"))
        self.rejects("diagnostic")

    def test_binary_version_and_chip_are_verified(self):
        self.app.write_bytes(image(package.PROJECT, version="0.14.12"))
        self.rejects("version")
        self.app.write_bytes(image(package.PROJECT, chip=9))
        self.rejects("ESP32-S31")

    def test_private_paths_and_fixture_payload_rejected(self):
        self.app.write_bytes(image(package.PROJECT, extra=b"C:/Users/private/work/main.cpp"))
        self.rejects("Private path")
        self.app.write_bytes(image(package.PROJECT, extra=b"FIXTURE_VIEW"))
        self.rejects("fixture")

    def test_image_corruption_rejected(self):
        data = bytearray(self.app.read_bytes())
        data[128] ^= 1
        self.app.write_bytes(data)
        self.rejects("checksum")
        self.app.write_bytes(image(package.PROJECT)[:-1])
        self.rejects("tail")

    def test_flash_offsets_cannot_reuse_s3_layout(self):
        self.args["flash_files"]["0x0"] = self.args["flash_files"].pop("0x2000")
        self.write_args()
        self.rejects("offsets")

    def test_partition_table_and_initial_ota_verified(self):
        entries = list(package.PARTITIONS)
        entries[3] = (0, 17, 0x610000, package.APP_SLOT_SIZE, "app1", 0)
        (self.build / "partition_table/partition-table.bin").write_bytes(table(entries))
        self.rejects("layout")
        (self.build / "partition_table/partition-table.bin").write_bytes(table())
        (self.build / "ota_data_initial.bin").write_bytes(b"\0" * 0x2000)
        self.rejects("OTA data")

    def test_build_relative_paths_cannot_escape(self):
        (self.root / "outside.bin").write_bytes(self.app.read_bytes())
        self.args["flash_files"]["0x10000"] = "../outside.bin"
        self.args["app"]["file"] = "../outside.bin"
        self.write_args()
        self.rejects("outside")

    def test_fresh_install_requires_a_full_littlefs_image(self):
        (self.build / "spiffs.bin").write_bytes(b"\xFF" * 0x2F0000)
        self.rejects("LittleFS superblock")
        (self.build / "spiffs.bin").write_bytes(b"littlefs")
        self.rejects("LittleFS image")

    def test_overlapping_bootloader_cannot_be_packaged(self):
        (self.build / "bootloader/bootloader.bin").write_bytes(image(extra=bytes(0x6000)))
        self.rejects("size")

    def test_final_package_rejects_changes_and_unexpected_files(self):
        self.run_package()
        firmware = self.output / "firmware.bin"
        original = firmware.read_bytes()
        firmware.write_bytes(original + b"x")
        with self.assertRaisesRegex(package.PackageError, "binary metadata mismatch"):
            package.validate_release(self.output)
        firmware.write_bytes(original)
        (self.output / "private-handoff.txt").write_bytes(b"private")
        with self.assertRaisesRegex(package.PackageError, "release files"):
            package.validate_release(self.output)


if __name__ == "__main__":
    unittest.main()
