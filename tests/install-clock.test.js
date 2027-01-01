import test from 'node:test';
import {builtProfiles} from './built-boards.js';
import assert from 'node:assert/strict';
import {syncInstalledClock,finishInstallSession,completeInstallSession} from '../web/install-clock.js';
import {boardProfiles} from '../web/board-profiles.js';
import {clockResultText} from '../web/clock-verification.js';
import {parseBadgeInfo,parseBadgeIdentity} from '../web/firmware-compat.js';
function rig(board='waveshare',{rtc=1,offset=345,valid=1,identity,drift=0,openFails=0,version='0.13.7',state}={}){
  const events=[],writes=[],now=new Date('2026-10-16T20:10:30Z');now.getTimezoneOffset=()=>-offset;
  const epoch=now.getTime()/1000;let openings=0,hardwareReads=0;
  const options={now:()=>now,delay:async()=>{},makeLink:()=>({
    async open(){events.push('open');if(openings++<openFails)throw new Error('USB restarting');},
    async close(){events.push('close');},
    async write(command){writes.push(command);this.command=command;},
    async wait(match){
      const reply=this.command==='badge info'?`BADGE_INFO ${version} ${boardProfiles[board].size} ${state||(boardProfiles[board].lite?(version==='0.13.7'?'RADAR_ONLY':'LITE'):'READY')} ${identity||boardProfiles[board].firmwareName}`:
        this.command.startsWith('time ')?'TIME_OK':this.command.startsWith('clock offset ')?'CLOCK_OK':
        this.command==='clock hardware'?`CLOCK_HARDWARE detected=${['waveshare_216','waveshare_206','waveshare_185b','watcher'].includes(board)?1:0} valid=${['waveshare_216','waveshare_206','waveshare_185b','watcher'].includes(board)?1:0} epoch=${['waveshare_216','waveshare_206','waveshare_185b','watcher'].includes(board)?epoch+hardwareReads++:0}`:
        this.command==='clock status'?`CLOCK_STATUS rtc=${rtc} valid=${valid} epoch=${epoch+drift} offset=${offset}`:'ORIENTATION_STATUS manual=1 degrees=0';
      assert.ok(match(reply),reply);return reply;
    }
  })};
  return {events,writes,options,epoch};
}

test('cancelled and failed installations close USB without any clock or identity commands',async()=>{
  for(const autoClock of [false,true])for(const alreadyClosed of [false,true]){
    const r=rig();const port={async close(){r.events.push('installer-close');if(alreadyClosed)throw new Error('Already closed');}};
    assert.deepEqual(await completeInstallSession(port,'waveshare',{succeeded:false,autoClock},r.options),{cancelled:true});
    assert.deepEqual(r.writes,[]);assert.deepEqual(r.events,['installer-close']);
  }
});

test('successful flash with USB already closed can retry clock handoff',async()=>{
  const r=rig();const port={readable:null,writable:null,async close(){throw new Error('Already closed');}};
  const result=await completeInstallSession(port,'waveshare',{succeeded:true,autoClock:true},r.options);
  assert.equal(result.board,'waveshare');assert.deepEqual(r.events,['open','close']);
});

test('successful flash with locked USB cannot start a competing clock connection',async()=>{
  const r=rig();const port={readable:{},writable:{},async close(){throw new Error('Locked');}};
  await assert.rejects(completeInstallSession(port,'waveshare',{succeeded:true,autoClock:true},r.options),/Locked/);
  assert.deepEqual(r.writes,[]);
});
test('post-install clock verifies each full board, current offset and RTC state',async()=>{
  for(const board of Object.keys(builtProfiles).filter(k=>!boardProfiles[k].lite)){
    for(const offset of [-720,-240,0,330,345,840]){
      const rtc=['waveshare_216','waveshare_206','waveshare_185b','watcher','lilygo_175','stopwatch','xiao_round','waveshare_175','waveshare_175_gps'].includes(board)?1:0;
      const r=rig(board,{offset,rtc,version:board==='waveshare_216'?'0.14.16':board==='waveshare_206'?'0.14.9':board==='waveshare_143c'?'0.14.7':board==='guition_185_beta'?'0.14.2':board==='waveshare_185b'?'0.14.1':board==='watcher'?'0.13.29':board==='elecrow_21'?'0.13.20':'0.13.7'});const result=await syncInstalledClock({},board,r.options);
      assert.equal(result.board,board);assert.equal(result.rtc,!!rtc);assert.equal(result.offset,offset);
      assert.deepEqual(r.writes,['badge info',`time ${r.epoch}`,`clock offset ${offset}`,'clock status','orientation status',...(['waveshare_216','waveshare_206','waveshare_185b','watcher'].includes(board)?['clock hardware','clock hardware']:['waveshare_143c','guition_185_beta','elecrow_21'].includes(board)?['clock hardware']:[])]);
      assert.deepEqual(r.events,['open','close']);
    }
  }
});
test('installer ownership is released before clock connection; opt-out never writes',async()=>{
  const r=rig();await finishInstallSession({async close(){r.events.push('installer-close');}},'waveshare',true,r.options);
  assert.deepEqual(r.events,['installer-close','open','close']);
  for(const [board,enabled] of [['waveshare',false],['waveshare_lite',false]]){
    const r=rig();assert.deepEqual(await finishInstallSession({async close(){r.events.push('installer-close');}},board,enabled,r.options),{skipped:true});
    assert.deepEqual(r.events,['installer-close']);assert.deepEqual(r.writes,[]);
  }
});
test('a locked installer port never reaches the clock writer',async()=>{
  const r=rig();await assert.rejects(finishInstallSession({async close(){throw new Error('Locked');}},'waveshare',true,r.options),/Locked/);
  assert.deepEqual(r.events,[]);assert.deepEqual(r.writes,[]);
});
test('wrong identity is rejected before any clock mutation, with no blind retry',async()=>{
  const r=rig('waveshare',{identity:'M5Stack StopWatch C152'});
  await assert.rejects(syncInstalledClock({},'waveshare',r.options),/identity/);
  assert.deepEqual(r.writes,['badge info']);assert.deepEqual(r.events,['open','close']);
});
// M27: NO_STORAGE means the file system did not mount, not that this is another board. The clock needs no files.
test('a correctly identified board reporting NO_STORAGE gets its clock set and a storage note, not an identity error',async()=>{
  const r=rig('waveshare',{state:'NO_STORAGE'});const result=await syncInstalledClock({},'waveshare',r.options);
  assert.equal(result.board,'waveshare');assert.equal(result.valid,true);assert.equal(result.storage,false);
  assert.deepEqual(r.writes,['badge info',`time ${r.epoch}`,'clock offset 345','clock status','orientation status']);
  assert.match(clockResultText(result),/^Local .* file storage did not mount\. Fresh installation recreates it/);
  const ready=await syncInstalledClock({},'waveshare',rig().options);assert.equal(ready.storage,undefined);assert.doesNotMatch(clockResultText(ready),/storage/);
  const other=rig('waveshare',{state:'NO_STORAGE',identity:'M5Stack StopWatch C152'});
  await assert.rejects(syncInstalledClock({},'waveshare',other.options),/identity/);assert.deepEqual(other.writes,['badge info']);
  // Every other caller keeps the strict parser, which needs READY storage.
  const line=`BADGE_INFO 0.14.17 466 NO_STORAGE ${boardProfiles.waveshare.firmwareName}`;
  assert.equal(parseBadgeInfo(line),null);
  assert.deepEqual(parseBadgeIdentity(line),{version:'0.14.17',size:466,board:boardProfiles.waveshare.firmwareName,storage:false});
  assert.deepEqual(parseBadgeIdentity(line.replace('NO_STORAGE','READY')),parseBadgeInfo(line.replace('NO_STORAGE','READY')));
  // Lite firmware has no badge storage and never reports NO_STORAGE.
  assert.equal(parseBadgeIdentity(`BADGE_INFO 0.14.17 240 NO_STORAGE ${boardProfiles.waveshare_lite.firmwareName}`),null);
});
test('USB restart is retried, but failure is bounded and all links are closed',async()=>{
  let r=rig('waveshare',{openFails:1});await syncInstalledClock({},'waveshare',r.options);
  assert.deepEqual(r.events,['open','close','open','close']);
  r=rig('waveshare',{openFails:9});await assert.rejects(syncInstalledClock({},'waveshare',r.options),/USB restarting/);
  assert.equal(r.events.filter(x=>x==='open').length,3);assert.equal(r.events.filter(x=>x==='close').length,3);
  assert.deepEqual(r.writes,[]);
});
test('stale or invalid readback is never reported as successful setup',async()=>{
  for(const details of [{drift:60},{valid:0}]){
    const r=rig('waveshare',details);await assert.rejects(syncInstalledClock({},'waveshare',r.options),/readback/);
    assert.equal(r.events.filter(x=>x==='close').length,3);
  }
});

test('Lite timing is version gated after exact identity verification',async()=>{
 const old=rig('waveshare_lite');const result=await syncInstalledClock({},'waveshare_lite',old.options);
 assert.equal(result.skipped,true);assert.deepEqual(old.writes,['badge info']);assert.deepEqual(old.events,['open','close']);
 const current=rig('waveshare_lite',{version:'0.13.9',rtc:0});
 const synced=await syncInstalledClock({},'waveshare_lite',current.options);assert.equal(synced.valid,true);assert.equal(synced.rtc,false);
 assert.deepEqual(current.writes,['badge info',`time ${current.epoch}`,'clock offset 345','clock status','orientation status']);
});
