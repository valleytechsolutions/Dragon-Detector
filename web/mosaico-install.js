import {ESPLoader, Transport} from './vendor/esptool-js-c3610b3/bundle.js';
import {installMosaico, validateMosaicoRelease, verifyMosaicoFiles} from './mosaico-flash.js?v=0.14.13-flasher2';

const $ = id => document.getElementById(id);
const packageURL = new URL('https://valleytech-dragon-detector.pages.dev/betas/esp-mosaico-v1.2/release.json');
const supported = !!navigator.serial && window.isSecureContext;
let release, files, busy = false;
$('browser-help').hidden = supported;

function status(text, error = false) {
  $('status').textContent = text;
  $('status').dataset.error = String(error);
}
function controls() {
  $('install').disabled = !supported || busy || !files || !$('confirm-revision').checked || !$('confirm-erase').checked;
  $('confirm-revision').disabled = $('confirm-erase').disabled = busy;
}
async function download(url, maxBytes) {
  const response = await fetch(url, {cache: 'no-cache', signal: AbortSignal.timeout(60000)});
  if (!response.ok) throw new Error('The Mosaico package is unavailable. Please try again later.');
  const declaredLength = Number(response.headers.get('content-length') || 0);
  if (declaredLength > maxBytes) throw new Error('The Mosaico download exceeds its expected size.');
  const data = new Uint8Array(await response.arrayBuffer());
  if (data.length > maxBytes) throw new Error('The Mosaico download exceeds its expected size.');
  return data;
}
async function prepare() {
  try {
    status('Checking the Mosaico beta package…');
    release = validateMosaicoRelease(JSON.parse(new TextDecoder().decode(await download(packageURL, 65536))));
    const downloaded = await Promise.all(release.parts.map(part => download(new URL(part.path, packageURL), part.size)));
    files = await verifyMosaicoFiles(release, downloaded);
    $('version').textContent = 'Dragon Detector ' + release.version + ' · Beta ' + release.beta_iteration;
    $('download').href = new URL(release.archive.path, packageURL).href;
    $('checksums').href = new URL('SHA256SUMS.txt', packageURL).href;
    $('downloads').hidden = false;
    status('Package checksums verified. Confirm your board and installation below.');
  } catch (error) { files = undefined; status(error.message, true); }
  controls();
}
for (const id of ['confirm-revision', 'confirm-erase']) $(id).addEventListener('change', controls);
$('install').addEventListener('click', async () => {
  if ($('install').disabled) return;
  busy = true;
  controls();
  let port;
  try {
    port = await navigator.serial.requestPort({filters: [{usbVendorId: 0x303a}]});
    const transport = new Transport(port);
    const log = $('log');
    log.textContent = '';
    const terminal = {clean() {}, writeLine(value) { log.textContent = (log.textContent + String(value) + '\n').slice(-16000); }, write(value) { log.textContent = (log.textContent + String(value)).slice(-16000); }};
    const loader = new ESPLoader({transport, baudrate: 115200, romBaudrate: 115200, terminal, enableTracing: false});
    const result = await installMosaico({release, files, loader, transport,
      confirmedRevision: $('confirm-revision').checked, confirmedErase: $('confirm-erase').checked,
      onStatus: status,
      onProgress: (index, written, total) => {
        $('progress').hidden = false;
        $('progress').value = ((index + (total ? written / total : 0)) / release.parts.length) * 100;
      },
    });
    $('progress').value = 100;
    status(result.reset ? 'Firmware written and verified. The board is restarting. Hardware checks are still pending for this beta.'
      : 'Firmware written and verified. Restart the board with BOOT released. Hardware checks are still pending for this beta.');
  } catch (error) {
    status(error.name === 'NotFoundError' ? 'USB selection cancelled.' : error.message, error.name !== 'NotFoundError');
    if (port) try { await port.close(); } catch { /* The transport normally closes the port. */ }
  } finally { busy = false; controls(); }
});
prepare();
