import test from 'node:test';
import assert from 'node:assert/strict';
import {firmwareBase} from '../web/release-source.js';
import {boardProfiles,validateManifest} from '../web/board-profiles.js';
import {encodeBadge} from '../web/badge-codec.js';
const official='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
const fetchCatalog=(board,version)=>async()=>({ok:true,json:async()=>({tag:`v${version}`,boards:[{id:board,version,path:`firmware/v${version}/${board}`}]})});
test('rectangular updates stay selected until a newer official board release is available',async()=>{
  for(const board of ['waveshare_206','waveshare_c5_169']){
    for(const version of ['0.14.12','0.14.13'])assert.equal(await firmwareBase(board,{fetchImpl:fetchCatalog(board,version)}),`firmware/${board}/`);
    assert.equal(await firmwareBase(board,{fetchImpl:fetchCatalog(board,'0.14.14')}),`${official}firmware/v0.14.14/${board}/`);
    assert.equal(await firmwareBase(board,{fetchImpl:async()=>({ok:false})}),`firmware/${board}/`);
  }
});
test('C5 manifests reject S3 binaries and preserve the existing storage offsets',()=>{
  const p=boardProfiles.waveshare_c5_169;
  const m={name:`Dragon Detector — ${p.firmwareName} (update)`,version:'0.14.13',new_install_prompt_erase:true,new_install_improv_wait_time:0,builds:[{chipFamily:'ESP32-C5',parts:[{path:'bootloader.bin',offset:0x2000},{path:'partitions.bin',offset:0x8000},{path:'boot_app0.bin',offset:0xe000},{path:'firmware.bin',offset:0x10000}]}]};
  assert.equal(validateManifest(m,'waveshare_c5_169','update'),m);
  const wrongOffset=structuredClone(m);wrongOffset.builds[0].parts[0].offset=0;assert.throws(()=>validateManifest(wrongOffset,'waveshare_c5_169','update'));
  m.builds[0].chipFamily='ESP32-S3';assert.throws(()=>validateManifest(m,'waveshare_c5_169','update'),/exact board/);
  assert.equal(p.filesystemOffset,0xc10000);assert.equal(p.width,240);assert.equal(p.height,280);
});


test('C5 retains Wi-Fi clock recovery, BLE tools and full application capabilities',async()=>{
  const {hasWifiClock}=await import('../web/firmware-compat.js');
  const {hasBleTools}=await import('../web/ble-tools.js');
  const {hasFullLab,hasFullRecon}=await import('../web/lab-capabilities.js');
  for(const capability of [hasWifiClock,hasBleTools,hasFullLab,hasFullRecon])assert.equal(capability('waveshare_c5_169','0.14.13'),true);
});

test('both rectangular badge uploads include the entire native panel',()=>{
  for(const [width,height] of [[240,280],[410,502]]){
    const rgba=new Uint8Array(width*height*4);rgba.set([255,0,0,255],rgba.length-4);
    const bytes=encodeBadge(rgba,width,height);
    assert.equal(bytes.length,8+width*height*2);
    assert.equal(bytes[4]|bytes[5]<<8,width);assert.equal(bytes[6]|bytes[7]<<8,height);
    assert.deepEqual(Array.from(bytes.slice(-2)),[0xf8,0]);
  }
  assert.throws(()=>encodeBadge(new Uint8Array(240*240*4),240,280));
});
