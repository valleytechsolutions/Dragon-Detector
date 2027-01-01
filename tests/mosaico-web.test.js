import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles,connectedProfile,supportsBadge,validateManifest} from '../web/board-profiles.js';
import {parseBadgeInfo,hasWifiClock,hasClockTools} from '../web/firmware-compat.js';
import {encodeBadge} from '../web/badge-codec.js';
import {uploadBadge} from '../web/badge-transfer.js';
import {fitBadgeZoom} from '../web/badge-editor.js';
import {syncInstalledClock} from '../web/install-clock.js';

// Exact READY identity produced by badge.cpp with this board's production constants.
const identity='BADGE_INFO 0.14.13 480 READY Espressif ESP-Mosaico';
const board='esp_mosaico';

test('Mosaico USB identity distinguishes its 480 square screen from Elecrow',()=>{
  const profile=boardProfiles[board];
  assert.equal(connectedProfile(parseBadgeInfo(identity)),board);
  assert.equal(connectedProfile(parseBadgeInfo('BADGE_INFO 0.14.13 480 READY Elecrow CrowPanel 2.1 Rotary')),'elecrow_21');
  for(const bad of [identity.replace('0.14.13','0.14.12'),identity.replace('0.14.13','0.15.0'),identity.replace('480','466'),identity.replace('READY','LITE'),identity.replace('READY','NO_STORAGE'),identity.replace('Espressif ESP-Mosaico','ESP-Mosaico')])assert.equal(parseBadgeInfo(bad),null);
  assert.equal(profile.shape,'square');assert.equal(profile.width,480);assert.equal(profile.height,480);
  assert.equal(supportsBadge(board),true);assert.equal(hasWifiClock(board,'0.14.13'),true);assert.equal(hasWifiClock(board,'0.14.12'),false);
  const pins=readFileSync(new URL('../firmware/include/board_pins.h',import.meta.url),'utf8');
  assert.match(pins,/#define BOARD_NAME "Espressif ESP-Mosaico"/);
  assert.match(pins,/#define SCREEN_RES 480/);
});

test('Mosaico always uses its dedicated installer and retains a square badge choice',()=>{
  for(const mode of ['factory','update'])for(const chipFamily of ['ESP32-S3','ESP32-S31'])assert.throws(()=>validateManifest({version:'0.14.13',builds:[{chipFamily}]},board,mode),/dedicated ESP32-S31/);
  const html=readFileSync(new URL('../web/index.html',import.meta.url),'utf8');
  assert.match(html,/href="mosaico.html"/);assert.match(html,/<option value="esp_mosaico">/);
  assert.equal(fitBadgeZoom(480,480,480,0,480,false),1);
});

test('a full 480 square badge keeps its corners and transfers using the production protocol',async()=>{
  const rgba=new Uint8Array(480*480*4);rgba.set([255,0,0,255]);rgba.set([0,255,0,255],rgba.length-4);
  const bytes=encodeBadge(rgba,480,480),view=new DataView(bytes.buffer);
  assert.equal(bytes.length,460808);assert.equal(view.getUint16(4,true),480);assert.equal(view.getUint16(6,true),480);
  assert.deepEqual([...bytes.slice(8,10)],[0xf8,0]);assert.deepEqual([...bytes.slice(-2)],[7,0xe0]);
  let received=0;const replies=[],chunks=[];
  const link={async write(value){
    if(typeof value==='string'){assert.match(value,/^badge upload 460808 [a-f0-9]+$/);replies.push('BADGE_READY');}
    else{assert(value.length<=127);chunks.push(value);received+=value.length;replies.push(`BADGE_ACK ${received}`);if(received===bytes.length)replies.push('BADGE_OK');}
  },async wait(match){const line=replies.shift();assert(match(line));return line;}};
  await uploadBadge(link,bytes);assert.equal(received,bytes.length);assert.equal(replies.length,0);
  assert.deepEqual(Buffer.concat(chunks),Buffer.from(bytes));
});

test('Mosaico clock sync verifies software time without inventing an external RTC',async()=>{
  const now=new Date('2026-12-12T19:00:00Z'),epoch=now.getTime()/1000,offset=-now.getTimezoneOffset(),writes=[];
  let command;
  const link={async open(){},async close(){writes.push('CLOSE');},async write(value){command=value;writes.push(value);},async wait(match){
    const line=command==='badge info'?identity:command.startsWith('time ')?'TIME_OK':command.startsWith('clock offset ')?'CLOCK_OK':command==='clock status'?`CLOCK_STATUS rtc=0 valid=1 epoch=${epoch} offset=${offset}`:command==='clock hardware'?'CLOCK_HARDWARE detected=0 valid=0 epoch=0':'ORIENTATION_STATUS manual=1 degrees=0';
    assert(match(line));return line;
  }};
  const result=await syncInstalledClock({},board,{makeLink:()=>link,delay:async()=>{},now:()=>now});
  assert.equal(result.board,board);assert.equal(result.valid,true);assert.equal(result.rtc,false);assert.equal(result.rtcVerified,false);
  assert.equal(writes[0],'badge info');assert.equal(writes.at(-1),'CLOSE');
});

test('the companion clock action uses the connected Mosaico without a legacy installer selection',async()=>{
  const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
  const start=app.indexOf("$('finish-clock').onclick=async()=>{")+"$('finish-clock').onclick=async()=>{".length;
  const end=app.indexOf('\n};\n\nfunction badgeRound',start);
  assert(start>0&&end>start);
  const state={},serial={},locks=[];let selected;
  await new Function('serial','deviceProfile','board','busy','firmwareVersion','$','hasClockTools','installLock','syncVerifiedClock','syncInstalledClock','clockResultText','return (async()=>{'+app.slice(start,end)+'})();')(
    serial,board,'',false,'0.14.13',()=>state,hasClockTools,value=>locks.push(value),async(link,id)=>{assert.equal(link,serial);selected=id;return {reason:'Clock set'};},()=>{throw new Error('must use connected link');},()=>''
  );
  assert.equal(selected,board);assert.deepEqual(locks,[true,false]);
});

test('the dedicated installer accepts the published packages and the one this tree builds, each tied to its version',async()=>{
  const {validateMosaicoRelease}=await import('../web/mosaico-flash.js');
  const release=JSON.parse(readFileSync(new URL('./fixtures/esp-mosaico-0.14.17-release.json',import.meta.url)));
  assert.equal(validateMosaicoRelease(release),release);
  const own=readFileSync(new URL('../firmware/include/dragon_version.h',import.meta.url),'utf8').match(/^#define DRAGON_VERSION "([0-9.]+)"$/m)[1];
  for(const version of ['0.14.13','0.14.14','0.14.15','0.14.16',own]){
    const other=structuredClone(release);other.version=version;other.build_id=`${version}-mosaico-beta.1`;assert.equal(validateMosaicoRelease(other),other);
  }
  for(const change of [r=>r.build_id='0.14.13-mosaico-beta.1',r=>r.version='0.14.12',r=>r.beta_iteration=2,r=>r.installation_modes=['update'],r=>r.parts[3].offset=0x690000,r=>r.archive.path='../release.zip']){
    const bad=structuredClone(release);change(bad);assert.throws(()=>validateMosaicoRelease(bad));
  }
  // The page names the package this tree builds and links its dependency materials.
  const html=readFileSync(new URL('../web/mosaico.html',import.meta.url),'utf8');
  assert.ok(html.includes(`Dragon Detector ${own} · Beta 1`));
  assert.ok(html.includes(`mosaico-build-materials-${own}-beta1/`));
  const readme=readFileSync(new URL('../hardware/esp-mosaico/README.md',import.meta.url),'utf8');
  assert.ok(readme.includes(`mosaico-build-materials-${own}-beta1/`));
});
