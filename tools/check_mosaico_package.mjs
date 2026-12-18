// Validate the dedicated S31 package with the same gates used by its installer.
import assert from 'node:assert/strict';
import {existsSync, readFileSync} from 'node:fs';
import {join} from 'node:path';
import {validateMosaicoRelease, verifyMosaicoFiles, sha256} from '../web/mosaico-flash.js';

export async function checkMosaicoPackage(folder) {
  const json = name => JSON.parse(readFileSync(join(folder, name), 'utf8'));
  const release = validateMosaicoRelease(json('release.json'));
  await verifyMosaicoFiles(release, release.parts.map(part => new Uint8Array(readFileSync(join(folder, part.path)))));
  const archive = new Uint8Array(readFileSync(join(folder, release.archive.path)));
  assert.equal(archive.length, release.archive.size, 'Mosaico ZIP size mismatch');
  assert.equal(await sha256(archive), release.archive.sha256, 'Mosaico ZIP checksum mismatch');
  const factory = json('factory.json');
  for (const key of ['board', 'hardware_revision', 'version', 'release_channel', 'beta_iteration', 'build_id', 'physical_validation', 'flash_size']) {
    assert.equal(factory[key], release[key], `Mosaico factory ${key} mismatch`);
  }
  assert.equal(factory.new_install_prompt_erase, true);
  assert.deepEqual(factory.builds, [{chipFamily:'ESP32-S31', parts:release.parts.map(({path, offset}) => ({path, offset}))}]);
  assert.equal(existsSync(join(folder, 'update.json')), false, 'Mosaico beta cannot expose a legacy Update manifest');
}
