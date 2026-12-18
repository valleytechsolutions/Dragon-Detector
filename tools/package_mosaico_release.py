"""Package the native ESP-Mosaico v1.2 application as a fresh-install beta.

The build's flash arguments are the source of its offsets. This tool rejects
unexpected layouts, diagnostic images, corrupt images and private build paths.
It never talks to a board, formats storage or publishes files.
"""
from __future__ import annotations

import argparse
import hashlib
import io
import json
import os
import re
import stat
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FLASH_SIZE = 0x1000000
APP_SLOT_SIZE = 0x680000
BOARD = "esp_mosaico"
PROJECT = "DragonDetectorMosaico"
PARTS = ((0x2000, "bootloader.bin", 0x6000),
         (0x8000, "partitions.bin", 0x1000),
         (0xE000, "boot_app0.bin", 0x2000),
         (0x10000, "firmware.bin", APP_SLOT_SIZE),
         (0xD10000, "littlefs.bin", 0x2F0000))
PARTITIONS = [(1, 2, 0x9000, 0x5000, "nvs", 0),
              (1, 0, 0xE000, 0x2000, "otadata", 0),
              (0, 16, 0x10000, APP_SLOT_SIZE, "app0", 0),
              (0, 17, 0x690000, APP_SLOT_SIZE, "app1", 0),
              (1, 130, 0xD10000, 0x2F0000, "spiffs", 0)]
PRIVATE_PATH = re.compile(rb"(?:[A-Za-z]:[/\\]Users[/\\]|/Users/|/home/|\\\\[^\x00\r\n]{1,80}\\Users\\)", re.I)
NOTICE_NAMES = {"DRAGON-MIT-LICENSE.txt", "MOSAICO-BSP-LICENSE.txt", "MOSAICO-BSP-NOTICE.txt",
                "HELIX-RPSL.txt", "HELIX-WRAPPER-LICENSE.txt", "HELIX-NOTICE.txt", "helix-mp3-source.zip",
                "FONT-LICENSE.txt", "ASCII-FONT-NOTICE.txt", "ESP32DualBandWardriver-LICENSE.txt",
                "THIRD-PARTY-NOTICES.txt", "third-party-notices.zip"}


class PackageError(ValueError):
    pass


def require(condition, message):
    if not condition:
        raise PackageError(message)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encoded(value):
    return (json.dumps(value, indent=2, sort_keys=True) + "\n").encode("utf-8")


def image_info(data, application=False, version=None):
    require(len(data) >= 64 and data[0] == 0xE9, "Invalid ESP image header")
    require(1 <= data[1] <= 16, "Invalid ESP image segment count")
    require(struct.unpack_from("<H", data, 12)[0] == 32, "Image target is not ESP32-S31")
    require(data[2] == 2 and data[3] == 0x4F, "Image must use DIO, 80 MHz and 16 MB flash")
    require(data[23] == 1, "Image must include a SHA-256 digest")
    position, checksum = 24, 0xEF
    for _ in range(data[1]):
        require(position + 8 <= len(data), "Truncated image segment header")
        _, length = struct.unpack_from("<II", data, position)
        position += 8
        require(length <= len(data) - position, "Truncated image segment")
        for byte in data[position:position + length]:
            checksum ^= byte
        position += length
    checksum_at = (position // 16) * 16 + 15
    require(checksum_at + 33 == len(data), "Unexpected image tail or missing digest")
    require(data[checksum_at] == checksum, "Image checksum mismatch")
    require(hashlib.sha256(data[:checksum_at + 1]).digest() == data[checksum_at + 1:],
            "Image SHA-256 mismatch")
    require(not PRIVATE_PATH.search(data), "Image contains a private workstation path; rebuild with source-prefix mapping")
    if application:
        require(len(data) >= 288 and data[32:36] == b"\x32\x54\xcd\xab", "Missing application descriptor")
        name = data[80:112].split(b"\0", 1)[0].decode("ascii", "strict")
        compiled_version = data[48:80].split(b"\0", 1)[0].decode("ascii", "strict")
        require(name == PROJECT, "Refusing a probe, diagnostic or other application")
        require(compiled_version == version, "Compiled application version does not match the release")
        for marker in (b"MOSAICO_PROBE", b"MOSAICO_BRINGUP", b"FIXTURE_VIEW"):
            require(marker not in data, "Application contains a diagnostic fixture marker")
        require(len(data) * 100 <= APP_SLOT_SIZE * 95, "Application exceeds the 95% slot budget")
    return {"chip_id": 32, "min_chip_revision": struct.unpack_from("<H", data, 15)[0],
            "max_chip_revision": struct.unpack_from("<H", data, 17)[0]}


def partition_info(data):
    require(len(data) == 0xC00, "Unexpected partition-table size")
    entries = []
    position = 0
    while data[position:position + 2] == b"\xAA\x50":
        require(position + 32 <= len(data), "Truncated partition entry")
        _, kind, subtype, offset, size, label, flags = struct.unpack_from("<HBBII16sI", data, position)
        entries.append((kind, subtype, offset, size, label.split(b"\0", 1)[0].decode("ascii"), flags))
        position += 32
    require(entries == PARTITIONS, "Partition layout does not match the Mosaico beta profile")
    require(data[position:position + 16] == b"\xEB\xEB" + b"\xFF" * 14, "Missing partition-table MD5")
    require(hashlib.md5(data[:position]).digest() == data[position + 16:position + 32], "Partition-table MD5 mismatch")
    require(set(data[position + 32:]) <= {255}, "Unexpected data after partition table")
    return entries


def within(build, filename):
    require(isinstance(filename, str) and filename and not Path(filename).is_absolute(), "Invalid build-relative flash filename")
    path = (build / filename).resolve()
    require(path.is_relative_to(build) and path.is_file(), "Flash input is missing or outside the build directory")
    return path


def littlefs_info(data):
    require(len(data) == 0x2F0000, "LittleFS image must fill its 0x2F0000-byte partition")
    require(b"littlefs" in data[:8192], "Missing LittleFS superblock in the first metadata pair")


def read_build(build, version):
    build = build.resolve()
    args = json.loads((build / "flasher_args.json").read_text(encoding="utf-8"))
    description = json.loads((build / "project_description.json").read_text(encoding="utf-8"))
    require(description.get("project_name") == PROJECT and description.get("target") == "esp32s31",
            "Build is not the main Mosaico application")
    require(description.get("project_version") == version, "Build project version mismatch")
    require(args.get("flash_settings") == {"flash_mode": "dio", "flash_size": "16MB", "flash_freq": "80m"},
            "Unexpected build flash settings")
    require(args.get("extra_esptool_args", {}).get("chip") == "esp32s31", "Build flash target mismatch")
    require(args.get("extra_esptool_args", {}).get("stub") is False, "Unexpected native build stub setting")
    supplied = args.get("flash_files", {})
    offsets = {int(offset, 0): filename for offset, filename in supplied.items()}
    require(len(offsets) == len(supplied) == len(PARTS) and set(offsets) == {p[0] for p in PARTS},
            "Unexpected flash parts or offsets")
    files = {}
    for offset, name, maximum in PARTS:
        data = within(build, offsets[offset]).read_bytes()
        require(0 < len(data) <= maximum, f"Invalid size for {name}")
        require(not PRIVATE_PATH.search(data), f"Private path in {name}")
        files[name] = data
    for role, offset in (("bootloader", 0x2000), ("partition-table", 0x8000), ("otadata", 0xE000), ("app", 0x10000), ("spiffs", 0xD10000)):
        detail = args.get(role, {})
        require(int(detail.get("offset", "-1"), 0) == offset and detail.get("file") == offsets[offset]
                and detail.get("encrypted") == "false", f"Inconsistent {role} build metadata")
    image_info(files["bootloader.bin"])
    image_info(files["firmware.bin"], application=True, version=version)
    partition_info(files["partitions.bin"])
    littlefs_info(files["littlefs.bin"])
    require(len(files["boot_app0.bin"]) == 0x2000 and set(files["boot_app0.bin"]) == {255},
            "OTA data must select the initial app slot without a pending update")
    return files


def source_info(root):
    def git(*args):
        return subprocess.check_output(["git", "-C", str(root), *args], stderr=subprocess.DEVNULL)
    commit = git("rev-parse", "HEAD").decode().strip()
    require(re.fullmatch(r"[0-9a-f]{40}", commit), "Cannot determine source baseline")
    names = set(git("ls-files", "-z", "--cached", "--others", "--exclude-standard", "--",
                    "firmware", "hardware/esp-mosaico", "lib/opendroneid", "tools/package_mosaico_release.py").split(b"\0"))
    fingerprint = hashlib.sha256()
    for raw in sorted(names):
        if not raw:
            continue
        path = root / raw.decode("utf-8")
        if path.is_file():
            fingerprint.update(raw + b"\0" + hashlib.sha256(path.read_bytes()).digest())
    return {"source_commit": commit, "source_dirty": bool(git("status", "--porcelain")),
            "source_snapshot_sha256": fingerprint.hexdigest()}


def dependency_notices(root):
    """Retain native dependency notices and compiled-source copyright banners."""
    description = json.loads((root / ".work/mosaico-build/project_description.json").read_text())
    idf = Path(description["idf_path"])
    roots = {"esp-idf": idf, "arduino-esp32": root / ".work/arduino-esp32",
             "arduino-tinyusb": root / ".work/arduino-lib-builder/components/arduino_tinyusb",
             "esp-nimble-cpp": root / ".work/esp-nimble-cpp", "lvgl": root / "hardware/spotpear/lib/lvgl",
             "opendroneid": root / "lib/opendroneid", "esp-mosaico-bsp": root / ".work/esp-mosaico-bsp"}
    for name, raw in zip(description["build_components"], description["build_component_paths"]):
        if "managed_components" in raw:
            require(re.fullmatch(r"[A-Za-z0-9_-]+", name), "Invalid dependency name")
            roots["managed/" + name] = Path(raw)
    notice_name = re.compile(r"^(licen[cs]e|copying|copyright|notice)([._-]|$)", re.I)
    files = {}
    for label, directory in roots.items():
        require(directory.is_dir(), f"Missing dependency notices: {label}")
        for parent, directories, names in os.walk(directory):
            directories[:] = [name for name in directories if not name.startswith(".")
                              and name not in ("docs", "tests", "test", "examples", "tools", "contrib", "build")]
            for name in names:
                if notice_name.match(name):
                    path = Path(parent) / name
                    require(path.is_file() and not path.is_symlink(), "Invalid dependency notice input")
                    files[label + "/" + path.relative_to(directory).as_posix()] = path.read_bytes()
    toolchain = Path(description["c_compiler"]).parents[1]
    for relative in ("gcc/COPYING.RUNTIME", "gcc/COPYING3", "newlib/COPYING.NEWLIB", "newlib/COPYING.LIBGLOSS", "picolibc/COPYING.picolibc"):
        path = toolchain / "share/licenses" / relative
        require(path.is_file(), "Missing compiler runtime notice")
        files["compiler-runtime/" + relative] = path.read_bytes()
    for name in ("MARAUDER-LICENSE.txt", "FLOCK-NOIR-LICENSE.txt", "Montserrat-OFL.txt", "Unscii-NOTICE.txt", "ESP32DualBandWardriver-LICENSE.txt"):
        files["application-references/" + name] = (root / "docs/licenses" / name).read_bytes()
    ofl = (root / "docs/licenses/Montserrat-OFL.txt").read_text(encoding="utf-8")
    ofl_body = ofl[ofl.index("SIL OPEN FONT LICENSE Version 1.1"):]
    files["fonts/Font-Awesome-5-OFL.txt"] = (
        "Font Awesome 5 font glyphs by Fonticons, Inc.\nhttps://fontawesome.com/\n"
        "The LVGL Montserrat font sources identify their merged FontAwesome5 font glyphs.\n"
        "Font Awesome font files use SIL OFL 1.1: https://fontawesome.com/license/free\n\n" + ofl_body).encode()
    banners = {}
    commands = json.loads((root / ".work/mosaico-build/compile_commands.json").read_text())
    resolved_roots = [(label, directory.resolve()) for label, directory in roots.items()]
    for command in commands:
        path = Path(command["file"]).resolve()
        owner = next(((label, directory) for label, directory in resolved_roots if path.is_relative_to(directory)), None)
        if owner is None or not path.is_file():
            continue
        with path.open("rb") as source_file:
            header = source_file.read(16384).decode("utf-8", "replace")
        for match in re.finditer(r"/\*[\s\S]*?\*/|(?m:^[ \t]*//[^\n]*(?:\n[ \t]*//[^\n]*)*)", header):
            text = match.group()
            if re.search(r"copyright|SPDX-License-Identifier|permission is hereby granted", text, re.I):
                public_name = owner[0] + "/" + path.relative_to(owner[1]).as_posix()
                banners.setdefault(text, []).append(public_name)
    files["COMPILED-COPYRIGHT-NOTICES.txt"] = "\n\n".join(
        "Files: " + ", ".join(sorted(set(names))) + "\n" + text for text, names in sorted(banners.items())).encode()
    files["README.txt"] = (
        "Native ESP-Mosaico build dependency licenses and copyright notices.\n"
        "License files retain their upstream text. Copyright banners are retained\n"
        "from compiled third-party source files. Dependency distributions can\n"
        "include optional components that are not enabled in this firmware.\n"
        "The Arduino corresponding-source and relinking materials accompany\n"
        "the release separately. Each component keeps its own license.\n").encode()
    files["SHA256SUMS.txt"] = "".join(f"{digest(data)}  {name}\n" for name, data in sorted(files.items())).encode()
    output = io.BytesIO()
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(files.items()):
            require(not PRIVATE_PATH.search(data) and not PRIVATE_PATH.search(name.encode()), "Private path in third-party notice")
            entry = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            archive.writestr(entry, data)
    return output.getvalue()


def release_notices(root, dependency_archive=None):
    """Retain the exact decoder source and notices used by this native build."""
    helix = root / "hardware/esp-mosaico/app/managed_components/chmorgan__esp-libhelix-mp3"
    bsp_license = root / ".work/esp-mosaico-bsp/LICENSE"
    require(helix.is_dir() and bsp_license.is_file(), "Missing installed third-party source or BSP license")
    source = io.BytesIO()
    with zipfile.ZipFile(source, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for path in sorted(helix.rglob("*")):
            relative = path.relative_to(helix)
            if not path.is_file() or any(part.startswith(".") for part in relative.parts):
                continue
            data = path.read_bytes()
            require(not PRIVATE_PATH.search(data), "Private path in decoder source archive")
            entry = zipfile.ZipInfo("esp-libhelix-mp3/" + relative.as_posix(), (2026, 1, 1, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            archive.writestr(entry, data)
    return {
        "DRAGON-MIT-LICENSE.txt": (root / "LICENSE").read_bytes(),
        "MOSAICO-BSP-LICENSE.txt": bsp_license.read_bytes(),
        "MOSAICO-BSP-NOTICE.txt": (
            "ESP-Mosaico board support package, Apache-2.0.\n"
            "https://github.com/esp-mosaico/esp-mosaico-bsp\n"
            "Source revision 72705d960806c6c0890d465ce2e617ac9ea5beba.\n"
            "Board integration and native LVGL adapter are Dragon Detector code.\n").encode(),
        "HELIX-RPSL.txt": (helix / "libhelix-mp3/RPSL.txt").read_bytes(),
        "HELIX-WRAPPER-LICENSE.txt": (helix / "LICENSE").read_bytes(),
        "HELIX-NOTICE.txt": (
            "Helix DNA Client technology included. Copyright (c) RealNetworks, Inc., 1995-2002. All rights reserved.\n"
            "Corresponding decoder source and retained licenses are in helix-mp3-source.zip.\n"
            "The native build uses the installed esp-libhelix-mp3 1.0.3 component.\n").encode(),
        "helix-mp3-source.zip": source.getvalue(),
        "FONT-LICENSE.txt": (root / "docs/licenses/Montserrat-OFL.txt").read_bytes(),
        "ASCII-FONT-NOTICE.txt": (root / "docs/licenses/Unscii-NOTICE.txt").read_bytes(),
        "ESP32DualBandWardriver-LICENSE.txt": (root / "docs/licenses/ESP32DualBandWardriver-LICENSE.txt").read_bytes(),
        "THIRD-PARTY-NOTICES.txt": (
            "Dragon Detector native dependencies retain their individual licenses.\n"
            "third-party-notices.zip contains the SDK, Arduino, TinyUSB, NimBLE,\n"
            "LVGL, OpenDroneID, board/storage/sensor dependency notices and compiled\n"
            "third-party copyright banners. Embedded Montserrat and Font Awesome\n"
            "font glyphs use SIL OFL 1.1; Unscii ASCII glyphs are public domain/CC0.\n"
            "The node-protocol MIT notice is also included. Human authors and\n"
            "upstream notices are retained in those files. Corresponding Arduino\n"
            "source and relinking materials accompany the release separately.\n").encode(),
        "third-party-notices.zip": dependency_notices(root) if dependency_archive is None else dependency_archive,
    }


def validate_release(output):
    """Validate a complete public beta directory without an installed SDK."""
    output = Path(output)
    require(output.is_dir() and not output.is_symlink(), "Missing or linked release directory")
    for path in [output, *output.iterdir()]:
        info = path.lstat()
        require(not path.is_symlink() and not (getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT),
                "Release contains a symlink or reparse point")
        require(path == output or path.is_file(), "Release must contain only regular files")
    release = json.loads((output / "release.json").read_text(encoding="utf-8"))
    version, iteration = release.get("version"), release.get("beta_iteration")
    require(isinstance(version, str) and re.fullmatch(r"\d+\.\d+\.\d+", version), "Invalid release version")
    require(type(iteration) is int and 1 <= iteration <= 99, "Invalid beta iteration")
    build_id = f"{version}-mosaico-beta.{iteration}"
    common = {"board": BOARD, "hardware_revision": "1.2", "version": version, "release_channel": "beta",
              "beta_iteration": iteration, "build_id": build_id, "physical_validation": False, "flash_size": FLASH_SIZE}
    require(set(release) == set(common) | {"schema", "parts", "installation_modes", "archive"}, "Unexpected release metadata fields")
    require(all(release.get(key) == value for key, value in common.items()) and release.get("physical_validation") is False
            and release.get("schema") == 1 and release.get("installation_modes") == ["fresh"], "Invalid release identity")
    archive_name = f"dragon-detector-esp_mosaico-{build_id}.zip"
    members = {name for _, name, _ in PARTS} | NOTICE_NAMES | {"factory.json", "build-info.json", "memory-budget.json", "README.txt", "SHA256SUMS.txt"}
    expected_names = members | {"release.json", archive_name}
    require({path.name for path in output.iterdir()} == expected_names, "Unexpected or missing release files")
    files = {name: (output / name).read_bytes() for name in expected_names}
    for name, data in files.items():
        require(data and not PRIVATE_PATH.search(data), f"Empty file or private path in {name}")
    parts = []
    for offset, name, maximum in PARTS:
        require(0 < len(files[name]) <= maximum, f"Invalid release size for {name}")
        parts.append({"path": name, "offset": offset, "size": len(files[name]), "sha256": digest(files[name])})
    require(release.get("parts") == parts, "Release binary metadata mismatch")
    image_info(files["bootloader.bin"])
    image_info(files["firmware.bin"], application=True, version=version)
    partition_info(files["partitions.bin"])
    littlefs_info(files["littlefs.bin"])
    require(files["boot_app0.bin"] == b"\xff" * 0x2000, "Unexpected initial OTA data")
    manifest = json.loads(files["factory.json"])
    expected_manifest = dict(common, name="Dragon Detector — ESP-Mosaico CoreBoard v1.2 (hardware-test beta)",
                             new_install_prompt_erase=True, new_install_improv_wait_time=0,
                             builds=[{"chipFamily": "ESP32-S31", "parts": [{"path": p["path"], "offset": p["offset"]} for p in parts]}])
    require(manifest == expected_manifest, "Factory manifest does not match the release")
    info = json.loads(files["build-info.json"])
    require(set(info) == set(common) | {"name", "target", "hardware_validation", "installation_modes",
            "factory_erases_internal_nor", "nand_erased", "update_available", "provenance", "memory"},
            "Unexpected build-info metadata fields")
    require(all(info.get(key) == value for key, value in common.items()) and info.get("physical_validation") is False
            and info.get("target") == "esp32s31" and info.get("hardware_validation") == "physically-unverified"
            and info.get("installation_modes") == ["fresh"] and info.get("factory_erases_internal_nor") is True
            and info.get("nand_erased") is False and info.get("update_available") is False, "Invalid build-info claims")
    provenance = info.get("provenance", {})
    require(set(provenance) == {"source_commit", "source_snapshot_sha256", "source_dirty"}, "Unexpected source provenance fields")
    require(re.fullmatch(r"[0-9a-f]{40}", provenance.get("source_commit", ""))
            and re.fullmatch(r"[0-9a-f]{64}", provenance.get("source_snapshot_sha256", ""))
            and type(provenance.get("source_dirty")) is bool, "Missing source provenance")
    memory = json.loads(files["memory-budget.json"])
    require(memory == info.get("memory") and memory.get("app_bytes") == len(files["firmware.bin"])
            and memory.get("app_slot_bytes") == APP_SLOT_SIZE
            and memory.get("app_slot_free_bytes") == APP_SLOT_SIZE - len(files["firmware.bin"])
            and memory.get("littlefs_image_bytes") == 0x2F0000 and memory.get("nand_in_flash_image") is False,
            "Invalid memory budget")
    require(release.get("archive") == {"path": archive_name, "size": len(files[archive_name]), "sha256": digest(files[archive_name])},
            "Release archive metadata mismatch")
    with zipfile.ZipFile(io.BytesIO(files[archive_name])) as archive:
        require(len(archive.infolist()) == len(members) and set(archive.namelist()) == members, "Unexpected firmware archive files")
        for name in members:
            require(archive.read(name) == files[name], f"Archive file differs from release: {name}")
    sums = "".join(f"{digest(files[name])}  {name}\n" for name in sorted(members - {"SHA256SUMS.txt"})).encode()
    require(files["SHA256SUMS.txt"] == sums, "Incorrect release checksum manifest")
    with zipfile.ZipFile(io.BytesIO(files["helix-mp3-source.zip"])) as source:
        require(source.infolist() and sum(item.file_size for item in source.infolist()) < 16 * 1024 * 1024,
                "Invalid decoder source archive size")
        for item in source.infolist():
            require(item.filename.startswith("esp-libhelix-mp3/") and ".." not in Path(item.filename).parts
                    and not PRIVATE_PATH.search(item.filename.encode()) and not PRIVATE_PATH.search(source.read(item)),
                    "Unexpected file or private path in decoder source archive")
    with zipfile.ZipFile(io.BytesIO(files["third-party-notices.zip"])) as notices:
        require(notices.infolist() and sum(item.file_size for item in notices.infolist()) < 16 * 1024 * 1024,
                "Invalid dependency notice archive size")
        for item in notices.infolist():
            require(not item.filename.startswith(("/", "\\")) and ".." not in Path(item.filename).parts
                    and not PRIVATE_PATH.search(item.filename.encode()) and not PRIVATE_PATH.search(notices.read(item)),
                    "Unexpected file or private path in dependency notice archive")
    return release


def package(build, output, version, beta_iteration=1, provenance=None, notices=None):
    require(re.fullmatch(r"\d+\.\d+\.\d+", version), "Invalid release version")
    require(isinstance(beta_iteration, int) and 1 <= beta_iteration <= 99, "Invalid beta iteration")
    require(not output.exists(), "Output already exists; choose a new staging directory")
    files = read_build(build, version)
    build_id = f"{version}-mosaico-beta.{beta_iteration}"
    parts = [{"path": name, "offset": offset, "size": len(files[name]), "sha256": digest(files[name])}
             for offset, name, _ in PARTS]
    common = {"board": BOARD, "hardware_revision": "1.2", "version": version,
              "release_channel": "beta", "beta_iteration": beta_iteration, "build_id": build_id,
              "physical_validation": False, "flash_size": FLASH_SIZE}
    manifest = dict(common, name="Dragon Detector — ESP-Mosaico CoreBoard v1.2 (hardware-test beta)",
                    new_install_prompt_erase=True, new_install_improv_wait_time=0,
                    builds=[{"chipFamily": "ESP32-S31", "parts": [{"path": p["path"], "offset": p["offset"]} for p in parts]}])
    memory = {"app_bytes": len(files["firmware.bin"]), "app_slot_bytes": APP_SLOT_SIZE,
              "app_slot_free_bytes": APP_SLOT_SIZE - len(files["firmware.bin"]), "reserve_percent": 5,
              "physical_flash_bytes": FLASH_SIZE, "littlefs_image_bytes": len(files["littlefs.bin"]), "nand_bytes": 0x8000000,
              "nand_in_flash_image": False, "psram_bytes": 0x1000000}
    info = dict(common, name="Espressif ESP-Mosaico CoreBoard v1.2", target="esp32s31",
                hardware_validation="physically-unverified", installation_modes=["fresh"],
                factory_erases_internal_nor=True, nand_erased=False, update_available=False,
                provenance=provenance or {}, memory=memory)
    readme = f"""Dragon Detector {version} — ESP-Mosaico CoreBoard v1.2 hardware-test Beta {beta_iteration}

For the ESP32-S31 CoreBoard v1.2 with 16 MB NOR flash and a 480 x 480 display.
Confirm the CoreBoard revision printed on the hardware. This image is not for
CoreBoard v1.0, an ESP32-S3 display or the separate diagnostic application.

This is the main application. It has build and emulator checks, but display,
touch, Wi-Fi/Bluetooth reception, audio, battery, NAND and USB recovery have
not been accepted on physical hardware. Keep a factory backup and recovery
image before replacing the factory application. The partition layout changes.

Fresh installation erases the 16 MB NOR flash, including existing settings,
factory firmware and NOR files. It does not erase or format the separate NAND.
The included LittleFS image initializes the NOR filesystem for a fresh install.
This beta has no Update option. Use the matching browser installer and follow
its manual BOOT/download instructions. A successful write is not a hardware
acceptance result. Never change eFuse, encryption or secure-boot settings.

The app uses native 480 x 480 navigation, radar and passive discovery,
themes, clocks and timers, files, audio and node telemetry workflows.
An external battery-backed RTC is not present. NAND mount failures preserve
existing data and are reported rather than triggering automatic formatting.
There is no onboard microSD slot. Expansion-module applications, sleep and USB
mass storage are not implemented in this beta.

Firmware parts and their offsets are in factory.json. SHA256SUMS.txt covers
the files in this archive. release.json, outside the archive, also records
the ZIP checksum and every binary checksum. The decoder source and required
notices are included separately.

Corresponding dependency source, compatibility patches and relinking materials:
https://valleytech-dragon-detector.pages.dev/resources/mosaico-build-materials-{version}-beta{beta_iteration}/README.html
"""
    files.update({"factory.json": encoded(manifest), "build-info.json": encoded(info),
                  "memory-budget.json": encoded(memory), "README.txt": readme.encode("utf-8")})
    files.update(release_notices(ROOT) if notices is None else notices)
    files["SHA256SUMS.txt"] = "".join(f"{digest(data)}  {name}\n" for name, data in sorted(files.items())).encode()
    archive_data = io.BytesIO()
    with zipfile.ZipFile(archive_data, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
        for name, data in sorted(files.items()):
            entry = zipfile.ZipInfo(name, (2026, 1, 1, 0, 0, 0))
            entry.compress_type = zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            archive.writestr(entry, data)
    blob = archive_data.getvalue()
    archive_name = f"dragon-detector-esp_mosaico-{build_id}.zip"
    release = dict(common, schema=1, parts=parts, installation_modes=["fresh"],
                   archive={"path": archive_name, "size": len(blob), "sha256": digest(blob)})
    files[archive_name], files["release.json"] = blob, encoded(release)
    for name, data in files.items():
        require(not PRIVATE_PATH.search(data), f"Private path in packaged {name}")
    output.mkdir(parents=True)
    for name, data in files.items():
        (output / name).write_bytes(data)
    return release


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build", type=Path, default=ROOT / ".work/mosaico-build")
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--beta-iteration", type=int, default=1)
    args = parser.parse_args()
    try:
        header = (ROOT / "firmware/include/dragon_version.h").read_text(encoding="utf-8")
        match = re.search(r'^#define DRAGON_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"$', header, re.M)
        require(match is not None, "Missing DRAGON_VERSION")
        release = package(args.build.resolve(), args.output.resolve(), match[1], args.beta_iteration, source_info(ROOT))
        validate_release(args.output.resolve())
    except (ValueError, OSError, UnicodeError, KeyError, TypeError, subprocess.CalledProcessError) as error:
        print(f"Mosaico packaging stopped: {error}", file=sys.stderr)
        return 1
    print(json.dumps({"build_id": release["build_id"], "parts": len(release["parts"]),
                      "app_bytes": next(p["size"] for p in release["parts"] if p["path"] == "firmware.bin"),
                      "archive_sha256": release["archive"]["sha256"],
                      "physical_validation": False}, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
