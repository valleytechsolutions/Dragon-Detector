// Exercise the real browser validator against generated release artifacts.
import {createHash} from 'node:crypto';
import {readFileSync} from 'node:fs';
import {join} from 'node:path';
import {fileURLToPath} from 'node:url';
import {parseArgs} from 'node:util';
import {boardProfiles,validateManifest} from '../web/board-profiles.js';
import {p4PackageFiles} from '../web/p4-install.js';

const {values, positionals} = parseArgs({
  options: {'firmware-dir': {type: 'string', default: fileURLToPath(new URL('../web/firmware/', import.meta.url))}},
  allowPositionals: true,
});
const firmware = values['firmware-dir'];
const boards = positionals.length ? positionals : Object.keys(boardProfiles);
for (const board of boards) {
  // A board with its own installer page (ESP-Mosaico) publishes no ESP Web Tools manifests.
  if (boardProfiles[board]?.dedicatedInstaller) { console.log(`SKIP ${board}: installed from ${boardProfiles[board].dedicatedInstaller}`); continue; }
  const manifest = (file) => JSON.parse(readFileSync(join(firmware, board, file)));
  for (const mode of ['factory', 'update']) validateManifest(manifest(`${mode}.json`), board, mode);
  if (board === 'waveshare_p4_knob') {
    validateManifest(manifest('update-app1.json'), board, 'update', 1);
    // The flasher downloads each P4 file and compares it with the SHA-256 pinned in p4-install.js.
    const version = manifest('factory.json').version, pins = p4PackageFiles[version];
    if (!pins) throw new Error(`waveshare_p4_knob ${version} has no pinned file checksums in web/p4-install.js`);
    for (const mode of ['factory', 'update', 'update-app1']) {
      if (manifest(`${mode}.json`).version !== version) throw new Error(`waveshare_p4_knob ${mode}.json is not version ${version}`);
      for (const part of manifest(`${mode}.json`).builds[0].parts) {
        const digest = createHash('sha256').update(readFileSync(join(firmware, board, part.path))).digest('hex');
        if (digest !== pins[part.path]) throw new Error(`waveshare_p4_knob/${part.path} does not match its pinned checksum`);
      }
    }
  }
  console.log(`PASS browser manifest validation: ${board}`);
}
