"""Stage the pinned official P4 Knob 0.14.12 Beta 2 release for the web flasher.

Run before build_static_site.py. The complete GitHub release archive, every
member and each flash manifest are checked before the destination is replaced.
No local firmware build or live-site package can silently change this release.
"""
import argparse
import hashlib
import importlib
import io
import json
import os
import pathlib
import re
import shutil
import ssl
import stat
import tempfile
import urllib.error
import urllib.request
import zipfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
BOARD = 'waveshare_p4_knob'
TAG = 'v0.14.12-p4-beta.2'
VERSION = '0.14.12'
SOURCE_COMMIT = '26f28604c384cbdfca62b52352260b4c8a9db5fc'
SOURCE = ('https://github.com/valleytechsolutions/Dragon-Detector/releases/download/'
          + TAG + '/dragon-detector-waveshare_p4_knob-0.14.12.zip')
TARGET = ROOT / 'web' / 'firmware' / BOARD
ARCHIVE_NAME = 'dragon-detector-waveshare_p4_knob.zip'
ARCHIVE_SHA256 = 'bdaf6edf2dda7fce15a6b64d8eb6b07cc1f1038486be4c1d8520defd1863af5d'
SUMS_SHA256 = 'b8d5d6a27c7b0fa17b2b8ed619488fe8dd741e544bd64a5715d375703b0935f1'
FILE_SHA256 = {
    'BOARD-STATUS.md': '0bd5d8b83cdbc9fb693ffbf8c66dea0c9498b0b695fd18e9bc7e7a96044ef8b1',
    'boot_app0.bin': 'f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0',
    'bootloader.bin': 'd32c922d7b5f3e2c7b296d1dd2d718d3465094178c51c252eb1f6dae0c7437ba',
    'build-info.json': '419388ce7158e65fb7cea70653d5855bcc7e7987df0f0481f53f21f32859fb3c',
    'CREDITS.md': 'a3caef31b90a4ce7113cd72b2f65178560e89de2a9f3447c7124d3ecf7393c58',
    'ESP32DualBandWardriver-LICENSE.txt': '38f8585087f0c4469cf3016bf9ccd5959dd62a99eeb98a65353db325db97c64b',
    'factory.json': 'dfac7ae7b32475bda4c667b8cf6d25cbc0c75b40b35cb738393fe4354aba382a',
    'firmware.bin': 'a236b79f82e38800809738c8f2a0342c128773089403d4ef0ed1be46fd7fe66b',
    'helix-mp3-source.zip': '962fabe8db19dd217ee1ad2c8054f328e0eade4ca75119f9f316101472b91a6b',
    'LICENSE': '299a68e7fb49e978b2d27347317ccf004a2f85f8f366f008cb97e8a7bce8ced8',
    'littlefs.bin': 'cb16d693f6862b3de40c1c7cbcb41fe1b4b6c1370614aeec30755a7c0ab46e1f',
    'partitions.bin': '7e42d4acd26b400012278870445afe765b4f246c809f01222512a1d1ab955b98',
    'SHA256SUMS.txt': SUMS_SHA256,
    'update-app1.json': 'dc90cf66682ea06e6aaa211bbe7595bda19cf96aacdc379d71e3d6be70520c34',
    'update.json': 'df1dd9dd73a34f32ac8ff943a9227ee1aa862acb06d4aaba1c0195e33a902017',
}
LAYOUTS = {
    'factory.json': [('bootloader.bin', 0x2000), ('partitions.bin', 0x8000),
                     ('boot_app0.bin', 0xe000), ('firmware.bin', 0x10000), ('littlefs.bin', 0xc10000)],
    'update.json': [('firmware.bin', 0x10000)],
    'update-app1.json': [('firmware.bin', 0x610000)],
}
MIB = 1024 * 1024


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def contexts():
    """Use verified system certificates, with certifi as a certificate fallback."""
    found = [ssl.create_default_context()]
    for module in ('certifi', 'pip._vendor.certifi'):
        try:
            found.append(ssl.create_default_context(cafile=importlib.import_module(module).where()))
            break
        except (ImportError, AttributeError, OSError):
            continue
    return found


def fetch():
    request = urllib.request.Request(SOURCE, headers={
        'Cache-Control': 'no-cache', 'User-Agent': 'dragon-detector-p4-carryover'})
    options = contexts()
    for number, context in enumerate(options):
        try:
            with urllib.request.urlopen(request, timeout=60, context=context) as response:
                data = response.read(8 * MIB + 1)
            if len(data) > 8 * MIB:
                raise ValueError('P4 release archive exceeds its download limit')
            return data
        except urllib.error.URLError as error:
            if number == len(options) - 1 or not isinstance(getattr(error, 'reason', None), ssl.SSLCertVerificationError):
                raise


def validate_archive(blob):
    """Return the complete pinned package without writing any files."""
    if len(blob) > 8 * MIB or sha256(blob) != ARCHIVE_SHA256:
        raise ValueError('P4 archive does not match the official Beta 2 checksum')
    with zipfile.ZipFile(io.BytesIO(blob)) as archive:
        entries = archive.infolist()
        names = [entry.orig_filename for entry in entries]
        if len(entries) != len(FILE_SHA256) or len({n.casefold() for n in names}) != len(names):
            raise ValueError('P4 archive has missing or duplicate members')
        if set(names) != set(FILE_SHA256):
            raise ValueError('P4 archive has an unexpected member or unsafe path')
        if sum(e.file_size for e in entries) > 64 * MIB:
            raise ValueError('P4 archive is too large')
        files = {}
        for entry in entries:
            if (not re.fullmatch(r'[A-Za-z0-9][A-Za-z0-9_.-]{0,127}', entry.orig_filename)
                    or entry.filename != entry.orig_filename or entry.file_size > 24 * MIB
                    or entry.flag_bits & 1 or entry.is_dir()
                    or stat.S_ISLNK(entry.external_attr >> 16)
                    or entry.compress_type not in (zipfile.ZIP_STORED, zipfile.ZIP_DEFLATED)):
                raise ValueError('P4 archive has an unsafe member')
            data = archive.read(entry)
            if sha256(data) != FILE_SHA256[entry.filename]:
                raise ValueError(f'P4 member checksum mismatch: {entry.filename}')
            files[entry.filename] = data
    expected = {}
    for line in files['SHA256SUMS.txt'].decode('ascii').splitlines():
        if not line.strip():
            continue
        match = re.fullmatch(r'([a-f0-9]{64})\s+([A-Za-z0-9_.-]+)', line)
        if not match or match[2] in expected:
            raise ValueError('P4 checksum manifest is invalid')
        expected[match[2]] = match[1]
    binaries = {n: sha256(data) for n, data in files.items() if n.endswith('.bin')}
    if expected != binaries:
        raise ValueError('P4 checksum manifest does not cover the exact binary set')
    info = json.loads(files['build-info.json'])
    identity = (info.get('board'), info.get('version'), info.get('release_tag'),
                info.get('source_commit'), info.get('source_dirty'), info.get('flash_size'))
    if identity != (BOARD, VERSION, TAG, SOURCE_COMMIT, False, 32 * MIB):
        raise ValueError('P4 build identity does not match the official release')
    for name, layout in LAYOUTS.items():
        manifest = json.loads(files[name])
        builds = manifest.get('builds', [])
        if (manifest.get('version') != VERSION or manifest.get('release_channel') != 'beta'
                or manifest.get('beta_iteration') != 2
                or manifest.get('application_sha256') != binaries['firmware.bin']
                or len(builds) != 1 or builds[0].get('chipFamily') != 'ESP32-P4'
                or [(p.get('path'), p.get('offset')) for p in builds[0].get('parts', [])] != layout):
            raise ValueError(f'P4 manifest identity or flash layout mismatch: {name}')
    if len(files['firmware.bin']) > 6 * MIB:
        raise ValueError('P4 application exceeds its slot')
    files[ARCHIVE_NAME] = blob
    return files


def reject_links(path):
    """Reject symlinks and Windows reparse points before resolving an output path."""
    path = pathlib.Path(os.path.abspath(path))
    for item in [*path.parents, path]:
        if item.exists() or item.is_symlink():
            metadata = item.lstat()
            if item.is_symlink() or getattr(metadata, 'st_file_attributes', 0) & getattr(stat, 'FILE_ATTRIBUTE_REPARSE_POINT', 0):
                raise ValueError('P4 destination must not traverse a symlink or reparse point')
    return path


def _write(path, data):
    path.write_bytes(data)


def _replace(source, target):
    source.replace(target)


def stage_archive(blob, target=TARGET):
    """Validate first, write a sibling directory, then replace or roll back atomically."""
    files = validate_archive(blob)
    target = reject_links(target)
    if target.exists():
        if not target.is_dir():
            raise ValueError('P4 destination is not a directory')
        for path in target.rglob('*'):
            reject_links(path)
        if ({p.name for p in target.iterdir()} == set(files)
                and all((target / n).is_file() and (target / n).read_bytes() == data for n, data in files.items())):
            return len(files)
    target.parent.mkdir(parents=True, exist_ok=True)
    work = pathlib.Path(tempfile.mkdtemp(prefix='.p4-carryover-', dir=target.parent))
    cleanup = True
    try:
        staged, backup = work / 'package', work / 'previous'
        staged.mkdir()
        for name, data in files.items():
            _write(staged / name, data)
        if any((staged / name).read_bytes() != data for name, data in files.items()):
            raise ValueError('P4 staged file verification failed')
        had_previous = target.exists()
        if had_previous:
            _replace(target, backup)
        try:
            _replace(staged, target)
        except BaseException as error:
            if had_previous:
                try:
                    _replace(backup, target)
                except BaseException:
                    cleanup = False
                    raise RuntimeError(f'P4 replacement failed; previous package preserved at {backup}') from error
            raise
    finally:
        if cleanup:
            if work.resolve().parent != target.parent.resolve():
                raise RuntimeError('P4 staging cleanup path escaped its destination parent')
            shutil.rmtree(work)
    return len(files)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=pathlib.Path, help='Verify a downloaded official release ZIP instead of fetching it')
    parser.add_argument('--target', type=pathlib.Path, default=TARGET, help='Destination package directory')
    args = parser.parse_args(argv)
    cached = args.target / ARCHIVE_NAME
    if args.archive:
        blob = args.archive.read_bytes()
    elif cached.is_file() and sha256(cached.read_bytes()) == ARCHIVE_SHA256:
        blob = cached.read_bytes()
    else:
        blob = fetch()
    count = stage_archive(blob, args.target)
    print(f'P4 Knob {VERSION} Beta 2 ready: {count} verified package files.')


if __name__ == '__main__':
    main()
