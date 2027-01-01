export const MOSAICO_FLASH_BYTES = 0x1000000;
export const MOSAICO_APP_BYTES = 0x680000;
export const MOSAICO_REVISION_REGISTER = 0x20715088;
const PARTS = [
  ['bootloader.bin', 0x2000, 0x6000],
  ['partitions.bin', 0x8000, 0x1000],
  ['boot_app0.bin', 0xe000, 0x2000],
  ['firmware.bin', 0x10000, MOSAICO_APP_BYTES],
  ['littlefs.bin', 0xd10000, 0x2f0000],
];
const digestPattern = /^[a-f0-9]{64}$/;
const filenamePattern = /^[A-Za-z0-9][A-Za-z0-9_.-]{0,127}$/;

export function validateMosaicoRelease(data) {
  if (data?.schema !== 1 || data.board !== 'esp_mosaico' || data.hardware_revision !== '1.2' ||
      !['0.14.13','0.14.14','0.14.15','0.14.16','0.14.17','0.14.18'].includes(data.version) || data.release_channel !== 'beta' || data.beta_iteration !== 1 ||
      data.build_id !== `${data.version}-mosaico-beta.1` || data.physical_validation !== false ||
      !Array.isArray(data.installation_modes) || data.installation_modes.length !== 1 || data.installation_modes[0] !== 'fresh' ||
      data.flash_size !== MOSAICO_FLASH_BYTES || !Array.isArray(data.parts) || data.parts.length !== PARTS.length) {
    throw new Error('This package is not the ESP-Mosaico CoreBoard v1.2 beta.');
  }
  for (let i = 0; i < PARTS.length; i++) {
    const [path, offset, capacity] = PARTS[i];
    const part = data.parts[i];
    if (part?.path !== path || part.offset !== offset || !Number.isSafeInteger(part.size) ||
        part.size < 1 || part.size > capacity || !digestPattern.test(part.sha256)) {
      throw new Error('The Mosaico package has an invalid flash layout or checksum.');
    }
  }
  if (data.parts[1].size !== 0xc00 || data.parts[2].size !== 0x2000 || data.parts[4].size !== 0x2f0000 ||
      !filenamePattern.test(data.archive?.path || '') || !data.archive.path.endsWith('.zip') ||
      !Number.isSafeInteger(data.archive.size) || data.archive.size < 1 || data.archive.size > 32 * 1024 * 1024 ||
      !digestPattern.test(data.archive.sha256)) {
    throw new Error('The Mosaico package metadata is incomplete.');
  }
  return data;
}

export async function sha256(bytes) {
  const digest = await crypto.subtle.digest('SHA-256', bytes);
  return Array.from(new Uint8Array(digest), value => value.toString(16).padStart(2, '0')).join('');
}

function verifyImage(bytes, name) {
  if (bytes.length < 24 || bytes[0] !== 0xe9 || new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength).getUint16(12, true) !== 32) {
    throw new Error(name + ' is not an ESP32-S31 firmware image.');
  }
  if (bytes[2] !== 2 || bytes[3] !== 0x4f) throw new Error(name + ' has unexpected flash settings.');
}

function verifyPartitions(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const expected = [
    [1, 2, 0x9000, 0x5000, 'nvs'],
    [1, 0, 0xe000, 0x2000, 'otadata'],
    [0, 0x10, 0x10000, 0x680000, 'app0'],
    [0, 0x11, 0x690000, 0x680000, 'app1'],
    [1, 0x82, 0xd10000, 0x2f0000, 'spiffs'],
  ];
  for (let i = 0; i < expected.length; i++) {
    const p = i * 32;
    const label = new TextDecoder().decode(bytes.slice(p + 12, p + 28)).split('\0')[0];
    const actual = [bytes[p + 2], bytes[p + 3], view.getUint32(p + 4, true), view.getUint32(p + 8, true), label];
    if (view.getUint16(p, true) !== 0x50aa || JSON.stringify(actual) !== JSON.stringify(expected[i]) || view.getUint32(p + 28, true) !== 0) {
      throw new Error('The partition table does not match the Mosaico beta layout.');
    }
  }
  if (view.getUint16(expected.length * 32, true) !== 0xebeb) throw new Error('Unexpected extra Mosaico partition.');
}

export async function verifyMosaicoFiles(release, files) {
  validateMosaicoRelease(release);
  if (!Array.isArray(files) || files.length !== PARTS.length) throw new Error('Incomplete Mosaico download.');
  for (let i = 0; i < files.length; i++) {
    const bytes = files[i];
    const part = release.parts[i];
    if (!(bytes instanceof Uint8Array) || bytes.length !== part.size || await sha256(bytes) !== part.sha256) {
      throw new Error(part.path + ' failed checksum verification. Reload before trying again.');
    }
  }
  verifyImage(files[0], 'Bootloader');
  verifyImage(files[3], 'Application');
  verifyPartitions(files[1]);
  return files;
}

export async function checkMosaicoHardware(loader, files) {
  if (loader.chip?.CHIP_NAME !== 'ESP32-S31' || loader.chip.IMAGE_CHIP_ID !== 32) {
    throw new Error('The connected processor is not an ESP32-S31. Nothing was erased.');
  }
  const security = await loader.getSecurityInfo();
  if (loader.secureDownloadMode || security.chipId !== 32 || security.parsedFlags?.SECURE_BOOT_EN !== false ||
      security.parsedFlags?.SECURE_DOWNLOAD_ENABLE !== false || !Number.isInteger(security.flashCryptCnt) || security.flashCryptCnt !== 0) {
    throw new Error('This installer requires an unencrypted development board. Nothing was erased.');
  }
  const flashId = await loader.readFlashId();
  if (!Number.isInteger(flashId) || ((flashId >>> 16) & 0xff) !== 0x18) {
    throw new Error('The connected board does not report 16 MB NOR flash. Nothing was erased.');
  }
  // Vendor BSP reads the first 16 bits of ESP_EFUSE_USER_DATA as (major << 8) | minor.
  // Pinned ESP-IDF places RD_USR_DATA0 at the S31 eFuse base + 0x88. Read only.
  const revisionWord = await loader.readReg(MOSAICO_REVISION_REGISTER);
  if (!Number.isInteger(revisionWord) || (revisionWord & 0xffff) !== 0x0102) {
    throw new Error('CoreBoard v1.2 could not be confirmed from its hardware revision. Nothing was erased.');
  }
  const chipRevision = await loader.chip.getChipRevision(loader);
  if (!Number.isInteger(chipRevision)) throw new Error('The processor revision could not be verified. Nothing was erased.');
  for (const bytes of [files[0], files[3]]) {
    const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    if (chipRevision < view.getUint16(15, true) || chipRevision > view.getUint16(17, true)) {
      throw new Error('This firmware does not support the connected ESP32-S31 revision. Nothing was erased.');
    }
  }
  if (!loader.canVerifyWrittenFlashMd5()) throw new Error('Flash verification is unavailable. Nothing was erased.');
}

export async function installMosaico({release, files, loader, transport, confirmedRevision, confirmedErase, onStatus = () => {}, onProgress = () => {}}) {
  let installed = false;
  let reset = false;
  try {
    if (confirmedRevision !== true || confirmedErase !== true) throw new Error('Confirm CoreBoard v1.2 and the fresh installation before connecting.');
    await verifyMosaicoFiles(release, files);
    onStatus('Connecting to the ESP32-S31 bootloader…');
    await loader.main();
    await checkMosaicoHardware(loader, files);
    onStatus('CoreBoard v1.2 confirmed. Erasing its 16 MB internal NOR flash…');
    await loader.eraseFlash();
    onStatus('Installing Dragon Detector and verifying each written image…');
    await loader.writeFlash({
      fileArray: files.map((data, i) => ({data, address: release.parts[i].offset})),
      flashSize: 'keep', flashMode: 'keep', flashFreq: 'keep', eraseAll: false, compress: true,
      reportProgress: onProgress,
    });
    installed = true;
    if (loader.chip.USB_OTG_SUPPORTED && typeof loader.chip.watchdogReset === 'function') {
      try { await loader.after('hard_reset'); reset = true; } catch { /* Flash verification already completed. */ }
    }
    return {installed, reset};
  } finally {
    try { await transport.disconnect(); } catch { /* A reset can remove the USB device before close finishes. */ }
  }
}
