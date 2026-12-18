import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles} from '../web/board-profiles.js';
import {requestedInstallBoard,installerDestination} from '../web/installer-routing.js';

test('companion links select one known hardware identity only',()=>{
  for(const id of Object.keys(boardProfiles))assert.equal(requestedInstallBoard(`?board=${id}`,boardProfiles),id);
  for(const search of ['', '?board=', '?board=unknown', '?board=__proto__', '?board=constructor',
    '?board=stopwatch&board=waveshare_p4_knob', '?board=https://example.test', '?board=../stopwatch',
    '?board=stopwatch%0Aerase'])assert.equal(requestedInstallBoard(search,boardProfiles),null);
});

test('P4 always uses the primary protected installer, Mosaico keeps its dedicated installer',()=>{
  assert.equal(installerDestination('waveshare_p4_knob'),'https://valleytechsolutions.github.io/Dragon-Detector-Flasher/?board=waveshare_p4_knob');
  assert.equal(installerDestination('esp_mosaico'),'mosaico.html');
  for(const id of ['chain_captain','waveshare_c5_169','waveshare_206','guition_185_beta','stopwatch','https://example.test'])assert.equal(installerDestination(id),null);
  const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
  const route=app.indexOf('const destination=installerDestination(next)');
  assert.ok(route>0&&route<app.indexOf('board = next'));
  assert.match(app,/const initialBoard=requestedInstallBoard\(location\.search,boardProfiles\)/);
  assert.match(app,/if\(initialBoard\)void chooseBoard\(initialBoard\)/);
});
