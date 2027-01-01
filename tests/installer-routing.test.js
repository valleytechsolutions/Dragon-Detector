import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles} from '../web/board-profiles.js';
import {requestedInstallBoard,installerDestination,startupInstallBoard} from '../web/installer-routing.js';

test('companion links select one known hardware identity only',()=>{
  for(const id of Object.keys(boardProfiles))assert.equal(requestedInstallBoard(`?board=${id}`,boardProfiles),id);
  for(const search of ['', '?board=', '?board=unknown', '?board=__proto__', '?board=constructor',
    '?board=stopwatch&board=waveshare_p4_knob', '?board=https://example.test', '?board=../stopwatch',
    '?board=stopwatch%0Aerase'])assert.equal(requestedInstallBoard(search,boardProfiles),null);
});

test('the P4 installs on this page with its hardware checks, Mosaico keeps its dedicated installer',()=>{
  assert.equal(installerDestination('esp_mosaico'),'mosaico.html');
  for(const id of ['waveshare_p4_knob','chain_captain','waveshare_c5_169','waveshare_206','guition_185_beta','stopwatch','https://example.test'])assert.equal(installerDestination(id),null);
  const source=readFileSync(new URL('../web/installer-routing.js',import.meta.url),'utf8');
  assert.doesNotMatch(source,/https?:/,'No board is sent to another site');
  const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
  const route=app.indexOf('const destination=installerDestination(next)');
  assert.ok(route>0&&route<app.indexOf('board = next'));
  assert.match(app,/const initialBoard=startupInstallBoard\(location,boardProfiles\)/);
  assert.match(app,/if\(initialBoard\)void chooseBoard\(initialBoard\)/);
});

test('a linked board opens a separate installer only from the install section',()=>{
  for(const hash of ['','#install'])for(const id of Object.keys(boardProfiles))
    assert.equal(startupInstallBoard({search:`?board=${id}`,hash},boardProfiles),id);
  for(const hash of ['#studio','#theme-studio','#clock-sync-panel','#radio-tools','#buy-hardware']){
    assert.equal(startupInstallBoard({search:'?board=esp_mosaico',hash},boardProfiles),null);
    for(const id of ['stopwatch','waveshare_p4_knob','chain_captain','waveshare_c5_169','guition_185_beta'])assert.equal(startupInstallBoard({search:`?board=${id}`,hash},boardProfiles),id);
  }
  assert.equal(startupInstallBoard({search:'?board=__proto__',hash:''},boardProfiles),null);
});
