import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';

const source=readFileSync(new URL('../web/navigation.js',import.meta.url),'utf8').replace('export function','function');

function fixture(input,{loading=false,deferMicrotasks=false}={}){
  const location=new URL(input),replaced=[],scrolled=[],events=new Map(),domEvents=new Map(),microtasks=[];
  location.replace=value=>replaced.push(value);
  location.assign=value=>replaced.push(value);
  const detail={tagName:'DETAILS',open:false,parentElement:null};
  const target={parentElement:detail,scrollIntoView:()=>scrolled.push(location.hash)};
  const root={readyState:loading?'loading':'complete',addEventListener:(name,fn)=>domEvents.set(name,fn),
    getElementById:id=>['install','studio','theme-studio','buy-hardware','esp32-drivers'].includes(id)?target:null};
  const window={location,addEventListener:(name,fn)=>events.set(name,fn),history:{state:{},replaceState:(state,title,url)=>{
    const updated=new URL(url,location.href);location.href=updated.href;
  }}};
  const flushMicrotasks=()=>{while(microtasks.length)microtasks.shift()();};
  runInNewContext(source+'\nrevealLocation(root,location);',{URL,root,location,window,queueMicrotask:fn=>microtasks.push(fn)});
  if(!deferMicrotasks)flushMicrotasks();
  return {location,replaced,scrolled,detail,events,domEvents,flushMicrotasks};
}

test('old Radio tools bookmarks open capture downloads on root and nested hosting paths',()=>{
  for(const path of ['/','/index.html','/preview/','/preview/index.html']){
    for(const hash of ['#radio-tools','#radio%2Dtools']){
      const input='https://example.test'+path+'?board=waveshare_175_gps&ref=guide'+hash;
      const actual=fixture(input);
      const expected=new URL('captures.html',input);expected.search='?board=waveshare_175_gps&ref=guide';
      assert.deepEqual(actual.replaced,[expected.href]);assert.deepEqual(actual.scrolled,[]);
    }
  }
});

test('late hash navigation and loading documents use the same capture route',()=>{
  const actual=fixture('https://example.test/?board=stopwatch#install',{loading:true});
  assert.deepEqual(actual.scrolled,[]);actual.domEvents.get('DOMContentLoaded')();
  assert.deepEqual(actual.scrolled,['#install']);
  actual.location.hash='radio-tools';actual.events.get('hashchange')();
  actual.flushMicrotasks();
  assert.deepEqual(actual.replaced,['https://example.test/captures.html?board=stopwatch']);
});

test('capture bookmarks take precedence over synchronous board installer startup',()=>{
  for(const [board,installer] of [
    ['waveshare_p4_knob','https://valleytechsolutions.github.io/Dragon-Detector-Flasher/?board=waveshare_p4_knob'],
    ['esp_mosaico','https://example.test/mosaico.html'],
  ]){
    const actual=fixture(`https://example.test/?board=${board}&ref=guide#radio-tools`,{deferMicrotasks:true});
    assert.deepEqual(actual.replaced,[]);
    // Existing companion startup selects the query-string board after calling
    // revealLocation. Its synchronous redirect must not win over this bookmark.
    actual.location.assign(installer);
    actual.flushMicrotasks();
    assert.deepEqual(actual.replaced,[installer,`https://example.test/captures.html?board=${board}&ref=guide`]);
  }
});

test('existing editor, hardware and detector bookmarks retain their behavior',()=>{
  for(const hash of ['#install','#studio','#theme-studio','#buy-hardware','#esp32-drivers']){
    const actual=fixture('https://example.test/?board=waveshare_206'+hash);
    assert.deepEqual(actual.replaced,[]);assert.deepEqual(actual.scrolled,[hash]);assert.equal(actual.detail.open,true);
  }
  const oldDetector=fixture('https://example.test/?board=stopwatch&ref=store#detector');
  assert.equal(oldDetector.location.href,'https://example.test/?board=stopwatch&ref=store#install');
  assert.deepEqual(oldDetector.replaced,[]);assert.deepEqual(oldDetector.scrolled,['#install']);
  for(const hash of ['#radio-tools-extra','#%bad','']){
    const unknown=fixture('https://example.test/'+hash);assert.deepEqual(unknown.replaced,[]);assert.deepEqual(unknown.scrolled,[]);
  }
});

test('capture route keeps a fixed local destination and guides link directly to it',()=>{
  const actual=fixture('https://example.test/?redirect=https://elsewhere.test/#radio-tools');
  assert.deepEqual(actual.replaced,['https://example.test/captures.html?redirect=https://elsewhere.test/']);
  for(const guide of ['GUI','RADIO-TOOLKIT']){
    const text=readFileSync(new URL(`../docs/${guide}.md`,import.meta.url),'utf8');
    assert.ok(text.includes('https://valleytech-dragon-detector.pages.dev/captures.html'));
    assert.ok(!text.includes('https://valleytech-dragon-detector.pages.dev/#radio-tools'));
  }
});
