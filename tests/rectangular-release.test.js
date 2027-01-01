import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {firmwareBase,sitePackageVersion} from '../web/release-source.js';
import {boardProfiles,validateManifest} from '../web/board-profiles.js';
import {encodeBadge} from '../web/badge-codec.js';
const official='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
const fetchCatalog=(board,version)=>async()=>({ok:true,json:async()=>({tag:`v${version}`,boards:[{id:board,version,path:`firmware/v${version}/${board}`}]})});
// The official release catalog carries the 2.06 but not the C5, whose package is served from this site.
test('C5 uses its local package; the 2.06 uses this site\'s package unless the release catalog is newer',async()=>{
  assert.equal(await firmwareBase('waveshare_c5_169',{fetchImpl:()=>{throw new Error('must not fetch catalog');}}),'firmware/waveshare_c5_169/');
  const [a,b,c]=sitePackageVersion.split('.').map(Number),newer=`${a}.${b}.${c+1}`;
  assert.equal(await firmwareBase('waveshare_206',{fetchImpl:fetchCatalog('waveshare_206',newer)}),`${official}firmware/v${newer}/waveshare_206/`);
  assert.equal(await firmwareBase('waveshare_206',{fetchImpl:fetchCatalog('waveshare_206',sitePackageVersion)}),'firmware/waveshare_206/');
  assert.equal(await firmwareBase('waveshare_206',{fetchImpl:async()=>({ok:false})}),'firmware/waveshare_206/');
});
test('C5 manifests reject S3 binaries and preserve the existing storage offsets',()=>{
  const p=boardProfiles.waveshare_c5_169;
  const m={name:`Dragon Detector — ${p.firmwareName} (update)`,version:'0.14.13',new_install_prompt_erase:true,new_install_improv_wait_time:0,builds:[{chipFamily:'ESP32-C5',parts:[{path:'bootloader.bin',offset:0x2000},{path:'partitions.bin',offset:0x8000},{path:'boot_app0.bin',offset:0xe000},{path:'firmware.bin',offset:0x10000}]}]};
  assert.equal(validateManifest(m,'waveshare_c5_169','update'),m);
  const wrongOffset=structuredClone(m);wrongOffset.builds[0].parts[0].offset=0;assert.throws(()=>validateManifest(wrongOffset,'waveshare_c5_169','update'));
  m.builds[0].chipFamily='ESP32-S3';assert.throws(()=>validateManifest(m,'waveshare_c5_169','update'),/exact board/);
  assert.equal(p.filesystemOffset,0xc10000);assert.equal(p.width,240);assert.equal(p.height,280);
  const published=JSON.parse(readFileSync(new URL('./fixtures/waveshare-c5-169-0.14.17-manifests.json',import.meta.url)));
  for(const mode of ['factory','update'])assert.equal(validateManifest(published[mode],'waveshare_c5_169',mode),published[mode]);
  const old=structuredClone(published.update);old.version='0.14.8';assert.throws(()=>validateManifest(old,'waveshare_c5_169','update'),/0\.14\.9/);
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
