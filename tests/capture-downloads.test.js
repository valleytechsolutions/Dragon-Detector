import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {parseCaptureList,connectCaptureDevice,listCaptures,downloadCapture} from '../web/capture-downloads.js';
import {boardProfiles} from '../web/board-profiles.js';
import {crc32} from '../web/ble-lab.js';

test('capture connection recognizes full profiles without reading radar preferences',async()=>{
  for(const [id,profile] of Object.entries(boardProfiles)){
    const writes=[];
    const link={async write(c){writes.push(c);},async wait(){return `BADGE_INFO 0.14.16 ${profile.size} ${profile.lite?'LITE':'READY'} ${profile.firmwareName}`;}};
    if(profile.lite)await assert.rejects(connectCaptureDevice(link),/does not provide/);
    else assert.equal((await connectCaptureDevice(link)).profile,id);
    assert.deepEqual(writes,['badge info']);
  }
  const unknown={async write(){},async wait(){return 'BADGE_INFO 0.14.14 360 READY Unrecognized board';}};
  await assert.rejects(connectCaptureDevice(unknown),/does not provide/);
});

test('capture list accepts generated names, bounds downloads and rejects ambiguous records',()=>{
  assert.deepEqual(parseCaptureList(['RECON_OK']),[]);
  assert.deepEqual(parseCaptureList(['RECON_SAVED wifi-1234abcd.pcap 123','RECON_SAVED wigle-1234abcd-0000.csv 0','RECON_SAVED ble-1234abcd.csv 67108865','RECON_OK']),[
    {name:'wifi-1234abcd.pcap',bytes:123,downloadable:true},{name:'wigle-1234abcd-0000.csv',bytes:0,downloadable:false},{name:'ble-1234abcd.csv',bytes:67108865,downloadable:false}
  ]);
  for(const rows of [
    ['RECON_SAVED ../profiles/key 1'],['RECON_SAVED wifi-1234abcd.pcap -1'],['RECON_SAVED wifi-1234abcd.pcap 9007199254740992'],
    ['RECON_SAVED wifi-1234abcd.pcap 1','RECON_SAVED wifi-1234abcd.pcap 1'],['RECON_ERROR busy'],
    Array.from({length:33},(_,i)=>`RECON_SAVED ble-${i.toString(16).padStart(8,'0')}.csv 10`)
  ])assert.throws(()=>parseCaptureList(rows));
});

test('listing and downloading issue only the read-only capture commands',async()=>{
  const writes=[],listeners=new Set(),data=Uint8Array.of(1,2,3),name='wifi-1234abcd.pcap';let off=0;
  const emit=line=>listeners.forEach(fn=>fn(line));
  const link={lines:[],onLine(fn){listeners.add(fn);return()=>{listeners.delete(fn);++off;};},async wait(){return 'RECON_OK';},async write(command){
    writes.push(command);
    if(command==='recon files'){emit(`RECON_SAVED ${name} 3`);emit('RECON_OK');}
    else if(command===`recon get ${name}`){emit('RECON_FILE 3');emit('RECON_DATA 0 010203');emit(`RECON_END 3 ${crc32(data).toString(16).padStart(8,'0')}`);}
    else throw new Error('Unexpected command');
  }};
  const files=await listCaptures(link);assert.deepEqual(await downloadCapture(link,files[0]),data);
  assert.deepEqual(writes,['recon files',`recon get ${name}`]);assert.equal(off,2);assert.equal(listeners.size,0);
  await assert.rejects(downloadCapture(link,{name,bytes:4}),/file changed/);
  const before=writes.length;
  for(const bytes of [0,-1,67108865,NaN])await assert.rejects(downloadCapture(link,{name,bytes}));
  await assert.rejects(downloadCapture(link,{name:'../wifi-1234abcd.pcap',bytes:3}));
  assert.equal(writes.length,before);
});

test('capture downloads have a reachable page and leave the recording controls on the device',()=>{
  const home=readFileSync(new URL('../web/index.html',import.meta.url),'utf8');
  const page=readFileSync(new URL('../web/captures.html',import.meta.url),'utf8');
  assert.match(home,/href="captures.html">Radio captures/);
  for(const id of ['capture-connect','capture-refresh','capture-disconnect','capture-files','capture-progress'])assert.ok(page.includes(`id="${id}"`));
  const script=readFileSync(new URL('../web/capture-page.js',import.meta.url),'utf8');
  assert.doesNotMatch(script,/recon remove|capture discard|tool start|innerHTML/);
});
