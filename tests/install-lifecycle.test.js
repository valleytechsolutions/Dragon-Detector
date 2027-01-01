import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {clockInstallDialogClass} from '../web/clock-install-dialog.js';
import {completeInstallSession} from '../web/install-clock.js';

const source=readFileSync(new URL('../web/vendor/esp-web-tools-10.4.0-hwcheck/install-dialog-im156JnI.js',import.meta.url),'utf8');
const start=source.indexOf('async _initialize(e=!1)');
const end=source.indexOf('_startInstall(e)',start);
assert(start>0 && end>start,'Pinned post-install lifecycle changed');
const initialize=source.slice(start,end);
const manifest={name:'P4 factory',new_install_prompt_erase:true,new_install_improv_wait_time:0};
function fixture(failReload=false, autoClock=true) {
  let downloads=0;
  const fetch=async()=>{
    if (++downloads===2 && failReload) throw new Error('Network unavailable');
    return {json:async()=>structuredClone(manifest)};
  };
  const Base=new Function('fetch','location','return class {'+initialize+' _startInstall() {} _closeDialog() {this.closed=true;} }')(fetch,{toString:()=> 'https://example.test/'});
  const Dialog=clockInstallDialogClass(Base);
  const dialog=new Dialog();
  dialog.port={readable:{},writable:{}};
  dialog.manifestPath='factory.json'; dialog.expectedManifest=manifest;
  dialog.autoClock=autoClock; dialog.updateComplete=Promise.resolve();
  return dialog;
}
for (const failReload of [false,true]) {
  const dialog=fixture(failReload);
  await dialog._initialize();
  assert.equal(dialog._manifest.new_install_prompt_erase,false);
  assert.equal(manifest.new_install_prompt_erase,true);
  dialog._installState={state:'finished'};
  await dialog._initialize(true);
  assert.equal(dialog.installSucceeded,true);
  assert.equal(dialog.closed,true,'A completed write must reach the clock/USB handoff');
  if (failReload) assert.doesNotMatch(dialog.installError,/manifest changed/);
}

const manual=fixture(true,false);
await manual._initialize(); manual._installState={state:'finished'};
await manual._initialize(true);
assert.equal(manual.installSucceeded,true);
assert.match(manual.installError,/Firmware was written successfully/);
assert.equal(manual.closed,undefined);

const disconnected=fixture();
await disconnected._initialize(); disconnected._installState={state:'finished'};
disconnected.port.readable=null;
await disconnected._initialize(true);
assert.equal(disconnected.installSucceeded,true);
assert.equal(disconnected.closed,true);
assert.doesNotMatch(disconnected.installError,/manifest changed/);

// A successful UART flash can have no running native-USB clock endpoint.
// Handoff must report a setup failure without issuing clock writes or losing
// the already-completed firmware result.
let closes=0;
const commands=[];
const done=fixture(); done._installState={state:'finished'};
await assert.rejects(completeInstallSession({readable:null,writable:null},'waveshare_p4_knob',
  {succeeded:done.installSucceeded,autoClock:true},{delay:async()=>{},makeLink:()=>({
    open:async()=>{},close:async()=>closes++,write:async command=>commands.push(command),
    wait:async()=>{throw new Error('Board response timed out.');},
  })}),/timed out/);
assert.equal(done.installSucceeded,true);
assert.equal(closes,3);
assert.deepEqual(commands,Array(9).fill('badge info'));
console.log('PASS: actual vendored Fresh reload and UART clock handoff retain successful firmware writes and do not reuse a mutated manifest as a new verification result.');
