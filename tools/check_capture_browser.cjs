// Exercise the capture page with a simulated USB device; no hardware is opened.
const {chromium}=require('playwright');
const assert=require('node:assert/strict');
const fs=require('node:fs/promises');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
async function run(){
  const [base,site,output]=process.argv.slice(2);
  if(!base||!site||!output)throw new Error('Pass preview URL, site directory and output directory.');
  await fs.mkdir(output,{recursive:true});
  const {boardProfiles}=await import(pathToFileURL(path.join(site,'board-profiles.js')).href);
  const browser=await chromium.launch({channel:process.env.STUDIO_TEST_BROWSER||'msedge'});
  try{
    const page=await browser.newPage({viewport:{width:1180,height:850},acceptDownloads:true});
    const errors=[];page.on('pageerror',error=>errors.push(error.message));
    await page.addInitScript(()=>{
      const fixture=window.captureFixture={commands:[],empty:false,corrupt:false,cancel:false};
      Object.defineProperty(navigator,'serial',{configurable:true,value:{async requestPort(){
        if(fixture.cancel)throw new DOMException('Cancelled','NotFoundError');
        let controller;
        return {getInfo(){return {usbVendorId:0x10c4,usbProductId:0xea60};},async open(){
          this.readable=new ReadableStream({start(value){controller=value;fixture.unplug=()=>value.close();}});
          const reply=value=>controller.enqueue(new TextEncoder().encode(value+'\n'));
          this.writable=new WritableStream({write(data){
            const command=new TextDecoder().decode(data).trim();fixture.commands.push(command);
            if(command==='badge info')reply(`BADGE_INFO ${fixture.version||'0.14.16'} ${fixture.size} ${fixture.lite?'LITE':'READY'} ${fixture.board}`);
            else if(command==='recon files'){
              if(!fixture.empty){reply('RECON_SAVED wifi-1234abcd.pcap 4');reply('RECON_SAVED ble-1234abcd.csv 0');reply('RECON_SAVED wigle-1234abcd.csv 67108865');}
              reply('RECON_OK');
            }else if(command==='recon get wifi-1234abcd.pcap'){
              reply('RECON_FILE 4');reply('RECON_DATA 0 01020304');reply('RECON_END 4 '+(fixture.corrupt?'00000000':'b63cfbcd'));
            }else throw new Error('Unexpected USB command: '+command);
          }});
        },async close(){this.readable=null;this.writable=null;}};
      }}});
    });
    const legacy=new URL('index.html',base);
    for(const board of ['waveshare_p4_knob','esp_mosaico']){
      legacy.search=`?board=${board}&ref=guide`;legacy.hash='radio-tools';
      await page.goto(legacy.href);
      await page.waitForURL(url=>/\/captures(?:\.html)?$/.test(url.pathname));
      assert.equal(new URL(page.url()).search,legacy.search);
      assert.equal(new URL(page.url()).hash,'');
      assert.equal(await page.locator('#capture-connect').isVisible(),true);
    }
    await page.goto(new URL('#studio',base).href);
    await page.waitForFunction(()=>document.getElementById('firmware-workspace')?.hidden===false);
    await page.evaluate(()=>{location.hash='radio-tools';});
    await page.waitForURL(url=>/\/captures(?:\.html)?$/.test(url.pathname));
    assert.equal(await page.locator('#capture-connect').isVisible(),true);
    await page.goto(new URL('captures.html',base).href);
    for(const [id,profile] of Object.entries(boardProfiles)){
      await page.evaluate(p=>Object.assign(window.captureFixture,{board:p.firmwareName,size:p.size,lite:!!p.lite}),profile);
      await page.locator('#capture-connect').click();
      if(profile.lite){await page.waitForFunction(()=>document.getElementById('capture-status').textContent.includes('does not provide'));continue;}
      await page.waitForFunction(()=>document.getElementById('capture-status').textContent==='3 saved files available.');
      assert.equal(await page.locator('#capture-files tr').count(),3,id);
      assert.equal(await page.locator('#capture-files button:enabled').count(),1,id);
      const downloadPromise=page.waitForEvent('download');await page.locator('#capture-files button').first().click();
      const download=await downloadPromise;assert.equal(download.suggestedFilename(),'wifi-1234abcd.pcap');
      assert.deepEqual([...await fs.readFile(await download.path())],[1,2,3,4]);
      await page.waitForFunction(()=>document.getElementById('capture-status').textContent.startsWith('Downloaded'));
      await page.locator('#capture-disconnect').click();
      await page.waitForFunction(()=>!document.getElementById('capture-connect').disabled);
    }
    const stopwatch=boardProfiles.stopwatch;
    await page.evaluate(p=>Object.assign(window.captureFixture,{board:p.firmwareName,size:p.size,lite:false}),stopwatch);
    await page.locator('#capture-connect').click();
    await page.waitForFunction(()=>document.getElementById('capture-status').textContent==='3 saved files available.');
    await page.screenshot({path:path.join(output,'captures-desktop.png'),fullPage:true});
    await page.setViewportSize({width:375,height:850});
    await page.screenshot({path:path.join(output,'captures-mobile.png'),fullPage:true});
    assert.ok(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth+1),'page must not overflow the viewport');
    await page.evaluate(()=>window.captureFixture.corrupt=true);
    await page.locator('#capture-files button').first().click();
    await page.waitForFunction(()=>document.getElementById('capture-status').textContent.includes('checksum mismatch'));
    await page.evaluate(()=>window.captureFixture.empty=true);
    await page.locator('#capture-refresh').click();
    await page.waitForFunction(()=>document.getElementById('capture-status').textContent.startsWith('No saved captures'));
    await page.evaluate(()=>window.captureFixture.unplug());
    await page.waitForFunction(()=>!document.getElementById('capture-connect').disabled);
    await page.evaluate(()=>window.captureFixture.cancel=true);
    await page.locator('#capture-connect').click();
    await page.waitForFunction(()=>document.getElementById('capture-status').textContent==='USB selection cancelled.');
    const commands=await page.evaluate(()=>window.captureFixture.commands);
    assert.ok(commands.every(c=>['badge info','recon files','recon get wifi-1234abcd.pcap'].includes(c)));
    assert.deepEqual(errors,[]);
    console.log(`PASS legacy capture routes, ${Object.keys(boardProfiles).length} board identities, verified download bytes, Lite gating, corrupt file refusal, empty list, disconnect/cancel and mobile layout`);
  }finally{await browser.close();}
}
run().catch(error=>{console.error(error);process.exitCode=1;});
