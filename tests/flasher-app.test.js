import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {boardProfiles} from '../web/board-profiles.js';
import {NoStorageMessage} from '../web/firmware-compat.js';
import {clockResultText} from '../web/clock-verification.js';
import {firmwareBase,sitePackageVersion} from '../web/release-source.js';

const app=readFileSync(new URL('../web/app.js',import.meta.url),'utf8');
const between=(from,to)=>{const start=app.indexOf(from),end=app.indexOf(to,start+from.length);assert.ok(start>=0&&end>start,from);return app.slice(start+from.length,end);};
const elements=()=>{const all={};return {all,$:id=>all[id]??={id,value:'',checked:false,textContent:'',hidden:false,disabled:false,focus(){},setAttribute(){}}};};

// M28: the firmware is installed even when the clock step fails, so the chosen personal theme is still applied.
test('install handoff still applies the personal theme when the clock step fails, and says what happened to both',async()=>{
  const body=between("dialog.addEventListener('closed',async()=>{","\n    },{once:true});");
  const run=async({clock,theme=async()=>{},customTheme=new Uint8Array(4),cancelled=false,autoClock=true,clockResult={reason:'Clock set.'},clockText=()=>'',p4Installer,installError=''})=>{
    const {$}=elements(),log=[];
    const completeInstallSession=async()=>{log.push('clock');if(cancelled)return {cancelled:true};if(clock)throw new Error(clock);return clockResult;};
    const installPersonalTheme=async(port,board,bytes,progress)=>{log.push('theme');progress(50);await theme();};
    await new Function('dialog','$','completeInstallSession','installPersonalTheme','clockResultText','themeStudio','installLock','port','selected','autoClock','customTheme','NoStorageMessage','p4Installer','return (async()=>{'+body+'})();')(
      {installSucceeded:!cancelled,installError},$,completeInstallSession,installPersonalTheme,clockText,{installed(){log.push('installed');}},value=>log.push('lock '+value),{},'waveshare',autoClock,customTheme,NoStorageMessage,
      p4Installer&&{revoke(){log.push('revoke');}});
    return {log,status:$('install-clock-status').textContent};
  };
  let r=await run({clock:'RTC is not advancing correctly.'});
  assert.deepEqual(r.log,['clock','theme','installed','lock false']);
  assert.match(r.status,/^Firmware installed\. Clock verification failed: RTC is not advancing correctly\. .*Sync device clock below\. Personal theme saved and verified\.$/);
  r=await run({clock:'RTC is not advancing correctly.',theme:async()=>{throw new Error('USB disconnected.');}});
  assert.deepEqual(r.log,['clock','theme','lock false']);
  assert.match(r.status,/Clock verification failed: RTC is not advancing correctly\..* Personal theme setup failed: USB disconnected\. Open Theme creator to retry\.$/);
  r=await run({});assert.deepEqual(r.log,['clock','theme','installed','lock false']);assert.equal(r.status,'Clock set. Personal theme saved and verified.');
  r=await run({autoClock:false});assert.equal(r.status,'Firmware installed. Automatic clock setup was turned off. Personal theme saved and verified.');
  r=await run({clock:'Locked',customTheme:null});assert.deepEqual(r.log,['clock','lock false']);assert.match(r.status,/^Firmware installed\. Clock verification failed: Locked Reconnect the running board and use Sync device clock below\.$/);
  // A cancelled or failed write never reaches the clock or theme step.
  r=await run({cancelled:true});assert.deepEqual(r.log,['clock','lock false']);assert.match(r.status,/Clock setup was skipped/);
  // The P4 installer's checked files are released once the installation ends, whatever its outcome.
  r=await run({p4Installer:true,customTheme:null});assert.deepEqual(r.log,['clock','revoke','lock false']);
  r=await run({p4Installer:true,cancelled:true});assert.deepEqual(r.log,['clock','revoke','lock false']);
  // The installer's error ends its sentence once, whether or not it brings its own period.
  for(const installError of ['Failed to write compressed data to flash after seq 2 failed with status 1,195','Nothing was erased.']){
    r=await run({cancelled:true,installError});
    assert.equal(r.status,`Installation did not complete: ${installError.replace(/\.$/,'')}. See connection help below, then retry.`);
  }
  // M27: a NO_STORAGE board's clock result already explains the storage, so the theme error does not repeat it.
  const noStorage=async()=>{throw new Error(NoStorageMessage+' The personal theme was not changed.');};
  r=await run({clockResult:{storage:false,rtcVerified:true},clockText:clockResultText,theme:noStorage});
  assert.equal(r.status.split(NoStorageMessage).length,2);assert.match(r.status,/RTC readback and ticking verified\. The board reports .* Personal theme setup failed: the file storage did not mount\. The personal theme was not changed\. Open Theme creator to retry\.$/);
  r=await run({clock:'Locked',theme:noStorage});assert.equal(r.status.split(NoStorageMessage).length,2);assert.match(r.status,/Personal theme setup failed: The board reports that its file storage did not mount\./);
});

// M29: Theme Studio actions hold busy, which hides an unplug from the Badge Studio listener.
test('Theme Studio drops a USB link that failed during its action instead of showing it as connected',async()=>{
  const body=between('run:async action=>{','\n  }\n});');
  for(const unplug of [true,false]){
    const log=[],link={failure:null};
    await new Function('serial','busy','draw','installEnabled','disconnect','action','return (async()=>{'+body+'})();')(
      link,false,()=>{},()=>{},async()=>log.push('disconnect'),async serial=>{log.push('action');if(unplug)serial.failure=new Error('USB disconnected. Reconnect to try again.');});
    assert.deepEqual(log,unplug?['action','disconnect']:['action']);
  }
});

// M30: badgeTransform centres artwork at canvasHeight/2, so the guides and placeholder must too.
test('badge preview crosshair and placeholder sit at the centre of round, square and rectangular canvases',()=>{
  const source=between('\nfunction draw(){','\nfunction fit(){');
  for(const [profile,size,badgeHeight,round] of [['waveshare_206',410,502,false],['waveshare_c5_169',240,280,false],['waveshare',466,466,true],['waveshare_216',480,480,false]]){
    assert.equal(boardProfiles[profile].size,size);assert.equal(boardProfiles[profile].height||size,badgeHeight);
    const calls={ctx:[],guide:[]},record=list=>new Proxy({},{get:(t,k)=>k in t?t[k]:(...args)=>list.push([k,...args]),set:(t,k,v)=>(t[k]=v,true)});
    const {$,all}=elements();$('guides').checked=true;
    new Function('ctx','guideCtx','$','photo','size','badgeHeight','badgeRound','badgeTransform','drawBadgeText','fitBadgeZoom','boardProfiles','badgeProfile','deviceProfile','supportsBadge','serial','busy','controls','zoom','offsetX','offsetY','turns','mirror','photoName','function draw(){'+source+'\ndraw();')(
      record(calls.ctx),record(calls.guide),$,null,size,badgeHeight,()=>round,()=>{throw new Error('no photo');},()=>{},()=>1,boardProfiles,profile,'',()=>true,null,false,()=>{},1,0,0,0,false,'');
    const cross=calls.guide.slice(calls.guide.findIndex(([name,dash])=>name==='setLineDash'&&dash.length===0)).filter(([name])=>name==='moveTo'||name==='lineTo').map(([,x,y])=>[x,y]);
    assert.equal(cross.length,4);
    const [[hx1,hy1],[hx2,hy2],[vx1,vy1],[vx2,vy2]]=cross;
    assert.deepEqual([hy1,hy2,vx1,vx2],[badgeHeight/2,badgeHeight/2,size/2,size/2],profile);
    assert.ok(Math.abs((hx1+hx2)/2-size/2)<1e-9&&Math.abs((vy1+vy2)/2-badgeHeight/2)<1e-9&&Math.abs((vy2-vy1)-(hx2-hx1))<1e-9,profile);
    for(const [,x,y] of calls.ctx.filter(([name])=>name==='arc'))assert.deepEqual([x,y],[size/2,badgeHeight/2],profile);
    for(const [,text,x,y] of calls.ctx.filter(([name])=>name==='fillText'))assert.ok(x===size/2&&Math.abs(y-badgeHeight/2)<=size*.05+1e-9,`${profile} ${text}`);
    assert.equal(all['preview-size'].textContent.includes(`${size} × ${badgeHeight}`),true);
  }
});

// M31: the generic Update text covers Spotpear and StopWatch, whose layout is unchanged in 0.14.x; Guition Beta 1 starts at 0.14.2.
test('Update wording gives each board its real compatible layout, including Spotpear, StopWatch and the Guition beta',()=>{
  const line=app.split('\n').find(text=>text.includes("$('board-status').textContent = `${data.version}"));
  const text=(board,mode='update')=>{const {$}=elements();new Function('$','board','mode','data','boardProfiles',line)($,board,mode,{version:'0.14.17'},boardProfiles);return $('board-status').textContent;};
  for(const board of ['spotpear','stopwatch']){assert.match(text(board),/requires this board’s existing Dragon Detector 0\.3\.x or newer layout\.$/);assert.doesNotMatch(text(board),/0\.13\.x/);}
  assert.match(text('guition_185_beta'),/Update preserves files on this board’s Dragon Detector layout: Guition \/ Surenoo Beta 1 version 0\.14\.2 or newer, or the original Spotpear image, which uses the same partitions\. Use Fresh installation for the factory demo\.$/);
  // The beta shares Spotpear's partition table and filesystem offset.
  assert.equal(boardProfiles.guition_185_beta.filesystemOffset,boardProfiles.spotpear.filesystemOffset);
  assert.match(readFileSync(new URL('../platformio.ini',import.meta.url),'utf8'),/\[env:guition_185_beta\]\r?\nextends = env:spotpear\r?\n/);
  assert.equal(boardProfiles.guition_185_beta.minVersion,'0.14.2');
  for(const board of Object.keys(boardProfiles)){assert.doesNotMatch(text(board),/0\.3\.x–0\.13\.x/,board);assert.match(text(board,'factory'),/Fresh installation replaces saved history/,board);}
  const doc=readFileSync(new URL('../docs/FLASHING.md',import.meta.url),'utf8');
  for(const row of ['Spotpear JC3636W518','M5Stack StopWatch C152','Waveshare AMOLED **1.75C**'])assert.match(doc,new RegExp(`\\| ${row.replace(/[*.]/g,'\\$&')} \\| This profile's 0\\.3\\.x or newer layout`));
});

// M33: only the release flasher and the P4 Knob and Mosaico installers hash files in the browser; for the other boards
// the companion site checks availability and serves packages whose checksums its site build verified.
test('the flashing guide says where firmware checksums are verified',async()=>{
  const doc=readFileSync(new URL('../docs/FLASHING.md',import.meta.url),'utf8');
  const checks=readFileSync(new URL('../web/install-checks.js',import.meta.url),'utf8');
  assert.doesNotMatch(checks,/crypto\.subtle|sha256/i);
  assert.match(doc,/The installer on the companion site uses its own packages, whose SHA-256 checksums were checked when the site was built\. Only when the release flasher offers a newer release for a board does it use the release flasher's files instead\. In the browser it checks the board's manifest and that every file is available, but does not recalculate the SHA-256 checksums/);
  // The site's own packages are verified by tools/build_static_site.py; a newer release flasher build is verified by that flasher.
  const [a,b,c]=sitePackageVersion.split('.').map(Number),newer=`${a}.${b}.${c+1}`;
  const catalog=version=>async()=>({ok:true,json:async()=>({tag:`v${version}`,boards:[{id:'spotpear',version,path:`firmware/v${version}/spotpear`}]})});
  assert.equal(await firmwareBase('spotpear',{fetchImpl:catalog(sitePackageVersion)}),'firmware/spotpear/');
  assert.equal(await firmwareBase('spotpear',{fetchImpl:catalog(newer)}),`https://valleytechsolutions.github.io/Dragon-Detector-Flasher/firmware/v${newer}/spotpear/`);
  for(const board of ['chain_captain','waveshare_c5_169','guition_185_beta'])assert.equal(await firmwareBase(board,{fetchImpl:catalog(newer)}),`firmware/${board}/`);
  assert.match(readFileSync(new URL('../web/mosaico-flash.js',import.meta.url),'utf8'),/await sha256\(bytes\) !== part\.sha256/);
  assert.match(readFileSync(new URL('../web/p4-install.js',import.meta.url),'utf8'),/await sha256\(data\)!==pins\[part\.path\]/);
  assert.match(doc,/The Waveshare P4 Knob and ESP-Mosaico installers check SHA-256 in the browser before writing; the P4 Knob installer then writes exactly the files it checked\./);
});
