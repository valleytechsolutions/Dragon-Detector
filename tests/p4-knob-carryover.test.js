import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles,validateManifest,connectedProfile} from '../web/board-profiles.js';
import {parseBadgeInfo} from '../web/firmware-compat.js';
import {resourceSetup,hasSd} from '../web/sd-resources.js';
import {p4UpdateSlot,readP4UpdateSlot} from '../web/p4-install.js';
import {deviceQuery} from '../web/device-query.js';

// Exact manifests extracted from the verified official P4 Beta 2 archive.
const fixture=mode=>JSON.parse(readFileSync(new URL(`./fixtures/waveshare-p4-knob-0.14.12-beta2-${mode}.json`,import.meta.url)));
const board='waveshare_p4_knob';

test('official P4 Knob Beta 2 manifests pass for their own slots only',()=>{
  assert.equal(boardProfiles[board].chipFamily,'ESP32-P4');
  validateManifest(fixture('factory'),board,'factory');
  validateManifest(fixture('update'),board,'update');
  validateManifest(fixture('update-app1'),board,'update',1);
  assert.throws(()=>validateManifest(fixture('update-app1'),board,'update',0));
  assert.throws(()=>validateManifest(fixture('update'),board,'update',1));
  assert.throws(()=>validateManifest(fixture('factory'),board,'factory',1),/application slot/);
  assert.throws(()=>validateManifest(fixture('factory'),'waveshare_185b','factory'));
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

test('the layout exception does not permit mutations or multiline serial commands',async()=>{
  const link={async write(){throw new Error('must not write');}};
  for(const command of ['install erase','install layout now','install layout\nreset',' install layout'])
    await assert.rejects(deviceQuery(link,command,()=>true),/read-only/);
});
