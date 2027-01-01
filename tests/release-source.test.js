import test from 'node:test';
import assert from 'node:assert/strict';
import {firmwareBase,sitePackageVersion,sitePackages,separatePackages} from '../web/release-source.js';
import {checkRelease} from '../web/install-checks.js';
import {readFileSync} from 'node:fs';

const official='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
const board='waveshare_185b';
const [major,minor,patch]=sitePackageVersion.split('.').map(Number);
const newer=`${major}.${minor}.${patch+1}`,older=`${major}.${minor}.${Math.max(0,patch-1)}`;
const catalogOf=version=>({tag:`v${version}`,boards:[{id:board,version,path:`firmware/v${version}/${board}`}]});
const serve=catalog=>async()=>({ok:true,json:async()=>catalog});

test('the site package version is the firmware version this site publishes',()=>{
  const header=readFileSync(new URL('../firmware/include/dragon_version.h',import.meta.url),'utf8');
  assert.equal(sitePackageVersion,header.match(/#define DRAGON_VERSION "([0-9.]+)"/)[1]);
  const stable=readFileSync(new URL('../tools/build_release.py',import.meta.url),'utf8').match(/^BOARDS=\{(.*)\}$/m)[1];
  const ids=[...stable.matchAll(/'([a-z0-9_]+)':\('/g)].map(m=>m[1]).filter(id=>!id.endsWith('_beta'));
  assert.deepEqual([...sitePackages].sort(),ids.sort());
  for(const id of separatePackages)assert.ok(!sitePackages.includes(id),id);
});

test('stable boards follow the official release catalog only when it has a newer matching build',async()=>{
  const requests=[];
  const path=`firmware/v${newer}/${board}`;
  const base=await firmwareBase(board,{fetchImpl:async(url,options)=>{
    requests.push([url,options.cache]);
    return {ok:true,json:async()=>catalogOf(newer)};
  }});
  assert.equal(base,`${official}${path}/`);
  assert.deepEqual(requests,[[`${official}catalog.json`,'no-cache']]);
  const fixture=JSON.parse(readFileSync(new URL('./fixtures/waveshare-185b-0.14.1-manifests.json',import.meta.url)));
  const manifest=structuredClone(fixture.update);manifest.version=newer;
  const fetched=[];
  await checkRelease(board,'update',{base,fetchImpl:async(url,options)=>{
    fetched.push([url,options.method||'GET']);
    return url.endsWith('.json')?{ok:true,json:async()=>manifest}:{ok:true,headers:new Headers({'content-length':'4096','content-type':'application/octet-stream'})};
  }});
  assert.deepEqual(fetched[0],[`${base}update.json`,'GET']);
  assert.ok(fetched.some(([url,method])=>url===`${base}firmware.bin`&&method==='HEAD'));
});

test("this site's own stable package serves while the catalog is not newer, unavailable or malformed",async()=>{
  for(const version of [sitePackageVersion,older])assert.equal(await firmwareBase(board,{fetchImpl:serve(catalogOf(version))}),`firmware/${board}/`,version);
  assert.equal(await firmwareBase(board,{fetchImpl:async()=>({ok:false})}),`firmware/${board}/`);
  assert.equal(await firmwareBase(board,{fetchImpl:async()=>{throw new TypeError('offline');}}),`firmware/${board}/`);
  // A malformed or foreign catalog can never select remote firmware.
  for(const catalog of [{tag:`v${newer}`,boards:[{id:board,version:newer,path:'firmware/other'}]},
    {tag:`../${newer}`,boards:[{id:board,version:newer,path:`firmware/../${newer}/${board}`}]},{tag:42,boards:[]},null,
    {tag:`v${newer}`,boards:[{id:'spotpear',version:newer,path:`firmware/v${newer}/spotpear`}]}]){
    assert.equal(await firmwareBase(board,{fetchImpl:serve(catalog)}),`firmware/${board}/`,JSON.stringify(catalog));
  }
  // A cancelled lookup stays cancelled instead of silently choosing a package.
  const controller=new AbortController();controller.abort();
  await assert.rejects(firmwareBase(board,{signal:controller.signal,fetchImpl:async()=>{throw new DOMException('aborted','AbortError');}}),/aborted/);
});

test('separate beta packages stay local and never consult the catalog; unknown boards need a matching build',async()=>{
  for(const id of separatePackages)assert.equal(await firmwareBase(id,{fetchImpl:()=>{throw new Error('catalog');}}),`firmware/${id}/`);
  await assert.rejects(firmwareBase('not_a_board',{fetchImpl:serve(catalogOf(newer))}),/matching build/);
  await assert.rejects(firmwareBase('not_a_board',{fetchImpl:async()=>({ok:false})}),/catalog is unavailable/);
});
