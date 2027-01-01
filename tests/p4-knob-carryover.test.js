import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles,validateManifest,connectedProfile} from '../web/board-profiles.js';
import {parseBadgeInfo} from '../web/firmware-compat.js';
import {resourceSetup,hasSd} from '../web/sd-resources.js';
import {p4UpdateSlot,readP4UpdateSlot} from '../web/p4-install.js';
import {deviceQuery} from '../web/device-query.js';

// Exact manifests of the official P4 Beta 2 packages: the first Beta 2 build
// and the 0.14.17 package published with this release.
const fixture=(mode,version='0.14.12')=>JSON.parse(readFileSync(new URL(`./fixtures/waveshare-p4-knob-${version}-beta2-${mode}.json`,import.meta.url)));
const board='waveshare_p4_knob';

test('official P4 Knob Beta 2 manifests pass for their own slots only',()=>{
  assert.equal(boardProfiles[board].chipFamily,'ESP32-P4');
  assert.equal(boardProfiles[board].guide,'guides/WAVESHARE-P4-KNOB-175.html');
  for(const version of ['0.14.12','0.14.17']){
    validateManifest(fixture('factory',version),board,'factory');
    validateManifest(fixture('update',version),board,'update');
    validateManifest(fixture('update-app1',version),board,'update',1);
    assert.throws(()=>validateManifest(fixture('update-app1',version),board,'update',0));
    assert.throws(()=>validateManifest(fixture('update',version),board,'update',1));
    assert.throws(()=>validateManifest(fixture('factory',version),board,'factory',1),/application slot/);
    assert.throws(()=>validateManifest(fixture('factory',version),'waveshare_185b','factory'));
  }
  // Each version is pinned to its own application image.
  const swapped=fixture('factory','0.14.17');swapped.application_sha256=fixture('factory').application_sha256;
  assert.throws(()=>validateManifest(swapped,board,'factory'),/Beta 2/);
  const old=JSON.parse(readFileSync(new URL('./fixtures/waveshare-p4-knob-0.14.8-factory.json',import.meta.url)));
  assert.throws(()=>validateManifest(old,board,'factory'),/Beta 2/);
  for(const field of ['application_sha256','version','beta_iteration']){
    const bad=fixture('factory');bad[field]=field==='beta_iteration'?1:'wrong';
    assert.throws(()=>validateManifest(bad,board,'factory'),/Beta 2/);
  }
});

test('P4 Knob handshake, SD starter pack and update slot rules',()=>{
  assert.equal(connectedProfile(parseBadgeInfo('BADGE_INFO 0.14.8 466 READY Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75')),board);
  assert.equal(parseBadgeInfo('BADGE_INFO 0.14.7 466 READY Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75'),null);
  assert.ok(hasSd(board));
  assert.equal(resourceSetup(board,fixture('factory')),null);
  const legacy=JSON.parse(readFileSync(new URL('./fixtures/waveshare-p4-knob-0.14.8-factory.json',import.meta.url)));
  assert.match(resourceSetup(board,legacy).title,/P4 Knob microSD starter pack/);
  assert.equal(p4UpdateSlot('P4_LAYOUT layout=1 revision=301 running=65536 boot=65536'),0);
  assert.equal(p4UpdateSlot('P4_LAYOUT layout=1 revision=301 running=6356992 boot=6356992'),1);
  assert.throws(()=>p4UpdateSlot('P4_LAYOUT layout=1 revision=301 running=65536 boot=6356992'),/OTA boot change/);
  assert.throws(()=>p4UpdateSlot('P4_LAYOUT layout=1 revision=201 running=65536 boot=65536'),/revision 3/);
});

test('P4 update preflight can query a running legacy or Beta 2 board and always closes USB',async()=>{
  for(const version of ['0.14.8','0.14.12'])for(const [address,slot] of [[65536,0],[6356992,1]]){
    const writes=[];let closed=0,retries=0;
    const link={async open(){},async close(){closed++;},async write(command){writes.push(command);},
      async wait(match){
        if(writes.at(-1)==='install layout'&&retries++===0)throw new Error('Board response timed out.');
        const line=writes.at(-1)==='badge info'?`BADGE_INFO ${version} 466 READY Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75`:`P4_LAYOUT layout=1 revision=301 running=${address} boot=${address}`;
        assert.ok(match(line));return line;
      }};
    assert.equal(await readP4UpdateSlot({}, {makeLink:()=>link}),slot);
    assert.deepEqual(writes,['badge info','install layout','install layout']);
    assert.equal(closed,1);
  }
});

// M27: P4 Update writes only the running app slot, so unmounted file storage does not make it another board.
test('P4 update preflight accepts the right board when its file storage did not mount',async()=>{
  const writes=[];
  const link={async open(){},async close(){},async write(command){writes.push(command);},
    async wait(match){const line=writes.at(-1)==='badge info'?'BADGE_INFO 0.14.17 466 NO_STORAGE Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75':'P4_LAYOUT layout=1 revision=301 running=65536 boot=65536';assert.ok(match(line));return line;}};
  assert.equal(await readP4UpdateSlot({}, {makeLink:()=>link}),0);
  assert.deepEqual(writes,['badge info','install layout']);
  const other={...link,async wait(){return 'BADGE_INFO 0.14.17 466 NO_STORAGE Waveshare ESP32-S3-Touch-AMOLED-1.75C';}};
  await assert.rejects(readP4UpdateSlot({}, {makeLink:()=>other}),/Connect the running Waveshare P4 knob/);
});

test('the layout exception does not permit mutations or multiline serial commands',async()=>{
  const link={async write(){throw new Error('must not write');}};
  for(const command of ['install erase','install layout now','install layout\nreset',' install layout'])
    await assert.rejects(deviceQuery(link,command,()=>true),/read-only/);
});
