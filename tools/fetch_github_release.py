"""Stage the exact stable board packages published by a tagged GitHub release."""
from io import BytesIO
from pathlib import Path
import hashlib
import json
import re
import shutil
import ssl
import urllib.error
import urllib.request
import zipfile

from build_release import BOARDS
from fetch_p4_knob_carryover import contexts


STABLE_BOARDS = tuple(board for board in BOARDS if not board.endswith('_beta'))
RELEASES = 'https://github.com/valleytechsolutions/Dragon-Detector/releases/download'
MAX_ASSET_BYTES = 25 * 1024 * 1024  # Cloudflare Pages also serves the original ZIP.
MAX_IMAGE_BYTES = 32 * 1024 * 1024  # Largest stable board's physical flash.
MAX_SOURCE_ARCHIVE_BYTES = 1024 * 1024
FILENAME = re.compile(r'[A-Za-z0-9][A-Za-z0-9._-]*[A-Za-z0-9_-]')
WINDOWS_DEVICES = {'CON', 'PRN', 'AUX', 'NUL'} | {
    f'{device}{number}' for device in ('COM', 'LPT') for number in range(1, 10)
}


def fetch(url, limit, tls_contexts):
    request = urllib.request.Request(url, headers={'User-Agent': 'dragon-detector-release-import'})
    for index, context in enumerate(tls_contexts):
        try:
            with urllib.request.urlopen(request, timeout=60, context=context) as response:
                data = response.read(limit + 1)
            break
        except urllib.error.URLError as error:
            if index == len(tls_contexts) - 1 or not isinstance(error.reason, ssl.SSLCertVerificationError):
                raise ValueError(f'Could not download {url}: {error}') from error
    if len(data) > limit:
        raise ValueError(f'Release asset exceeds its size limit: {url}')
    return data


def read_checksums(data, label):
    checksums = {}
    for line in data.decode('ascii').splitlines():
        match = re.fullmatch(r'([0-9a-f]{64})  (\S+)', line)
        if not match:
            raise ValueError(f'Invalid SHA-256 entry in {label}: {line!r}')
        digest, filename = match.groups()
        if filename in checksums:
            raise ValueError(f'Duplicate checksum in {label}: {filename}')
        checksums[filename] = digest
    return checksums


def check_digest(data, expected, label):
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError(f'SHA-256 mismatch for {label}')


def archive_members(archive, label, board=None):
    members = archive.infolist()
    names = [member.orig_filename for member in members]
    # Required license source for the preserved 2.06 MP3 build. Keep it as one
    # opaque file; its contents are never expanded into the staging directory.
    source_archives = {'helix-mp3-source.zip'} if board == 'waveshare_206' else set()
    if len({name.casefold() for name in names}) != len(names):
        raise ValueError(f'Duplicate ZIP entry in {label}')
    if any(not FILENAME.fullmatch(name) or (name.lower().endswith('.zip') and name not in source_archives)
           or name.split('.', 1)[0].upper() in WINDOWS_DEVICES for name in names):
        raise ValueError(f'Expected flat board files in {label}')
    if any(member.file_size > MAX_IMAGE_BYTES for member in members):
        raise ValueError(f'Oversized ZIP entry in {label}')
    if any(member.orig_filename in source_archives and not 0 < member.file_size <= MAX_SOURCE_ARCHIVE_BYTES
           for member in members):
        raise ValueError(f'Invalid source archive size in {label}')
    return set(names)


def check_manifest(archive, board, mode, version, checksums):
    filename = f'{mode}.json'
    manifest = json.loads(archive.read(filename))
    name = f'Dragon Detector — {BOARDS[board][0]} ({mode})'
    if manifest.get('version') != version or manifest.get('name') != name:
        raise ValueError(f'{board}/{filename} does not identify {board} at {version}')
    builds = manifest.get('builds', [])
    if len(builds) != 1 or builds[0].get('chipFamily') != 'ESP32-S3':
        raise ValueError(f'Invalid chip family in {board}/{filename}')
    parts = [part.get('path') for part in builds[0].get('parts', [])]
    if 'firmware.bin' not in parts or any(part not in checksums for part in parts):
        raise ValueError(f'Unverified binary in {board}/{filename}')


def stage_board(data, digest, asset, board, version, destination):
    check_digest(data, digest, asset)
    with zipfile.ZipFile(BytesIO(data)) as archive:
        entries = archive_members(archive, asset, board)
        required = {'SHA256SUMS.txt', 'build-info.json', 'memory-budget.json', 'factory.json', 'update.json'}
        if not required <= entries:
            raise ValueError(f'Missing board files in {asset}: {sorted(required - entries)}')
        info = json.loads(archive.read('build-info.json'))
        if info.get('board') != board or info.get('version') != version:
            raise ValueError(f'{asset} does not identify {board} at {version}')

        sum_bytes = archive.read('SHA256SUMS.txt')
        checksums = read_checksums(sum_bytes, f'{asset}/SHA256SUMS.txt')
        if checksums.keys() != {name for name in entries if name.lower().endswith('.bin')}:
            raise ValueError(f'Binary checksum list does not match the files in {asset}')
        for mode in ('factory', 'update'):
            check_manifest(archive, board, mode, version, checksums)
        for name, expected in checksums.items():
            check_digest(archive.read(name), expected, f'{asset}/{name}')

        folder = destination / board
        folder.mkdir()
        for member in archive.infolist():
            with archive.open(member) as source, (folder / member.filename).open('wb') as target:
                shutil.copyfileobj(source, target)

    bundle_name = f'dragon-detector-{board}.zip'
    (folder / bundle_name).write_bytes(data)
    with (folder / 'SHA256SUMS.txt').open('ab') as output:
        if not sum_bytes.endswith(b'\n'):
            output.write(b'\n')
        output.write(f'{digest}  {bundle_name}\n'.encode('ascii'))


def read_local(path, limit):
    if path.is_symlink() or not path.is_file():
        raise ValueError(f'Missing release file: {path}')
    with path.open('rb') as handle:
        data = handle.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f'Release asset exceeds its size limit: {path}')
    return data


def stage_release(version: str, destination: Path, release_dir=None, unpublished=False):
    """Fill an empty staging directory with verified ZIPs and their board files.

    The packages come from the GitHub release v<version>, or with release_dir from
    a local copy of its assets (SHA256SUMS.txt and dragon-detector-<board>-<version>.zip).
    Only the published SHA256SUMS.txt is downloaded then, and the local one must be
    the same, so a draft or an edited copy is refused.

    With unpublished=True (release_dir required) the folder holds packages built
    locally for a web-flasher-only release that has no GitHub release: nothing is
    downloaded, and every ZIP still gets the same checks against the folder's list."""
    if unpublished and release_dir is None:
        raise ValueError('An unpublished release needs a local release folder')
    if not re.fullmatch(r'[0-9]+\.[0-9]+\.[0-9]+', version):
        raise ValueError(f'Invalid release version: {version}')
    destination.mkdir(parents=True, exist_ok=True)
    if any(destination.iterdir()):
        raise ValueError(f'Release staging directory is not empty: {destination}')

    base = f'{RELEASES}/v{version}'
    tls_contexts = contexts()
    if release_dir is None:
        source = f'GitHub release v{version}'
        get = lambda name, limit: fetch(f'{base}/{name}', limit, tls_contexts)
    else:
        release_dir = Path(release_dir)
        source = (f'unpublished local release v{version} in {release_dir}' if unpublished
                  else f'local copy of GitHub release v{version} in {release_dir}')
        get = lambda name, limit: read_local(release_dir / name, limit)
    assets = {f'dragon-detector-{board}-{version}.zip': board for board in STABLE_BOARDS}
    sums = get('SHA256SUMS.txt', 16 * 1024)
    # Each ZIP is checked against this list, so a local copy must have the published release's own list.
    if release_dir is not None and not unpublished and sums != fetch(f'{base}/SHA256SUMS.txt', 16 * 1024, tls_contexts):
        raise ValueError(f'{release_dir / "SHA256SUMS.txt"} differs from the SHA256SUMS.txt of the published GitHub release v{version}')
    checksums = read_checksums(sums, f'v{version}/SHA256SUMS.txt')
    separate_assets = {
        f'dragon-detector-{board}-{version}-beta.1.zip'
        for board in ('guition_185_beta', 'waveshare_c5_169', 'esp_mosaico')
    } | {f'dragon-detector-chain_captain-{version}-development.zip',
         f'dragon-detector-waveshare_p4_knob-{version}.zip', 'BUILD-SOURCES.json'}
    if not assets.keys() <= checksums.keys() or checksums.keys() - assets.keys() - separate_assets:
        missing = sorted(assets.keys() - checksums.keys())
        unexpected = sorted(checksums.keys() - assets.keys() - separate_assets)
        raise ValueError(f'Wrong asset list in v{version}/SHA256SUMS.txt (missing: {missing}; unexpected: {unexpected})')
    if release_dir is not None:
        # Every file in the folder is one SHA256SUMS.txt lists, and a separate
        # package that is present must match it too, although it is not staged.
        names = {path.name for path in release_dir.iterdir()} - {'SHA256SUMS.txt'}
        if names - checksums.keys():
            raise ValueError(f'Files not listed in {release_dir / "SHA256SUMS.txt"}: {sorted(names - checksums.keys())}')
        for name in sorted(names - assets.keys()):
            path, digest = release_dir / name, hashlib.sha256()
            if path.is_symlink() or not path.is_file():
                raise ValueError(f'Not a release file: {path}')
            with path.open('rb') as handle:
                for block in iter(lambda: handle.read(1 << 20), b''):
                    digest.update(block)
            if digest.hexdigest() != checksums[name]:
                raise ValueError(f'SHA-256 mismatch for {name}')

    for asset, board in assets.items():
        data = get(asset, MAX_ASSET_BYTES)
        stage_board(data, checksums[asset], asset, board, version, destination)
        print(f'Verified {source}: {board}')
