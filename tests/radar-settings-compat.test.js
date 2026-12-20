import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {readRadarSettings,saveRadarSettings} from '../web/radar-transfer.js';

function reply(line){return {async write(command){assert.equal(command,'radar status');},async wait(match){assert.ok(match(line));return line;}};}

test('issue 5: full firmware diagnostics and Lite replies preserve preferences',async()=>{
  for(const suffix of ['', ' touches=0 hits=0 selected=0',' touches=4294967295 hits=19 selected=1']){
    assert.deepEqual(await readRadarSettings(reply(`RADAR_SETTINGS theme=50 labels=1 recent=0 pages=1 plotted=8 primary=-1${suffix}`)),{theme:'lockpickingdev',labels:true,recent:false});
  }
  for(const suffix of [' touches=x hits=0 selected=0',' touches=0 hits=0 selected=2',' arbitrary=1']){
    await assert.rejects(readRadarSettings(reply(`RADAR_SETTINGS theme=1 labels=1 recent=0 pages=1 plotted=0 primary=-1${suffix}`)),/Invalid radar settings/);
  }
});

test('every firmware theme ID has a matching browser setting without shifting retired IDs',async()=>{
  const catalog=readFileSync(new URL('../firmware/include/radar_theme_catalog.h',import.meta.url),'utf8');
  const list=/radarThemeCommands\[\]\s*=\s*\{([^}]+)\}/.exec(catalog);
  assert.ok(list);
  const commands=[...list[1].matchAll(/"([^"]*)"/g)].map(m=>m[1]);
  assert.equal(commands.length,51);
  for(const [id,command] of commands.entries()){
    const settings=await readRadarSettings(reply(`RADAR_SETTINGS theme=${id} labels=1 recent=1 pages=1 plotted=0 primary=-1 touches=0 hits=0 selected=0`));
    assert.equal(settings.theme,id===40?null:command,`theme ID ${id}`);
  }
});

test('LockPickingDev preferences are read back after each write',async()=>{
  let theme=1,labels=1,recent=1;const writes=[];
  const link={async write(command){writes.push(command);if(command==='radar theme lockpickingdev')theme=50;if(command==='radar labels off')labels=0;if(command==='radar recent off')recent=0;},async wait(){return `RADAR_SETTINGS theme=${theme} labels=${labels} recent=${recent} pages=1 plotted=0 primary=-1 touches=1 hits=0 selected=0`;}};
  await saveRadarSettings(link,{theme:'lockpickingdev',labels:false,recent:false});
  assert.deepEqual(writes,['radar theme lockpickingdev','radar status','radar labels off','radar status','radar recent off','radar status']);
});
