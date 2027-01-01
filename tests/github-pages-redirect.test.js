import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';
import {boardProfiles} from '../web/board-profiles.js';
import {firmwareBase} from '../web/release-source.js';
import {installerDestination} from '../web/installer-routing.js';

const html=readFileSync(new URL('../hosting/github-pages/index.html',import.meta.url),'utf8');
const script=html.match(/<script>([\s\S]*?)<\/script>/)[1];
const host='https://valleytechsolutions.github.io';
const release='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
const companion='https://valleytech-dragon-detector.pages.dev/';
function forward(input){
  const original=new URL(input),link={};let target;
  runInNewContext(script,{URL,URLSearchParams,location:{pathname:original.pathname,search:original.search,hash:original.hash,replace:value=>target=value},document:{getElementById:()=>link}});
  assert.equal(link.href,target);
  return target;
}
test('installation entry points use the release flasher and retain board selection',()=>{
  for(const path of ['/Dragon-Detector','/Dragon-Detector/','/Dragon-Detector/index.html']){
    for(const hash of ['', '#install', '#clock-sync-panel'])assert.equal(forward(host+path+hash),release);
  }
  assert.equal(forward(host+'/Dragon-Detector/?board=stopwatch#install'),release+'?board=stopwatch');
  // The companion flasher installs the P4 Knob with the same hardware checks.
  assert.equal(forward(host+'/Dragon-Detector/?board=waveshare_p4_knob#install'),companion+'?board=waveshare_p4_knob#install');
});
test('badge, theme, hardware and separate board links stay on the companion site',()=>{
  for(const hash of ['#studio','#theme-studio','#buy-hardware','#esp32-drivers','#locksport']){
    assert.equal(forward(host+'/Dragon-Detector/?board=stopwatch'+hash),companion+'?board=stopwatch'+hash);
  }
  for(const board of ['guition_185_beta','chain_captain','waveshare_c5_169','waveshare_p4_knob','esp_mosaico']){
    assert.equal(forward(host+'/Dragon-Detector/?board='+board),companion+'?board='+board+'#install');
    assert.equal(forward(host+'/Dragon-Detector/?board='+board+'#clock-sync-panel'),companion+'?board='+board+'#clock-sync-panel');
  }
  // The companion flasher has no T5-E1 board button; its beta page is the installer.
  for(const hash of ['','#install'])assert.equal(forward(host+'/Dragon-Detector/?board=t5-e1'+hash),companion+'guides/T5-E1-AMOLED-175.html');
  assert.equal(forward(host+'/Dragon-Detector/?board=t5-e1#studio'),companion+'?board=t5-e1#studio');
});
test('every board link reaches the installer that serves its package',async()=>{
  for(const id of Object.keys(boardProfiles)){
    // A board whose package never depends on the release catalog installs on the companion site.
    let consulted=false;
    const local=await firmwareBase(id,{fetchImpl:async()=>{consulted=true;throw new Error('catalog');}}).then(()=>!consulted,()=>false);
    const destination=installerDestination(id),target=forward(host+'/Dragon-Detector/?board='+id);
    if(destination?.startsWith(release))assert.equal(target,destination,id);
    else if(local||destination)assert.equal(target,companion+'?board='+id+'#install',id);
    else assert.equal(target,release+'?board='+id,id);
  }
});
test('old guide and file paths keep working without allowing an external redirect',()=>{
  assert.equal(forward(host+'/Dragon-Detector/captures.html'),companion+'captures.html');
  assert.equal(forward(host+'/Dragon-Detector/guides/FLASHING.html#recovery'),companion+'guides/FLASHING.html#recovery');
  assert.equal(forward(host+'/Dragon-Detector/firmware/waveshare_p4_knob/factory.json'),companion+'firmware/waveshare_p4_knob/factory.json');
  assert.equal(new URL(forward(host+'/Dragon-Detector//example.com/?redirect=https://example.com')).origin,new URL(companion).origin);
  assert.equal(new URL(forward(host+'/Dragon-Detector/?redirect=https://example.com')).origin,new URL(release).origin);
  assert.ok(html.includes('<noscript><meta http-equiv="refresh" content="0;url='+release+'"></noscript>'));
});

test('legacy Radio tools bookmarks open saved capture downloads and preserve query parameters',()=>{
  for(const path of ['/Dragon-Detector','/Dragon-Detector/','/Dragon-Detector/index.html']){
    for(const hash of ['#radio-tools','#radio%2Dtools']){
      assert.equal(forward(host+path+'?board=waveshare_p4_knob&ref=guide'+hash),companion+'captures.html?board=waveshare_p4_knob&ref=guide');
    }
  }
  assert.equal(forward(host+'/Dragon-Detector/?redirect=https://example.com#radio-tools'),companion+'captures.html?redirect=https://example.com');
  assert.equal(forward(host+'/Dragon-Detector/guides/GUI.html#radio-tools'),companion+'guides/GUI.html#radio-tools');
  assert.equal(forward(host+'/Dragon-Detector/#radio-tools-extra'),companion+'#radio-tools-extra');
  assert.equal(forward(host+'/Dragon-Detector/#%bad'),companion+'#%bad');
});
test('README exposes the release installer and both artwork editors',()=>{
  const readme=readFileSync(new URL('../README.md',import.meta.url),'utf8');
  assert.ok(readme.includes('**[Open the web flasher →]('+release+')**'));
  assert.ok(readme.includes(companion+'#studio'));
  assert.ok(readme.includes(companion+'#theme-studio'));
  assert.ok(!readme.includes('Cloudflare address above remains the primary'));
});
