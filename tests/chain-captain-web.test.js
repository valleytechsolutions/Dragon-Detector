import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles,connectedProfile,supportsBadge,validateManifest} from '../web/board-profiles.js';
import {parseBadgeInfo,hasWifiClock} from '../web/firmware-compat.js';
import {firmwareBase} from '../web/release-source.js';
import {hasSd} from '../web/sd-resources.js';

test('Captain identifies exactly and uses its checked local package without a catalog dependency',async()=>{
  assert.equal(connectedProfile(parseBadgeInfo('BADGE_INFO 0.14.13 240 READY M5Stack Chain Captain C160')),'chain_captain');
  assert.equal(connectedProfile({board:'M5Stack Chain Captain C160',size:466}),null);
  assert.equal(await firmwareBase('chain_captain',{fetchImpl:()=>{throw new Error('must not fetch catalog');}}),'firmware/chain_captain/');
  assert.equal(supportsBadge('chain_captain'),true);
  assert.equal(hasWifiClock('chain_captain','0.14.13'),true);
  assert.equal(hasSd('chain_captain'),false);
});

test('Captain installation rejects other board packages and protects its storage layout',()=>{
  const p=boardProfiles.chain_captain;
  for(const mode of ['factory','update']){
    const parts=[['bootloader.bin',0],['partitions.bin',0x8000],['boot_app0.bin',0xe000],['firmware.bin',0x10000]];
    if(mode==='factory')parts.push(['littlefs.bin',0xc10000]);
    const manifest={name:`Dragon Detector — ${p.firmwareName} (${mode})`,version:'0.14.13',new_install_prompt_erase:true,new_install_improv_wait_time:0,release_channel:'development',builds:[{chipFamily:'ESP32-S3',parts:parts.map(([path,offset])=>({path,offset}))}]};
    assert.equal(validateManifest(manifest,'chain_captain',mode),manifest);
    for(const change of [m=>m.version='0.14.12',m=>m.name=m.name.replace('Chain Captain C160','StopWatch C152'),m=>m.builds[0].parts[3].offset=0,m=>m.builds[0].chipFamily='ESP32-C5']){
      const bad=structuredClone(manifest);change(bad);assert.throws(()=>validateManifest(bad,'chain_captain',mode));
    }
    if(mode==='factory'){const bad=structuredClone(manifest);bad.builds[0].parts[4].offset=0x810000;assert.throws(()=>validateManifest(bad,'chain_captain',mode));}
  }
  const published=JSON.parse(readFileSync(new URL('./fixtures/chain-captain-0.14.17-manifests.json',import.meta.url)));
  for(const mode of ['factory','update'])assert.equal(validateManifest(published[mode],'chain_captain',mode),published[mode]);
  const html=readFileSync(new URL('../web/index.html',import.meta.url),'utf8');
  assert.match(html,/data-board="chain_captain"/);
  assert.match(html,/<option value="chain_captain">/);
  assert.match(html,/chain-captain-dev-kit-esp32-s3/);
});

test('Captain badges use the whole square without circular cropping',async()=>{
  const {fitBadgeZoom,badgeTextLayout}=await import('../web/badge-editor.js');
  assert.equal(boardProfiles.chain_captain.shape,'square');
  assert.equal(fitBadgeZoom(500,500,240,0,240,false),1);
  assert.ok(fitBadgeZoom(500,500,240)<1);
  for(const yPercent of [10,50,90])assert.equal(badgeTextLayout('CAPTAIN',240,{yPercent,round:false})[0].maxWidth,216);
});
