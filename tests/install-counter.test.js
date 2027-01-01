import test from 'node:test';
import assert from 'node:assert/strict';
import {randomUUID} from 'node:crypto';
import {DatabaseSync} from 'node:sqlite';
import worker,{InstallCounter} from '../services/install-counter/worker.js';
import {createInstallCounter,isProductionOrigin} from '../web/install-counter.js';

const origin='https://valleytechsolutions.github.io';
// The daily limits stated in docs/INSTALL-COUNTER.md.
const SENDER_DAILY_LIMIT=10,TOTAL_DAILY_LIMIT=1000;
function fixture(previous){
  const db=new DatabaseSync(':memory:');
  if(previous){
    db.exec('CREATE TABLE installs (id INTEGER PRIMARY KEY CHECK(id=1), count INTEGER NOT NULL); CREATE TABLE install_events (id TEXT PRIMARY KEY, created_at INTEGER NOT NULL)');
    db.prepare('INSERT INTO installs (id,count) VALUES (1,?)').run(previous.count);
    db.prepare('INSERT INTO install_events (id,created_at) VALUES (?,?)').run(previous.id,Date.now());
  }
  // Like Cloudflare's SqlStorageCursor: one() and toArray().
  const ctx={storage:{sql:{exec(query,...args){const rows=db.prepare(query).all(...args);return {one:()=>rows[0],toArray:()=>rows};}}}};
  let counter=new InstallCounter(ctx);
  return {db,env:{INSTALLS:{idFromName:x=>x,get:()=>counter}},restart(){counter=new InstallCounter(ctx);}};
}
// Each request comes from its own IPv6 /64 unless a test names the sender's address.
let senders=0;
const req=(method='GET',id=randomUUID(),site=origin,path='/installs',ip=`2001:db8:${(++senders).toString(16)}::1`,extra={})=>new Request('https://counter'+path,{method,headers:{Origin:site,'Content-Type':'application/json','CF-Connecting-IP':ip,...extra},...(method==='POST'?{body:JSON.stringify({id})}:{})});
const count=async(f,path='/installs')=>(await (await worker.fetch(req('GET',undefined,origin,path),f.env)).json()).count;
test('requested 2156 baseline persists independently of historical visit storage',async()=>{
  const f=fixture();try{
    f.db.exec('CREATE TABLE visits (count INTEGER); INSERT INTO visits VALUES (9876)');
    assert.equal(await count(f),2156);f.restart();assert.equal(await count(f),2156);
    assert.equal(f.db.prepare('SELECT count FROM installs').get().count,0);
    assert.equal((await worker.fetch(req('POST',randomUUID(),origin,'/visits'),f.env)).status,404);
    assert.equal(f.db.prepare('SELECT count FROM visits').get().count,9876);
  }finally{f.db.close();}
});

test('adding the baseline preserves existing completions and retry IDs across restarts',async()=>{
  const id=randomUUID(),f=fixture({count:7,id});try{
    assert.deepEqual(await (await worker.fetch(req(),f.env)).json(),{count:2163,baseline:2156,recorded:7,since:'2026-10-26'});
    await worker.fetch(req('POST',id),f.env);assert.equal(await count(f),2163);
    await worker.fetch(req('POST'),f.env);assert.equal(await count(f),2164);
    f.restart();f.restart();assert.equal(await count(f),2164);
    assert.equal(f.db.prepare('SELECT count FROM installs').get().count,8);
    assert.equal(f.db.prepare('SELECT COUNT(*) AS n FROM install_baseline').get().n,1);
  }finally{f.db.close();}
});
test('both production origins can record installs; previews and unrelated origins cannot',async()=>{
  const f=fixture();try{
    for(const site of [origin,'https://valleytech-dragon-detector.pages.dev']){
      assert.equal(isProductionOrigin(site),true);assert.equal((await worker.fetch(req('POST',randomUUID(),site),f.env)).status,200);
    }
    for(const site of ['https://preview.valleytech-dragon-detector.pages.dev','https://valleytech-dragon-detector.pages.dev.evil.test','http://localhost:8149','']){
      assert.equal(isProductionOrigin(site),false);assert.equal((await worker.fetch(req('POST',randomUUID(),site),f.env)).status,403);
    }
    assert.equal(await count(f),2158);
  }finally{f.db.close();}
});
test('atomic increments and retry deduplication survive object reconstruction',async()=>{
  const f=fixture();try{
    const ids=Array.from({length:40},randomUUID);
    await Promise.all(ids.flatMap(id=>[worker.fetch(req('POST',id),f.env),worker.fetch(req('POST',id),f.env)]));
    assert.equal(await count(f),2196);f.restart();await worker.fetch(req('POST',ids[0].toUpperCase()),f.env);assert.equal(await count(f),2196);
    f.db.prepare('UPDATE install_events SET created_at=0').run();await worker.fetch(req('POST'),f.env);
    assert.equal(await count(f),2197);assert.equal(f.db.prepare('SELECT count(*) AS n FROM install_events').get().n,1);
  }finally{f.db.close();}
});
test('bad routes, methods, IDs and bounded request bodies cannot increment',async()=>{
  const f=fixture();try{
    for(const [path,method,status] of [['/else','POST',404],['/installs','DELETE',405],['/installs','OPTIONS',204]])assert.equal((await worker.fetch(req(method,undefined,origin,path),f.env)).status,status);
    for(const body of ['{}','null','oops',JSON.stringify({id:'not-an-id'}),'x'.repeat(129)]){
      const r=await worker.fetch(new Request('https://counter/installs',{method:'POST',headers:{Origin:origin},body}),f.env);assert.ok([400,413].includes(r.status));
    }
    const r=await worker.fetch(req('OPTIONS'),f.env);assert.equal(r.headers.get('Access-Control-Allow-Headers'),'Content-Type');assert.equal(await count(f),2156);
  }finally{f.db.close();}
});
test('page loads only read, success reports only from production, totals format correctly',async()=>{
  for(const production of [true,false]){
    const el={textContent:'',closest:()=>null},methods=[];
    const counter=createInstallCounter(el,{production,fetcher:async(_url,options)=>{methods.push(options.method);return Response.json({count:1234});}});
    await counter.refresh();assert.deepEqual(methods,['GET']);assert.equal(el.textContent,'1,234');
    await counter.recordInstall();assert.deepEqual(methods,production?['GET','POST']:['GET']);
  }
});
test('a lost POST response retries the same ID and never double counts',async()=>{
  const f=fixture();try{
    let attempts=0;const bodies=[],el={textContent:'',closest:()=>null};
    const counter=createInstallCounter(el,{production:true,fetcher:async(url,options)=>{
      bodies.push(options.body);const r=await worker.fetch(new Request(url,{...options,headers:{...options.headers,Origin:origin}}),f.env);
      if(++attempts===1)throw new Error('response lost');return r;
    }});
    await counter.recordInstall();assert.equal(attempts,2);assert.equal(bodies[0],bodies[1]);assert.equal(await count(f),2157);assert.equal(el.textContent,'2,157');
  }finally{f.db.close();}
});
test('slow GET cannot replace a newer success count; counter outages never escape to USB flow',async()=>{
  let resolveGet;const el={textContent:'',closest:()=>null};
  const counter=createInstallCounter(el,{production:true,fetcher:async(_url,o)=>o.method==='GET'?new Promise(resolve=>resolveGet=resolve):Response.json({count:2})});
  const reading=counter.refresh();await counter.recordInstall();resolveGet(Response.json({count:1}));await reading;assert.equal(el.textContent,'2');
  for(const fetcher of [async()=>{throw new Error('offline')},async()=>Response.json({count:-1}),async()=>Response.json({count:'9000'}),async()=>new Response('',{status:503})]){
    const element={textContent:'',closest:()=>null};const c=createInstallCounter(element,{production:true,fetcher});await c.refresh();await c.recordInstall();assert.equal(element.textContent,'—');
  }
});
test('pruning expired retry IDs uses the created_at index instead of scanning the table',async()=>{
  const f=fixture({count:3,id:randomUUID()});try{
    await worker.fetch(req('POST'),f.env);
    const plan=f.db.prepare('EXPLAIN QUERY PLAN DELETE FROM install_events WHERE created_at < ?').all(0).map(row=>row.detail).join(' ');
    assert.match(plan,/USING (COVERING )?INDEX install_events_created/);assert.doesNotMatch(plan,/^SCAN install_events$/);
  }finally{f.db.close();}
});
test('one sender adds at most the daily limit; forged sender headers and IPv6 address rotation do not help',async()=>{
  const f=fixture();try{
    const post=(ip,extra)=>worker.fetch(req('POST',randomUUID(),origin,'/installs',ip,extra),f.env).then(r=>r.status);
    const statuses=[];
    for(let i=0;i<SENDER_DAILY_LIMIT+3;i++)statuses.push(await post('203.0.113.9',{'X-Install-Sender':'spoof-'+i}));
    assert.deepEqual(statuses,[...Array(SENDER_DAILY_LIMIT).fill(200),429,429,429]);
    // Every address of one IPv6 /64 is one sender, however it is written; the next /64 is another.
    const block=Array.from({length:SENDER_DAILY_LIMIT},(_,i)=>i%2?`2001:DB8:0:7::${(i+1).toString(16)}`:`2001:db8:0:7:${i+1}:ffff:1:2`);
    for(const ip of block)assert.equal(await post(ip),200);
    assert.equal(await post('2001:db8::7:abcd:0:0:1'),429);assert.equal(await post('2001:db8:0:8::1'),200);
    assert.equal(await post('198.51.100.9'),200);
    assert.equal(await count(f),2156+2*SENDER_DAILY_LIMIT+2);
  }finally{f.db.close();}
});
test('a counted retry is still answered at the limit, and the daily total is capped for all senders',async()=>{
  const f=fixture();try{
    const ids=Array.from({length:SENDER_DAILY_LIMIT},randomUUID);
    for(const id of ids)await worker.fetch(req('POST',id,origin,'/installs','198.51.100.4'),f.env);
    const retry=await worker.fetch(req('POST',ids[0],origin,'/installs','198.51.100.4'),f.env);
    assert.equal(retry.status,200);assert.equal((await retry.json()).count,2156+SENDER_DAILY_LIMIT);
    f.db.prepare("UPDATE install_limits SET count=? WHERE sender='*'").run(TOTAL_DAILY_LIMIT);
    const late=await worker.fetch(req('POST'),f.env);assert.equal(late.status,429);assert.equal(await count(f),2156+SENDER_DAILY_LIMIT);
  }finally{f.db.close();}
});
test('limits keep only a salted hash for the current day, never the address',async()=>{
  const f=fixture();try{
    await worker.fetch(req('POST',randomUUID(),origin,'/installs','192.0.2.55'),f.env);
    const rows=f.db.prepare('SELECT day,sender FROM install_limits').all();
    assert.equal(rows.length,2);assert.ok(rows.every(row=>row.sender==='*'||/^[0-9a-f]{32}$/.test(row.sender)));
    assert.doesNotMatch(JSON.stringify([rows,f.db.prepare('SELECT * FROM install_salt').all(),f.db.prepare('SELECT * FROM install_events').all()]),/192\.0\.2\.55/);
    f.db.prepare('UPDATE install_limits SET day=day-1').run();f.db.prepare('UPDATE install_salt SET day=day-1').run();
    await worker.fetch(req('POST'),f.env);
    const today=Math.floor(Date.now()/86400000);
    assert.ok(f.db.prepare('SELECT day FROM install_limits UNION ALL SELECT day FROM install_salt').all().every(row=>row.day===today));
  }finally{f.db.close();}
});
