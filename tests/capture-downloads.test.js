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
    Array(3).fill('RECON_SAVED wifi-1234abcd.pcap 1'),['RECON_ERROR busy'],
    Array.from({length:33},(_,i)=>`RECON_SAVED ble-${i.toString(16).padStart(8,'0')}.csv 10`)
  ])assert.throws(()=>parseCaptureList(rows));
});

// R6: the board lists every .csv/.pcap in its capture folders, so one foreign file must not hide the rest.
test('capture list skips files the detector did not make and keeps its own captures downloadable',()=>{
  const own=['RECON_SAVED wifi-1234abcd-0000.pcap 4096','RECON_SAVED wigle-1234abcd-0001.csv 812'];
  for(const foreign of ['notes.csv','._wifi-1234abcd-0000.pcap','WIFI-1234ABCD.pcap','my notes.csv','wifi-1234abcd-0000 (1).pcap','wigle-1234abcd-0000.csv.bak.csv','field-survey-export-from-another-tool-2026-12-3'])
    assert.deepEqual(parseCaptureList([own[0],`RECON_SAVED ${foreign} 12`,own[1],'RECON_OK']),[
      {name:'wifi-1234abcd-0000.pcap',bytes:4096,downloadable:true},{name:'wigle-1234abcd-0001.csv',bytes:812,downloadable:true}
    ]);
  assert.deepEqual(parseCaptureList(['RECON_SAVED notes.csv 12','RECON_OK']),[]);
  // Foreign files still count toward the board's 32-entry listing.
  assert.throws(()=>parseCaptureList([...Array.from({length:32},(_,i)=>`RECON_SAVED notes-${i}.csv 1`),own[0]]),/Invalid saved-file list/);
  // A path or a malformed size is still a broken response, not a foreign file.
  for(const row of ['RECON_SAVED ../captures/notes.csv 1','RECON_SAVED captures\\notes.csv 1','RECON_SAVED notes.csv -1','RECON_SAVED notes.csv 9007199254740992'])
    assert.throws(()=>parseCaptureList([own[0],row]));
});

// R6: a name copied into the other folder is listed twice (/wardrive first, then /captures). The board
// serves wigle- names from /wardrive and the rest from /captures, so keep that copy instead of failing the list.
test('a capture name in both folders keeps the copy the board downloads',()=>{
  assert.deepEqual(parseCaptureList(['RECON_SAVED wigle-1234abcd-0000.csv 812','RECON_SAVED ble-1234abcd.csv 5','RECON_SAVED wigle-1234abcd-0000.csv 900','RECON_SAVED ble-1234abcd.csv 70','RECON_OK']),[
    {name:'wigle-1234abcd-0000.csv',bytes:812,downloadable:true},{name:'ble-1234abcd.csv',bytes:70,downloadable:true}
  ]);
  assert.deepEqual(parseCaptureList(['RECON_SAVED wifi-1234abcd-0000.pcap 0','RECON_SAVED wifi-1234abcd-0000.pcap 4096']),[{name:'wifi-1234abcd-0000.pcap',bytes:4096,downloadable:true}]);
  // Two folders allow two copies at most.
  assert.throws(()=>parseCaptureList(Array(3).fill('RECON_SAVED wigle-1234abcd-0000.csv 812')),/Invalid saved-file list/);
});

// M27: captures live on the SD card or the recon partition where a board has one, not in the badge storage.
test('capture connection accepts a full board whose badge storage did not mount',async()=>{
  const link=line=>({async write(){},async wait(){return line;}});
  assert.deepEqual(await connectCaptureDevice(link('BADGE_INFO 0.14.17 412 NO_STORAGE Seeed SenseCAP Watcher')),{version:'0.14.17',size:412,board:'Seeed SenseCAP Watcher',storage:false,profile:'watcher'});
  assert.equal((await connectCaptureDevice(link('BADGE_INFO 0.14.17 412 READY Seeed SenseCAP Watcher'))).storage,undefined);
  for(const line of ['BADGE_INFO 0.14.17 240 NO_STORAGE Waveshare ESP32-S3-LCD-1.28 Lite','BADGE_INFO 0.14.17 360 NO_STORAGE Unrecognized board','BADGE_INFO 0.9.0 466 NO_STORAGE Waveshare ESP32-S3-Touch-AMOLED-1.75'])
    await assert.rejects(connectCaptureDevice(link(line)),/does not provide/,line);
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

// R5: the page hears at once that a download failed while the board keeps sending the rest of the file.
test('capture download passes the failed-transfer notice to the page',async()=>{
  const listeners=new Set(),emit=line=>listeners.forEach(fn=>fn(line)),waits=[];
  const link={onLine(fn){listeners.add(fn);return()=>listeners.delete(fn);},async write(){emit('RECON_FILE 2');emit('RECON_DATA 1 00');emit('RECON_DATA 1 00');emit('RECON_END 2 00000000');}};
  await assert.rejects(downloadCapture(link,{name:'wifi-1234abcd.pcap',bytes:2},()=>{},{onWait:error=>waits.push(error.message)}),/Capture chunk is missing/);
  assert.deepEqual(waits,['Capture chunk is missing or malformed.']);assert.equal(listeners.size,0);
  const page=readFileSync(new URL('../web/capture-page.js',import.meta.url),'utf8');
  assert.match(page,/downloadCapture\(current,file,[^\n]*onWait:error=>/);
});

test('capture downloads have a reachable page and leave the recording controls on the device',()=>{
  const home=readFileSync(new URL('../web/index.html',import.meta.url),'utf8');
  const page=readFileSync(new URL('../web/captures.html',import.meta.url),'utf8');
  assert.match(home,/href="captures.html">Radio captures/);
  for(const id of ['capture-connect','capture-refresh','capture-disconnect','capture-files','capture-progress'])assert.ok(page.includes(`id="${id}"`));
  const script=readFileSync(new URL('../web/capture-page.js',import.meta.url),'utf8');
  assert.doesNotMatch(script,/recon remove|capture discard|tool start|innerHTML/);
});
