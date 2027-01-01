import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {clockInstallDialogClass} from '../web/clock-install-dialog.js';
import {checkFlashCapacity} from '../web/hardware-check.js';
import {p4InstallerManifest,p4PackageFiles,readP4UpdateSlot,requireP4Pins,verifyP4Files} from '../web/p4-install.js';
import {validateManifest} from '../web/board-profiles.js';

const vendor=name=>readFileSync(new URL(`../web/vendor/${name}/install-dialog-im156JnI.js`,import.meta.url),'utf8');
const hook='try{if(r.beforeFlash)await r.beforeFlash(h)}catch(e){return n({state:"error",message:e.message,details:{error:"hardware_mismatch",details:e.message}}),await wa(l,h),void await l.disconnect()}';

test('the hardware-check installer differs from upstream only by the beforeFlash hook, placed before any erase or write',()=>{
  const patched=vendor('esp-web-tools-10.4.0-hwcheck'),upstream=vendor('esp-web-tools-10.4.0');
  assert.equal(patched.split(hook).length,2,'exactly one hook');
  assert.equal(patched.replace(hook,''),upstream);
  const at=patched.indexOf(hook);
  // Chip identification and the flash ID read come first; download, erase and write follow.
  assert.ok(patched.lastIndexOf('await h.main(),await h.flashId()',at)>0);
  for(const later of ['state:"preparing"','await h.eraseFlash()','await h.writeFlash('])assert.ok(patched.indexOf(later,at)>at,later);
  // A blob: manifest resolves its parts against the page, so absolute blob: part paths are read as given.
  assert.ok(patched.includes('i.startsWith("blob:")||i.startsWith("data:")?location.toString():new URL(i,location.toString()).toString()'));
});

const manifest=version=>({name:'Dragon Detector — Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75 (update)',version,new_install_prompt_erase:false,new_install_improv_wait_time:0,
  builds:[{chipFamily:'ESP32-P4',parts:[{path:'firmware.bin',offset:0x10000}]}],release_channel:'beta',beta_iteration:2,
  application_sha256:'57d74d7ab0200df5e07f06e152b041749d41704bc73033f54c876ffaceb6a037'});

function dialog(served,{expected=served,p4=true,checks=true}={}){
  const Base=class{async _initialize(){this._manifest=structuredClone(served);}_startInstall(){}_closeDialog(){}};
  const result=new (clockInstallDialogClass(Base))();
  if(checks)Object.assign(result,{expectedManifest:expected,expectedP4Revision:p4?3:null,expectedFlashMB:32,boardName:'Waveshare ESP32-P4 Knob AMOLED 1.75X · Beta 2'});
  return result;
}
const sizes={0x16:'4MB',0x17:'8MB',0x18:'16MB',0x19:'32MB'};
const loader=({chip='ESP32-P4',revision=301,size=0x19}={})=>({chip:{CHIP_NAME:chip,getChipRevision:async()=>revision},DETECTED_FLASH_SIZES:sizes,readFlashId:async()=>(size<<16)|0x4068});

test('a P4 installation checks revision 3.x and 32 MB flash before the installer erases or writes',async()=>{
  const p4=dialog(manifest('0.14.18'));
  await p4._initialize();
  assert.equal(typeof p4._manifest.beforeFlash,'function');
  await p4._manifest.beforeFlash(loader());
  await p4._manifest.beforeFlash(loader({revision:399}));
  for(const [options,message] of [
    [{revision:100},/revision 3\.x\. Nothing was erased/],[{revision:400},/revision 3\.x/],[{chip:'ESP32-S3',revision:2},/revision 3\.x/],
    [{size:0x18},/requires 32 MB flash, but the connected device has 16 MB\. Nothing was erased/],[{size:0x42},/Could not verify this device’s flash capacity\. Nothing was erased/],
  ])await assert.rejects(p4._manifest.beforeFlash(loader(options)),message);
});

test('the installer stops if the manifest it downloads is not the one this page verified',async()=>{
  const changed=dialog(manifest('0.14.18'),{expected:manifest('0.14.17')});
  await changed._initialize();
  assert.equal(changed._state,'ERROR');
  assert.match(changed._error,/manifest changed after verification/);
  assert.equal(changed._manifest.beforeFlash,undefined);
});

// Mirrors ESP Web Tools 10.4.0: _initialize downloads the manifest only while the port is open.
function reopening(served,{failures=0,downloads=true}={}){
  const port={readable:null,writable:null,opens:0,async open(){this.opens++;if(this.opens<=failures)throw new DOMException('The port is already open.','InvalidStateError');this.readable={locked:false};this.writable={locked:false};}};
  const Base=class{async _initialize(){
    if(this.port.readable===null){this._state='ERROR';this._error='Serial port is not readable/writable.';return;}
    if(downloads||!this._manifest)this._manifest=structuredClone(served);
  }_startInstall(){}_closeDialog(){}};
  const result=new (clockInstallDialogClass(Base))();
  Object.assign(result,{port,reopenDelay:1,expectedManifest:served,expectedP4Revision:3,expectedFlashMB:32,boardName:'P4'});
  return result;
}
const factory={...manifest('0.14.18'),name:'Dragon Detector — Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75 (factory)',new_install_prompt_erase:true};

test('Back after a failed install reopens the port once the loader lets go and checks the manifest it downloads again',async()=>{
  const p4=reopening(factory,{failures:3});
  p4.port.readable=p4.port.writable={locked:false};
  await p4._initialize();
  assert.equal(p4._manifest.new_install_prompt_erase,false);
  // The install failed (wrong chip revision); the installer's own reopen lost the race with the loader.
  p4.port.readable=p4.port.writable=null;p4._installState={state:'error',message:'The P4 Knob beta requires ESP32-P4 revision 3.x. Nothing was erased.'};
  const back=p4._initialize();p4._state='DASHBOARD'; // what the installer's Back button does
  await back;
  assert.equal(p4.port.opens,4);
  assert.equal(p4._state,'DASHBOARD');
  assert.equal(typeof p4._manifest.beforeFlash,'function');
  assert.equal(p4._manifest.new_install_prompt_erase,false);
});

test('a manifest kept from an earlier pass is not reported as changed, and a port that stays busy ends in a closable error',async()=>{
  const kept=reopening(factory,{downloads:false});
  kept.port.readable=kept.port.writable={locked:false};
  await kept._initialize();
  kept._installState={state:'error',message:'Failed to initialize.'};
  await kept._initialize();
  assert.notEqual(kept._state,'ERROR');
  const busy=reopening(factory,{failures:Infinity});
  Object.assign(busy,{reopenAttempts:3,_installState:{state:'error',message:'Failed to initialize.'}});
  await busy._initialize();
  assert.equal(busy._state,'ERROR');
  assert.match(busy._error,/could not be reopened after the installation stopped \(Failed to initialize\.\)\. Close this window/);
  const held=reopening(factory);
  Object.assign(held,{reopenAttempts:3,_installState:{state:'error',message:'x'}});
  held.port.readable=held.port.writable={locked:true}; // the loader has not released its reader yet
  await held._initialize();
  assert.equal(held.port.opens,0);
  assert.equal(held._state,'ERROR');
});

test('Back succeeds when the port becomes available on the final allowed attempt',async()=>{
  const last=reopening(factory,{failures:2});
  Object.assign(last,{reopenAttempts:3,_installState:{state:'error',message:'Loader held the port'}});
  await last._initialize();
  assert.equal(last.port.opens,3);
  assert.notEqual(last._state,'ERROR');
  assert.equal(typeof last._manifest.beforeFlash,'function');
  assert.equal(last._manifest.new_install_prompt_erase,false);
});

test('boards installed without hardware checks keep the previous installer behavior',async()=>{
  const other=dialog(manifest('0.14.18'),{checks:false});
  await other._initialize();
  assert.equal(other._manifest.beforeFlash,undefined);
  assert.equal(other._state,undefined);
  assert.equal(other._manifest.new_install_prompt_erase,false);
});

test('flash capacity is read from the flash ID before anything is erased',async()=>{
  await checkFlashCapacity(loader(),32,'P4');
  await assert.rejects(checkFlashCapacity(loader(),undefined,'P4'),/no valid flash capacity/);
});

test('the P4 0.14.18 manifest is accepted only with its own application hash',()=>{
  const update=manifest('0.14.18');
  assert.equal(validateManifest(update,'waveshare_p4_knob','update'),update);
  assert.equal(update.application_sha256,p4PackageFiles['0.14.18']['firmware.bin']);
  assert.throws(()=>validateManifest({...update,application_sha256:p4PackageFiles['0.14.18']['bootloader.bin']},'waveshare_p4_knob','update'),/P4 Knob Beta 2/);
  assert.deepEqual(Object.keys(p4PackageFiles['0.14.18']).sort(),['boot_app0.bin','bootloader.bin','firmware.bin','littlefs.bin','partitions.bin']);
});

// The standard 8 KB boot_app0.bin the P4 package writes at 0xe000.
function bootApp0(){
  const data=new Uint8Array(8192).fill(0xff);
  data.set([1,0,0,0]);data.set([154,152,67,71],28);data.set([0,0,0,0],4096);
  return data.buffer;
}

test('every P4 file is downloaded and checked against its pinned SHA-256, and the checked bytes are returned',async()=>{
  const requested=[];
  const fetchImpl=async(url,options)=>{requested.push([url,options.cache]);return {ok:true,arrayBuffer:async()=>url.endsWith('boot_app0.bin')?bootApp0():new TextEncoder().encode('not the firmware').buffer};};
  const boot={...manifest('0.14.18'),builds:[{chipFamily:'ESP32-P4',parts:[{path:'boot_app0.bin',offset:0xe000}]}]};
  const files=await verifyP4Files(boot,'firmware/waveshare_p4_knob/',{fetchImpl});
  assert.deepEqual([...files.keys()],['boot_app0.bin']);
  assert.deepEqual(new Uint8Array(files.get('boot_app0.bin')),new Uint8Array(bootApp0()));
  await assert.rejects(verifyP4Files(manifest('0.14.18'),'firmware/waveshare_p4_knob/',{fetchImpl}),/firmware\.bin failed checksum verification\. No installation was started\. Reload the page/);
  assert.deepEqual(requested,[['firmware/waveshare_p4_knob/boot_app0.bin','no-cache'],['firmware/waveshare_p4_knob/firmware.bin','no-cache']]);
  await assert.rejects(verifyP4Files(manifest('0.14.17'),'firmware/waveshare_p4_knob/',{fetchImpl}),/no pinned checksums/);
  assert.throws(()=>requireP4Pins(manifest('0.14.17')),/no pinned checksums/);
  assert.throws(()=>requireP4Pins(undefined),/no pinned checksums/);
  assert.equal(requireP4Pins(manifest('0.14.18')),p4PackageFiles['0.14.18']);
  await assert.rejects(verifyP4Files(manifest('0.14.18'),'x/',{fetchImpl:async()=>({ok:false,status:404})}),/HTTP 404/);
  const stalled=(url,{signal})=>new Promise((resolve,reject)=>signal.addEventListener('abort',()=>reject(new DOMException('aborted','AbortError'))));
  await assert.rejects(verifyP4Files(manifest('0.14.18'),'x/',{fetchImpl:stalled,timeoutMs:20}),/timed out/);
  const cancel=new AbortController(),pending=verifyP4Files(manifest('0.14.18'),'x/',{fetchImpl:stalled,signal:cancel.signal});cancel.abort();
  await assert.rejects(pending,/Release check cancelled/);
  // A part without a pin stops the check before any file, even a pinned one listed first, is downloaded.
  const unknown=manifest('0.14.18');unknown.builds[0].parts.push({path:'other.bin',offset:0x610000});
  requested.length=0;
  await assert.rejects(verifyP4Files(unknown,'x/',{fetchImpl}),/other\.bin has no pinned checksum/);
  assert.deepEqual(requested,[],'nothing is downloaded for a part without a pin');
});

test('the installer is handed the checked bytes, not the published file addresses',async()=>{
  const created=[],revoked=[];
  const createURL=blob=>{created.push(blob);return 'blob:test/'+created.length;},revokeURL=url=>revoked.push(url);
  const checked=manifest('0.14.18'),bytes=new TextEncoder().encode('checked app').buffer;
  const installer=p4InstallerManifest(checked,new Map([['firmware.bin',bytes]]),{createURL,revokeURL});
  assert.equal(checked.builds[0].parts[0].path,'firmware.bin','the checked manifest itself is not changed');
  assert.equal(installer.manifest.builds[0].parts[0].path,'blob:test/1');
  assert.equal(installer.manifest.builds[0].parts[0].offset,0x10000);
  assert.equal(installer.manifestURL,'blob:test/2');
  assert.deepEqual(new Uint8Array(await created[0].arrayBuffer()),new Uint8Array(bytes));
  assert.deepEqual(JSON.parse(await created[1].text()),installer.manifest);
  assert.deepEqual({...installer.manifest,builds:undefined},{...checked,builds:undefined});
  installer.revoke();installer.revoke();
  assert.deepEqual(revoked,['blob:test/1','blob:test/2']);
  revoked.length=0;
  const factory={...checked,builds:[{chipFamily:'ESP32-P4',parts:[{path:'firmware.bin',offset:0x10000},{path:'littlefs.bin',offset:0xc10000}]}]};
  assert.throws(()=>p4InstallerManifest(factory,new Map([['firmware.bin',bytes]]),{createURL,revokeURL}),/littlefs\.bin was not checked/);
  assert.deepEqual(revoked,['blob:test/3']);
  const real=p4InstallerManifest(checked,new Map([['firmware.bin',bytes]]));
  assert.match(real.manifestURL,/^blob:/);real.revoke();
});

function link(replies){
  return ()=>({open:async()=>{},close:async()=>{},failure:null,
    write:async command=>{link.sent.push(command);},
    wait:async match=>{const line=replies.shift();if(line instanceof Error)throw line;if(!match(line))throw new Error('unexpected '+line);return line;}});
}
test('P4 Update names native USB when the board does not answer, and keeps the layout error separate',async()=>{
  const identity='BADGE_INFO 0.14.17 466 READY Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75';
  link.sent=[];
  assert.equal(await readP4UpdateSlot({},{makeLink:link([identity,'P4_LAYOUT layout=1 revision=301 running=6356992 boot=6356992'])}),1);
  assert.deepEqual(link.sent,['badge info','install layout']);
  const timeout=()=>new Error('Board response timed out. Check the firmware and reconnect.');
  await assert.rejects(readP4UpdateSlot({},{makeLink:link([timeout(),timeout(),timeout()])}),/needs Dragon Detector running on native USB.*reverse the USB-C plug/);
  await assert.rejects(readP4UpdateSlot({},{makeLink:link([identity,timeout(),timeout(),timeout()])}),/reports its active slot\. Board response timed out/);
  await assert.rejects(readP4UpdateSlot({},{makeLink:link(['BADGE_INFO 0.14.17 466 READY Waveshare ESP32-S3-Touch-AMOLED-1.75'])}),/Connect the running Waveshare P4 knob/);
});

test('the install refuses a P4 package whose version changed after the page loaded it, before downloading any file',async()=>{
  const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
  const from="    if(selected==='waveshare_p4_knob'){\n",to="\n    await port.open(";
  const body=app.slice(app.indexOf(from)+from.length,app.indexOf(to,app.indexOf(from)));
  const run=async({version,mode='update',slot=1})=>{
    const log=[],status={textContent:''};
    const AsyncFunction=(async()=>{}).constructor;
    const result=await new AsyncFunction('$','readP4UpdateSlot','checkRelease','verifyP4Files','p4InstallerManifest','port','selected','releaseVersion',
      `let p4Installer,p4Manifest,manifestPath='network.json';${body.slice(0,body.lastIndexOf('}'))}return {p4Installer,p4Manifest,manifestPath};`)(
      id=>id==='install-mode'?{value:mode}:status,
      async()=>{log.push('slot');return slot;},
      async(board,checkedMode,{appSlot})=>{log.push(`manifest ${board} ${checkedMode} ${appSlot}`);return {version};},
      async(checked,base)=>{log.push('verify '+base);return new Map();},
      checked=>{log.push('installer');return {manifest:{...checked,blob:true},manifestURL:'blob:manifest',revoke(){}};},
      {},'waveshare_p4_knob','0.14.18');
    return {log,result,status:status.textContent};
  };
  await assert.rejects(run({version:'0.14.17'}),/changed to 0\.14\.17 after this page loaded 0\.14\.18\. Select the board again\./);
  const same=await run({version:'0.14.18'});
  assert.deepEqual(same.log,['slot','manifest waveshare_p4_knob update 1','verify firmware/waveshare_p4_knob/','installer']);
  assert.equal(same.result.manifestPath,'blob:manifest');
  assert.deepEqual(same.result.p4Manifest,{version:'0.14.18',blob:true});
  assert.match(same.status,/Checking every P4 firmware file/);
  const fresh=await run({version:'0.14.18',mode:'factory'});
  assert.deepEqual(fresh.log,['manifest waveshare_p4_knob factory 0','verify firmware/waveshare_p4_knob/','installer'],'Fresh installation reads no slot');
});

test('the flasher checks the P4 files when an installation starts and opens the installer on the checked bytes',()=>{
  const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
  const choose=app.slice(app.indexOf('async function chooseBoard('),app.indexOf("document.querySelectorAll('[data-board]').forEach(b=>b.onclick"));
  assert.ok(choose.indexOf("requireP4Pins(data)")>0&&choose.indexOf("requireP4Pins(data)")<choose.indexOf('releaseReady = true'));
  assert.ok(!choose.includes('verifyP4Files'),'selecting the board downloads no firmware');
  const install=app.slice(app.indexOf("$('install-button').onclick"),app.indexOf("$('finish-clock').onclick"));
  const order=['navigator.serial.requestPort()','readP4UpdateSlot(port)','checkRelease(selected,mode,{appSlot})','checked.version!==releaseVersion',
    'p4InstallerManifest(checked,await verifyP4Files(checked,`firmware/${selected}/`))','manifestPath=p4Installer.manifestURL','await port.open(',
    'dialog.manifestPath=manifestPath','dialog.expectedManifest=p4Manifest;dialog.expectedP4Revision=3;dialog.expectedFlashMB=32;','document.body.appendChild(dialog)'];
  order.reduce((at,step)=>{const next=install.indexOf(step,at);assert.ok(next>at,step);return next;},-1);
  assert.match(install,/p4Manifest=p4Installer\.manifest;/);
  assert.match(install,/finally\{p4Installer\?\.revoke\(\);installLock\(false\)/);
  assert.match(install,/catch\(error\)\{\n    p4Installer\?\.revoke\(\);/);
});
