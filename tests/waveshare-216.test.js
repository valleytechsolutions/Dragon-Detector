import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles,connectedProfile,validateManifest} from '../web/board-profiles.js';
import {parseBadgeInfo,hasWifiClock} from '../web/firmware-compat.js';
import {hasFullLab,hasFullRecon,hasSessionTools} from '../web/lab-capabilities.js';
import {hasBleTools} from '../web/ble-tools.js';
import {hasWebAudio} from '../web/audio-transfer.js';
import {hasSd,hasGpsAndSd,resourceSetup} from '../web/sd-resources.js';
import {encodeBadge} from '../web/badge-codec.js';
import {badgeTransform,fitBadgeZoom,badgeTextLayout} from '../web/badge-editor.js';
const board='waveshare_216',profile=boardProfiles[board];
const fixture=JSON.parse(readFileSync(new URL('./fixtures/waveshare-216-0.14.16-manifests.json',import.meta.url),'utf8'));

test('2.16 identity is distinct from other 480-pixel and non-C boards',()=>{
  assert.equal(connectedProfile(parseBadgeInfo(`BADGE_INFO 0.14.16 480 READY ${profile.firmwareName}`)),board);
  for(const version of ['0.14.13','0.14.15','0.15.0'])
    assert.equal(parseBadgeInfo(`BADGE_INFO ${version} 480 READY ${profile.firmwareName}`),null);
  for(const [size,state] of [[466,'READY'],[480,'LITE'],[480,'NO_STORAGE']])
    assert.equal(parseBadgeInfo(`BADGE_INFO 0.14.16 ${size} ${state} ${profile.firmwareName}`),null);
  assert.equal(parseBadgeInfo('BADGE_INFO 0.14.16 480 READY Waveshare ESP32-S3-Touch-AMOLED-1.75'),null);
  assert.equal(connectedProfile(parseBadgeInfo('BADGE_INFO 0.13.20 480 READY Elecrow CrowPanel 2.1 Rotary')),'elecrow_21');
});

test('2.16 installer enforces experimental metadata, exact layout and safe update parts',()=>{
  for(const mode of ['factory','update']){
    assert.equal(validateManifest(fixture[mode],board,mode),fixture[mode]);
    for(const patch of [{version:'0.14.15'},{release_channel:undefined},{release_channel:'beta'},
                        {hardware_validation:'verified'},{name:`Dragon Detector — ${boardProfiles.elecrow_21.firmwareName} (${mode})`}])
      assert.throws(()=>validateManifest({...fixture[mode],...patch},board,mode));
    assert.throws(()=>validateManifest(fixture[mode],'elecrow_21',mode));
    assert.throws(()=>validateManifest(fixture[mode],'waveshare_175',mode));
  }
  assert.equal(fixture.factory.builds[0].parts.at(-1).offset,0x810000);
  assert.ok(!fixture.update.builds[0].parts.some(part=>part.path==='littlefs.bin'));
  const destructive=structuredClone(fixture.update);
  destructive.builds[0].parts.push({path:'littlefs.bin',offset:0x810000});
  assert.throws(()=>validateManifest(destructive,board,'update'));
});

test('2.16 full application gates begin at its reviewed release and SD is optional',()=>{
  for(const gate of [hasFullLab,hasFullRecon,hasSessionTools,hasBleTools,hasWebAudio,hasWifiClock]){
    assert.equal(gate(board,'0.14.16'),true);
    assert.equal(gate(board,'0.14.15'),false);
  }
  assert.equal(hasSd(board),true);
  assert.equal(hasGpsAndSd(board),false);
  assert.equal(resourceSetup(board,fixture.factory).required,false);
});

test('square badges retain corners, full-width captions and complete fitted images',()=>{
  assert.equal(profile.shape,'square');
  for(const turns of [0,1,2,3]){
    const fit=badgeTransform(1000,600,480,{zoom:fitBadgeZoom(1000,600,480,turns,480,false),turns});
    const [w,h]=turns%2?[600,1000]:[1000,600];
    assert.ok(w*fit.scale<=480+1e-8&&h*fit.scale<=480+1e-8);
  }
  assert.equal(fitBadgeZoom(480,480,480,0,480,false),1);
  assert.ok(fitBadgeZoom(480,480,480)<1,'round profiles keep their existing default');
  for(const caption of badgeTextLayout('CORNER TO CORNER',480,{yPercent:90,round:false}))
    assert.equal(caption.maxWidth,432);
  const rgba=new Uint8ClampedArray(480*480*4);rgba.set([255,0,0,255]);rgba.set([0,255,0,255],rgba.length-4);
  const data=encodeBadge(rgba,480);
  assert.equal(data.length,8+480*480*2);
  assert.deepEqual([...data.slice(8,10)],[248,0]);
  assert.deepEqual([...data.slice(-2)],[7,224]);
});
