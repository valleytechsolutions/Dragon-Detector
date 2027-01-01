// Install IDs identify one flash attempt, never a visitor or device.
const ORIGINS = new Set(['https://valleytechsolutions.github.io','https://valleytech-dragon-detector.pages.dev']);
const headers = {'Access-Control-Allow-Origin':'*','Vary':'Origin','Cache-Control':'no-store','Content-Type':'application/json'};
const reply = (value,status=200) => Response.json(value,{status,headers});
const DAY=86400000;
// Any client can imitate the browser's POST, so new completions are capped per
// sender and in total for each UTC day. The Origin check is only CSRF hygiene.
// Only InstallCounter and the default handler are exported: Workers read named exports as entrypoints.
const SENDER_DAILY_LIMIT=10,TOTAL_DAILY_LIMIT=1000;
// One sender is an IPv4 address or an IPv6 /64, the block one connection controls.
function senderOf(address=''){
  if(!address.includes(':'))return address;
  const [head,tail]=address.split('::'),a=head?head.split(':'):[],b=tail?tail.split(':'):[];
  const groups=tail===undefined?a:[...a,...Array(Math.max(0,8-a.length-b.length)).fill('0'),...b];
  return groups.slice(0,4).map(x=>(parseInt(x,16)||0).toString(16)).join(':')+'::/64';
}

export class InstallCounter {
  constructor(ctx) {
    this.sql=ctx.storage.sql;
    this.sql.exec('CREATE TABLE IF NOT EXISTS installs (id INTEGER PRIMARY KEY CHECK(id=1), count INTEGER NOT NULL)');
    this.sql.exec('INSERT OR IGNORE INTO installs (id,count) VALUES (1,0)');
    // Owner-requested carry-forward on 2026-10-27. Keep this separate from
    // measured completions; INSERT OR IGNORE preserves it across restarts.
    this.sql.exec('CREATE TABLE IF NOT EXISTS install_baseline (id INTEGER PRIMARY KEY CHECK(id=1), count INTEGER NOT NULL)');
    this.sql.exec('INSERT OR IGNORE INTO install_baseline (id,count) VALUES (1,2156)');
    this.sql.exec('CREATE TABLE IF NOT EXISTS install_events (id TEXT PRIMARY KEY, created_at INTEGER NOT NULL)');
    // Pruning reads only expired rows instead of scanning every retained ID.
    this.sql.exec('CREATE INDEX IF NOT EXISTS install_events_created ON install_events(created_at)');
    this.sql.exec('CREATE TRIGGER IF NOT EXISTS count_install AFTER INSERT ON install_events BEGIN UPDATE installs SET count=count+1 WHERE id=1; END');
    // Today's counted completions per salted sender hash; sender '*' is the day's total.
    this.sql.exec('CREATE TABLE IF NOT EXISTS install_limits (day INTEGER NOT NULL, sender TEXT NOT NULL, count INTEGER NOT NULL, PRIMARY KEY(day,sender))');
    this.sql.exec('CREATE TABLE IF NOT EXISTS install_salt (day INTEGER PRIMARY KEY, salt TEXT NOT NULL)');
  }
  async sender(request,day){
    const hex=bytes=>[...bytes].map(x=>x.toString(16).padStart(2,'0')).join('');
    let salt=this.sql.exec('SELECT salt FROM install_salt WHERE day=?',day).toArray()[0]?.salt;
    if(!salt)this.sql.exec('INSERT INTO install_salt (day,salt) VALUES (?,?)',day,salt=hex(crypto.getRandomValues(new Uint8Array(16))));
    return hex(new Uint8Array(await crypto.subtle.digest('SHA-256',new TextEncoder().encode(salt+'|'+(request.headers.get('X-Install-Sender')||''))),0,16));
  }
  async fetch(request) {
    // Yesterday's sender hashes and salt go with the first request of a new day.
    const today=Math.floor(Date.now()/DAY);
    this.sql.exec('DELETE FROM install_limits WHERE day < ?',today);
    this.sql.exec('DELETE FROM install_salt WHERE day < ?',today);
    if(request.method==='POST'){
      let data;
      // Bounded body even when Content-Length is absent or untrusted.
      if(!request.body)return reply({error:'Install ID required'},400);
      const reader=request.body.getReader();let body='';let size=0;
      try{while(true){const {done,value}=await reader.read();if(done)break;size+=value.byteLength;if(size>128){await reader.cancel();return reply({error:'Body too large'},413);}body+=new TextDecoder().decode(value);}
        data=JSON.parse(body);
      }catch{return reply({error:'Invalid JSON'},400);}
      if(!data||typeof data.id!=='string'||!/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/i.test(data.id))return reply({error:'Invalid install ID'},400);
      const now=Date.now(),day=Math.floor(now/DAY),id=data.id.toLowerCase();
      const sender=await this.sender(request,day);
      // No await below: the checks, the insert and the trigger run as one unit.
      // Retain random retry IDs for seven days, without retaining identities.
      this.sql.exec('DELETE FROM install_events WHERE created_at < ?',now-7*DAY);
      // A retried ID that already counted is answered without using the allowance.
      if(!this.sql.exec('SELECT 1 FROM install_events WHERE id=?',id).toArray().length){
        const used=Object.fromEntries(this.sql.exec("SELECT sender,count FROM install_limits WHERE day=? AND sender IN (?,'*')",day,sender).toArray().map(row=>[row.sender,row.count]));
        if((used[sender]||0)>=SENDER_DAILY_LIMIT||(used['*']||0)>=TOTAL_DAILY_LIMIT)return reply({error:'Daily install limit reached'},429);
        // INSERT + trigger is one atomic statement. Repeated delivery of the same
        // completion cannot increment twice, even after a response is lost.
        this.sql.exec('INSERT OR IGNORE INTO install_events (id,created_at) VALUES (?,?)',id,now);
        this.sql.exec("INSERT INTO install_limits (day,sender,count) VALUES (?,?,1),(?,'*',1) ON CONFLICT(day,sender) DO UPDATE SET count=count+1",day,sender,day);
      }
    }
    const recorded=this.sql.exec('SELECT count FROM installs WHERE id=1').one().count;
    const baseline=this.sql.exec('SELECT count FROM install_baseline WHERE id=1').one().count;
    return reply({count:baseline+recorded,baseline,recorded,since:'2026-10-26'});
  }
}

export default {
  async fetch(request,env) {
    const path=new URL(request.url).pathname;
    if(path!=='/installs')return reply({error:'Not found'},404);
    if(request.method==='OPTIONS')return new Response(null,{status:204,headers:{...headers,'Access-Control-Allow-Methods':'GET, POST, OPTIONS','Access-Control-Allow-Headers':'Content-Type','Access-Control-Max-Age':'86400'}});
    if(request.method!=='GET'&&request.method!=='POST')return reply({error:'Method not allowed'},405);
    if(request.method==='POST'&&!ORIGINS.has(request.headers.get('Origin')))return reply({error:'Origin not allowed'},403);
    const counter=env.INSTALLS.get(env.INSTALLS.idFromName('dragon-detector-flasher-installs'));
    const forwarded=new Request('https://counter'+path,request);
    // Only the Worker names the sender, from Cloudflare's connecting address; a client's own value is replaced.
    forwarded.headers.set('X-Install-Sender',senderOf(request.headers.get('CF-Connecting-IP')||''));
    return counter.fetch(forwarded);
  }
};
