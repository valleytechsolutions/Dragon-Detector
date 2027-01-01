import {resourceSetup} from "./sd-resources.js?v=0.14.18";
import {startRadarBackground} from './radar-background.js?v=0.14.18&ui=studio1';
import {completeInstallSession,syncInstalledClock} from './install-clock.js?v=0.14.18';
import {checkRelease,usbErrorText,installDiagnostics} from './install-checks.js?v=0.14.18';
import {firmwareBase,sitePackageVersion} from './release-source.js?v=0.14.18';
import {startupInstallBoard,installerDestination} from './installer-routing.js?v=0.14.18';
import {createInstallCounter} from './install-counter.js?v=0.14.18';
import {syncVerifiedClock,clockResultText} from './clock-verification.js?v=0.14.18';
import {clockInstallDialogClass} from './clock-install-dialog.js?v=0.14.18';
import {deviceQuery} from './device-query.js?v=0.14.18';
import {p4InstallerManifest,readP4UpdateSlot,requireP4Pins,verifyP4Files} from './p4-install.js?v=0.14.18';
import {BadgeSerial} from './serial.js?v=0.14.18';
import {encodeBadge} from './badge-codec.js?v=0.14.18';
import {uploadBadge} from './badge-transfer.js?v=0.14.18';
import {boardProfiles,connectedProfile,supportsBadge} from './board-profiles.js?v=0.14.18';
import {badgeTransform,fitBadgeZoom,panFromPointer,rescalePan,drawBadgeText} from './badge-editor.js?v=0.14.18';
import {revealLocation} from './navigation.js?v=0.14.18&ui=studio2';
import {parseBadgeInfo,hasClockTools,NoStorageMessage} from './firmware-compat.js?v=0.14.18';

import {setupWorkspaceTabs} from './workspace-tabs.js?v=0.14.18';
import {createThemeStudio} from './theme-studio.js?v=0.14.18&ui=studio1';
import {installPersonalTheme} from './theme-install.js?v=0.14.18';

setupWorkspaceTabs();
revealLocation();
const $ = id => document.getElementById(id);
const installCounter=createInstallCounter($('install-count'));
void installCounter.refresh();
startRadarBackground($('radar-background'),$('radar-motion'));
const models = Object.fromEntries(Object.entries(boardProfiles).map(([id,p])=>[id,p.name]));
let serial=null,busy=false;
let board = '', releaseReady = false, request = 0;
let releaseController,releaseVersion='';
let installerReady=false,installerFailed=false,installActive=false;
function installEnabled(){
  const supported=!!navigator.serial && window.isSecureContext;
  $('install-button').disabled = installActive || busy || !!serial || !board || !releaseReady || !$('hardware-confirm').checked || !installerReady || !supported;
  if(!supported)$('install-message').textContent='Use desktop Chrome or Edge over HTTPS or localhost for USB installation.';
  else if(!installerReady)$('install-message').textContent=installerFailed?'The USB installer could not load. Check your connection and reload this page. See connection help below.':'Loading the USB installer…';
  else if(serial)$('install-message').textContent='Disconnect Badge Studio before opening the installer.';
  else if(installActive)$('install-message').textContent='USB is in use by the installer or clock setup.';
  else if(!board)$('install-message').textContent='Select a board to load its release.';
  else if(releaseReady)$('install-message').textContent='Confirm your board, then connect its USB port.';
}
const installerTimer=setTimeout(()=>{installerFailed=true;installEnabled();},10000);
customElements.whenDefined('ewt-install-dialog').then(()=>{
  customElements.define('dragon-clock-install-dialog',clockInstallDialogClass(customElements.get('ewt-install-dialog')));
  clearTimeout(installerTimer);installerReady=true;installEnabled();
}).catch(error=>{clearTimeout(installerTimer);installerFailed=true;installEnabled();$('install-clock-status').textContent=error.message;});
installEnabled();
async function chooseBoard(next) {
  if(installActive)return;
  if(!Object.hasOwn(boardProfiles,next))return;
  const destination=installerDestination(next);
  if(destination){location.assign(destination);return;}
  releaseController?.abort();releaseController=new AbortController();
  board = next; releaseReady = false; releaseVersion='';const revision = ++request;
  $('retry-release').hidden=true;
  if(!serial)setBadgeProfile(next);
  $('hardware-confirm').checked = false; $('download').hidden = true; installEnabled();
  document.querySelectorAll('[data-board]').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.board===board)));
  $('selected-board').textContent = models[board];
  $('board-storage').textContent = boardProfiles[board].storage;
  const details = $('board-features');
  details.textContent = boardProfiles[board].features;
  if (boardProfiles[board].guide) {
    const guide = document.createElement('a');
    guide.href = boardProfiles[board].guide;
    guide.textContent = board==='waveshare_p4_knob'?'P4 beta capabilities and controls':'Installation, controls and module setup';
    details.append(' ', guide);
  }
  $('board-watcher-setup').hidden=board!=='watcher';
  $('board-206-setup').hidden=board!=='waveshare_206';
  $('board-143c-setup').hidden=board!=='waveshare_143c';
  $('board-185b-setup').hidden=board!=='waveshare_185b';
  $('board-guition-beta-setup').hidden=board!=='guition_185_beta';
  $('board-gps-guide').hidden=board!=='waveshare_175_gps';
  $('board-sd-setup').hidden = !['waveshare_175','waveshare_175_gps'].includes(board);
  $('board-dial-setup').hidden = board!=='m5dial';
  $('board-rotary-setup').hidden = board!=='elecrow_21';
  $('board-resource-setup').hidden=true;
  $('board-lilygo-setup').hidden = board!=='lilygo_175';
  $('auto-clock-label').hidden=false;
  controls();
  $('clock-setup-status').textContent='Ready to sync '+models[board]+'.';
  $('install-clock-status').textContent='';
  $('board-status').textContent = 'Checking the matching firmware release…';
  const mode = $('install-mode').value;
  try {
    const base=await firmwareBase(board,{signal:releaseController.signal});
    if(revision !== request)return;
    const manifest=`${base}${mode}.json`;
    const data = await checkRelease(board,mode,{signal:releaseController.signal,base});
    if(revision !== request)return;
    // Each P4 file is downloaded and checked against its pinned SHA-256 when an installation starts.
    if(board==='waveshare_p4_knob')requireP4Pins(data);
    $('installer').setAttribute('manifest', manifest); releaseReady = true;releaseVersion=data.version;
    const pack=resourceSetup(board,data);
    $('board-resource-setup').hidden=!pack;
    if(pack){$('resource-title').textContent=pack.title;$('resource-instructions').textContent=pack.instructions;$('resource-download').href=pack.path;$('resource-download').textContent=board==='waveshare_p4_knob'?'Download P4 microSD starter ZIP':'Download SD resource pack v1';}
    $('board-status').textContent = `${data.version}${board==='waveshare_143c'?' · Initial port — physical validation pending':board==='waveshare_216'?' · EXPERIMENTAL — this release needs physical testing':board==='chain_captain'?' · Initial release — display, buttons and Chain outputs checked':board==='waveshare_c5_169'?' · C5 rectangular UI · physical check pending':board==='waveshare_206'?' · Full firmware · native rectangular UI':board==='guition_185_beta'?' · DISPLAY BETA 1 — physical compatibility unverified':board==='watcher'?' · BETA — SD capture/resources and RTC tested; touch and rotary confirmed':board==='waveshare_185b'?' · BETA — display/touch, SD captures and RTC restart verified; external GPS field testing pending':data.sdResources?' · SD RESOURCE BETA — hardware validation pending':board==='m5dial'?' · Dial v1.1 verified':board==='elecrow_21'?' · EXPERIMENTAL — initial hardware checks passed':board==='lilygo_175'?' · BETA — working baseline reported; new RTC/SD checks await hardware testing':boardProfiles[board].experimental?' · BETA — new SD/GPS features await field testing':''}${data.build_revision?' · '+data.build_revision:''} · ${mode==='factory'?'Fresh installation replaces saved history, badges and BLE profiles.':board==='waveshare_216'?'Update requires this exact 2.16 profile at 0.14.16 or newer. Choose Fresh installation for factory firmware, another profile or earlier builds.':board==='chain_captain'?'Update preserves files on this exact Captain profile, version 0.14.13 or newer. Use Fresh installation for the factory demo or another board.':board==='waveshare_c5_169'?'Update preserves files on this exact C5 1.69 profile, version 0.14.9 or newer. Use Fresh installation for the factory demo.':board==='waveshare_206'?'Update preserves files on this exact AMOLED 2.06 profile, version 0.14.9 or newer. Choose Fresh installation for factory firmware or another board profile.':board==='waveshare_143c'?'Update requires this exact 8 MB AMOLED 1.43C profile, version 0.14.7 or newer. Use Fresh installation for factory firmware or any other profile.':board==='waveshare_185b'?'Update requires this exact LCD 1.85B profile, version 0.14.1 or newer. Use Fresh installation for the factory demo or another firmware.':board==='waveshare'?'32 MB update preserves badge, history, settings and BLE profiles.':['waveshare_175','waveshare_175_gps'].includes(board)?'Update requires the exact selected non-C profile (1.75: 0.13.19+; 1.75-G GPS: 0.13.21+). Use Fresh installation for the factory demo or another firmware.':board==='elecrow_21'?'Update requires this exact Elecrow 2.1 rotary profile, version 0.13.20 or newer. Use Fresh installation for the factory demo or another firmware.':board==='lilygo_175'?'Update matches the provided 0.13.20 LILYGO 1.75 layout and this profile’s 0.13.25+ builds. Other firmware or another LILYGO size requires Fresh installation with its correct profile.':board==='watcher'?'Update requires this exact Watcher 0.13.29+ partition layout. Choose Fresh installation for Seeed factory firmware.':board==='m5dial'?'Update requires this Dial profile’s 0.13.26 or newer partition layout. Use Fresh installation for the factory demo or any other firmware.':board==='waveshare_lite'?'Update requires this exact Lite profile’s 0.9.4+ layout. For an older third-party port, choose Fresh installation unless its partitions have been verified.':board==='xiao_round'?'Update preserves files; requires this XIAO + Round Display profile’s 0.9.2 or newer 8 MB layout.':board==='guition_185_beta'?'Update preserves files on this board’s Dragon Detector layout: Guition / Surenoo Beta 1 version 0.14.2 or newer, or the original Spotpear image, which uses the same partitions. Use Fresh installation for the factory demo.':'Update preserves history, badges and settings; requires this board’s existing Dragon Detector 0.3.x or newer layout.'}`;
    if(board==='waveshare_p4_knob'){
      const installation=mode==='factory'?'Fresh installation is for the factory demo, another firmware or recovery. Back up saved files first: internal settings, artwork and files are erased; microSD files are kept. Hold BOOT while powering on to enter download mode, then release it, and select the P4 flashing port (CH343 is the UART orientation). Restart with BOOT released after flashing.':'Update needs Dragon Detector already running on native USB. Exit USB Disk first. If only a CH343 serial bridge appears, reverse the USB-C plug at the knob. The running app slot is checked before writing; settings and saved files are kept.';
      $('board-status').textContent=data.version+' · Hardware beta for ESP32-P4 revision 3.x. Earlier betas were tested on one board for Wi-Fi, Bluetooth LE and alternating reception; this version has not been tested on hardware yet. Before writing, the installer checks the chip revision, the 32 MB flash and every file against its published checksum. '+installation;
    }
    if(data.version===sitePackageVersion&&board!=='waveshare_p4_knob')$('board-status').textContent+=' This updated application still needs physical hardware checks; successful board checks described above refer to earlier firmware.';
    $('download').href = `${base}SHA256SUMS.txt`; $('download').textContent='Firmware file checksums'; $('download').hidden=false;
    $('install-message').textContent='Confirm your board, then connect its USB port.';
  } catch(error) {
    if(revision!==request)return;
    $('board-status').textContent=error.message;
    $('retry-release').hidden=false;
    $('install-message').textContent='Installation stays disabled until matching build files are available.';
  }
  installEnabled();
}
document.querySelectorAll('[data-board]').forEach(b=>b.onclick=()=>chooseBoard(b.dataset.board));
$('hardware-confirm').onchange=installEnabled;
$('install-mode').onchange=()=>{if(board)chooseBoard(board);};
$('retry-release').onclick=()=>{if(board)chooseBoard(board);};
$('copy-install-details').onclick=async()=>{
  const report=installDiagnostics({board:models[board],mode:$('install-mode').value,version:releaseVersion,
    installerReady,serialSupported:!!navigator.serial&&window.isSecureContext,userAgent:navigator.userAgent,
    status:[$('board-status').textContent,$('install-message').textContent,$('install-clock-status').textContent,$('clock-setup-status').textContent].join('\n')});
  const output=$('install-details');output.hidden=false;output.value=report;
  try{await navigator.clipboard.writeText(report);$('copy-details-status').textContent='Copied. Add the exact board model and installer error when reporting a problem.';}
  catch{output.focus();output.select();$('copy-details-status').textContent='Select and copy the details below.';}
};

const canvas=$('preview'), ctx=canvas.getContext('2d',{willReadFrequently:true});
const guideCanvas=$('preview-guides'),guideCtx=guideCanvas.getContext('2d');
let photo=null,size=466,badgeHeight=466,zoom=1,offsetX=0,offsetY=0,turns=0,mirror=false,firmwareVersion='',deviceProfile='',badgeProfile='stopwatch',photoName='',imageRequest=0;

const themeStudio=createThemeStudio({
  state:()=>({serial,busy,version:firmwareVersion,board:models[deviceProfile]||'Device',profile:deviceProfile}),
  connect:()=>connectDevice(),
  disconnect:()=>disconnect(),
  run:async action=>{
    if(!serial||busy)return;
    busy=true;draw();installEnabled();
    try{await action(serial);}
    finally{if(serial?.failure)await disconnect();busy=false;draw();installEnabled();}
  }
});

function installLock(active){
  installActive=active;busy=active;draw();installEnabled();
  for(const element of document.querySelectorAll('[data-board],#install-mode,#hardware-confirm,#auto-clock,#retry-release'))element.disabled=active;
}
$('install-button').onclick=async()=>{
  if($('install-button').disabled||busy||serial)return;
  let customTheme;
  try{
    customTheme=themeStudio.installation();
    if(customTheme&&board==='m5dial')throw new Error('Dial supports built-in themes only. Turn off “Install this personal theme” to continue.');
    if(customTheme&&board==='waveshare_206')throw new Error('Theme Studio support for rectangular displays is deferred. Turn off “Install this personal theme” to continue.');
  }catch(error){location.hash='theme-studio';$('theme-status').textContent=error.message;return;}
  const selected=board,autoClock=$('auto-clock').checked;
  installLock(true);
  let port,p4Installer;
  try{
    port=await navigator.serial.requestPort();
    let manifestPath=$('installer').getAttribute('manifest'),p4Manifest;
    if(selected==='waveshare_p4_knob'){
      // Check the running slot for Update, then the manifest this installation will use,
      // then every file it writes. The installer gets exactly the bytes checked here.
      const mode=$('install-mode').value,appSlot=mode==='update'?await readP4UpdateSlot(port):0;
      const checked=await checkRelease(selected,mode,{appSlot});
      if(checked.version!==releaseVersion)throw new Error(`The P4 package on this site changed to ${checked.version} after this page loaded ${releaseVersion}. Select the board again.`);
      $('install-clock-status').textContent='Checking every P4 firmware file against its published checksum…';
      p4Installer=p4InstallerManifest(checked,await verifyP4Files(checked,`firmware/${selected}/`));
      p4Manifest=p4Installer.manifest;manifestPath=p4Installer.manifestURL;
    }
    await port.open({baudRate:115200,bufferSize:8192});
    const dialog=document.createElement('dragon-clock-install-dialog');
    dialog.onFirmwareInstalled=()=>{void installCounter.recordInstall();};
    dialog.installMode=$('install-mode').value;dialog.autoClock=autoClock;dialog.autoTheme=!!customTheme;
    dialog.port=port;dialog.manifestPath=manifestPath;
    if(p4Manifest){
      // Before erasing or writing, the installer checks the ESP32-P4 revision 3.x and 32 MB flash.
      dialog.expectedManifest=p4Manifest;dialog.expectedP4Revision=3;dialog.expectedFlashMB=32;dialog.boardName=models[selected];
    }
    dialog.addEventListener('closed',async()=>{
      const succeeded=dialog.installSucceeded;
      $('install-clock-status').textContent=succeeded&&autoClock?'Step 2 of 2: setting date, time and timezone; verifying the clock…':'Closing installer USB connection…';
      try{
        let clockStatus;
        try{
          const result=await completeInstallSession(port,selected,{succeeded,autoClock});
          if(result.cancelled){
            $('install-clock-status').textContent=dialog.installError?`Installation did not complete: ${String(dialog.installError).replace(/[.\s]+$/,'')}. See connection help below, then retry.`:'Installer closed without completing an installation. Clock setup was skipped.';
            return;
          }
          clockStatus=autoClock
            ? (result.reason || clockResultText(result))
            : 'Firmware installed. Automatic clock setup was turned off.';
        }catch(error){
          clockStatus='Firmware installed. Clock verification failed: '+error.message+(selected==='waveshare_p4_knob'?' Reconnect the running P4 knob on its native USB port (reverse the USB-C plug at the board if needed), then use Sync device clock below.':' Reconnect the running board and use Sync device clock below.');
        }
        $('install-clock-status').textContent=clockStatus;
        // The firmware is installed even when the clock step fails: still try the chosen design.
        if(customTheme){
          try{
            await installPersonalTheme(port,selected,customTheme,percent=>{$('install-clock-status').textContent='Installing personal theme · '+percent+'%';});
            $('install-clock-status').textContent=clockStatus+' Personal theme saved and verified.';
            themeStudio.installed();
          }catch(error){$('install-clock-status').textContent=clockStatus+' Personal theme setup failed: '+(clockStatus.includes(NoStorageMessage)?error.message.replace(NoStorageMessage,'the file storage did not mount.'):error.message)+' Open Theme creator to retry.';}
        }
      }
      finally{p4Installer?.revoke();installLock(false);$('install-button').focus();}
    },{once:true});
    document.body.appendChild(dialog);
    $('install-clock-status').textContent=autoClock?'Step 1 of 2: installing firmware. Keep USB connected for automatic clock setup and verification.':'Close the installer window when finished.';
  }catch(error){
    p4Installer?.revoke();
    if(port)try{await port.close();}catch{}
    $('install-clock-status').textContent=usbErrorText(error);
    installLock(false);
  }
};
$('finish-clock').onclick=async()=>{
  const selected=serial?deviceProfile:board;
  if(busy||!selected||(serial&&!hasClockTools(deviceProfile,firmwareVersion)))return;
  installLock(true);
  try{
    $('clock-setup-status').textContent='Reading the board and verifying its clock…';
    const result=serial ? await syncVerifiedClock(serial,selected,firmwareVersion)
                        : await syncInstalledClock(await navigator.serial.requestPort(),selected);
    $('clock-setup-status').textContent=result.reason || clockResultText(result);
  }catch(error){
    $('clock-setup-status').textContent=error.name==='NotFoundError'?'Clock sync cancelled.':('Clock sync failed: '+error.message);
  }finally{
    if(serial?.failure)await disconnect();
    installLock(false);
  }
};

function badgeRound(){return badgeHeight===size&&boardProfiles[badgeProfile]?.shape!=='square';}
function setBadgeProfile(id){
  if(!supportsBadge(id))return;
  const previous=size;badgeProfile=id;size=boardProfiles[id].size;badgeHeight=boardProfiles[id].height||size;
  ({x:offsetX,y:offsetY}=rescalePan(offsetX,offsetY,previous,size));
  canvas.width=guideCanvas.width=size;canvas.height=guideCanvas.height=badgeHeight;
  for(const c of [canvas,guideCanvas]){c.style.aspectRatio=`${size}/${badgeHeight}`;c.style.borderRadius=badgeRound()?'50%':'12px';}
  $('fill').textContent=badgeRound()?'Fill circle':'Fill screen';
  canvas.setAttribute('aria-label',`${badgeRound()?'Round':'Rectangular'} badge preview. Use arrow keys to position the image, or Shift and arrow keys for ten pixel steps.`);
  $('badge-board').value=id;draw();
}
function controls(){
  themeStudio.update();
  const usb=!!navigator.serial && window.isSecureContext;
  $('connect').disabled=busy||!!serial;
  $('disconnect').disabled=busy;
  $('disconnect').hidden=!serial;
  $('finish-clock').disabled=busy||!usb||(serial?!hasClockTools(deviceProfile,firmwareVersion):!board);
  $('badge-board').disabled=busy||!!serial;
  for(const id of ['image','stock-bwm','background','guides','badge-text','text-size','text-y','text-color'])$(id).disabled=busy;
  for(const id of ['zoom','pan-x','pan-y','center','fill','fit','rotate-left','rotate-right','mirror','reset-art','download-badge'])$(id).disabled=busy||!photo;
  document.querySelectorAll('[data-nudge]').forEach(b=>b.disabled=busy||!photo);
}
function draw(){
  const cy=badgeHeight/2; // badgeTransform centres the image here on 410 × 502 and 240 × 280 too
  ctx.fillStyle=$('background').value;ctx.fillRect(0,0,size,badgeHeight);
  if(photo){const g=badgeTransform(photo.width,photo.height,size,{zoom,x:offsetX,y:offsetY,turns,mirror,canvasHeight:badgeHeight});ctx.save();ctx.translate(g.cx,g.cy);ctx.rotate(g.angle);ctx.scale(g.scale*g.mirror,g.scale);ctx.drawImage(photo,-photo.width/2,-photo.height/2);ctx.restore();}
  else {ctx.fillStyle='#163b25';ctx.beginPath();ctx.arc(size/2,cy,size*.39,0,Math.PI*2);ctx.fill();ctx.strokeStyle='#78a05b';ctx.lineWidth=1;for(let n=1;n<4;n++){ctx.beginPath();ctx.arc(size/2,cy,size*.1*n,0,Math.PI*2);ctx.stroke();}ctx.fillStyle='#c3f66d';ctx.textAlign='center';ctx.font=`bold ${size*.062}px sans-serif`;ctx.fillText('YOUR BADGE',size/2,cy-size*.01);ctx.font=`${size*.027}px sans-serif`;ctx.fillText('CHOOSE AN IMAGE TO BEGIN',size/2,cy+size*.05);}
  drawBadgeText(ctx,$('badge-text').value,size,{fontPercent:$('text-size').value,yPercent:$('text-y').value,color:$('text-color').value,canvasHeight:badgeHeight,round:badgeRound()});
  $('text-size-value').textContent=$('text-size').value+'%';$('text-y-value').textContent=$('text-y').value+'%';
  guideCtx.clearRect(0,0,size,badgeHeight);
  if($('guides').checked){guideCtx.strokeStyle='#ffffff99';guideCtx.lineWidth=Math.max(1,size/360);guideCtx.setLineDash([size/60,size/90]);guideCtx.beginPath();if(badgeRound())guideCtx.arc(size/2,size/2,size*.47,0,Math.PI*2);else guideCtx.rect(size*.03,badgeHeight*.03,size*.94,badgeHeight*.94);guideCtx.stroke();guideCtx.setLineDash([]);guideCtx.beginPath();guideCtx.moveTo(size*.44,cy);guideCtx.lineTo(size*.56,cy);guideCtx.moveTo(size/2,cy-size*.06);guideCtx.lineTo(size/2,cy+size*.06);guideCtx.stroke();}
  $('zoom').min=photo?Math.min(.05,fitBadgeZoom(photo.width,photo.height,size,turns,badgeHeight,badgeRound())):.05;
  $('zoom').value=zoom;$('zoom-value').textContent=Math.round(zoom*100)+'%';
  for(const [axis,value] of [['x',offsetX],['y',offsetY]]){$('pan-'+axis).value=value/size*100;$('pan-'+axis+'-value').textContent=`${Math.round(value)} px`;}
  $('mirror').setAttribute('aria-pressed',String(mirror));$('rotation-value').textContent=`${((turns%4+4)%4)*90}°`;
  const profile=boardProfiles[badgeProfile];
  $('preview-size').textContent=`${profile.name} · ${size} × ${badgeHeight} · ${profile.display}`;
  $('image-info').textContent=photo?`${photoName} · ${photo.width} × ${photo.height} source pixels`:'Choose a photo or logo. Nothing leaves your browser until you upload to USB.';
  $('upload').disabled=busy||!serial||!photo||deviceProfile!==badgeProfile||!supportsBadge(deviceProfile);
  $('upload').textContent=boardProfiles[deviceProfile]?.lite?'Lite is radar only — no badge upload':serial?`Upload to ${size} × ${badgeHeight} display ↗`:'Connect your board to upload';
  controls();
}
function fit(){if(!photo)return;zoom=fitBadgeZoom(photo.width,photo.height,size,turns,badgeHeight,badgeRound());offsetX=offsetY=0;draw();}
async function loadImage(file,stock=false){
  if(!file||busy)return;const revision=++imageRequest;
  try{if(file.size>20*1024*1024)throw new Error('Choose an image smaller than 20 MB.');
    const next=await createImageBitmap(file,{imageOrientation:'from-image'});
    if(next.width*next.height>40000000){next.close();throw new Error('Choose an image below 40 megapixels.');}
    if(revision!==imageRequest){next.close();return;}
    photo?.close();photo=next;photoName=file.name;turns=0;mirror=false;
    if(stock){zoom=1;offsetX=offsetY=0;draw();$('studio-status').textContent=badgeRound()?'Dragon Detector logo centered and sized for the round screen. Add text below, or upload as it is.':'Dragon Detector logo on the full rectangular canvas. Add text or upload as it is.';}
    else {fit();$('studio-status').textContent=badgeRound()?'Whole image fitted inside the circle. Drag to position, or choose Fill circle for a full-screen crop.':'Whole image fitted to the rectangular screen. Drag to position, or choose Fill screen to crop.';}
  }catch(error){if(revision===imageRequest)$('studio-status').textContent=error.name==='InvalidStateError'?'Could not open that image. Choose a PNG, JPEG or WebP file.':error.message;}
}
$('image').onchange=e=>{const file=e.target.files[0];e.target.value='';loadImage(file);};
async function loadStock(){
  if(busy)return;const revision=++imageRequest;
  try {const response=await fetch('assets/dragon-detector.png');if(!response.ok)throw new Error('The stock badge could not load. Choose your own image or try again.');
    const blob=await response.blob();if(revision!==imageRequest)return;
    await loadImage(new File([blob],'Dragon Detector logo.png',{type:'image/png'}),true);
  }catch(error){if(revision===imageRequest)$('studio-status').textContent=error.message;}
}
$('stock-bwm').onclick=loadStock;
for(const id of ['badge-text','text-size','text-y','text-color'])$(id).oninput=draw;
$('badge-board').onchange=e=>setBadgeProfile(e.target.value);
$('zoom').oninput=e=>{zoom=Number(e.target.value);draw();};
$('center').onclick=()=>{offsetX=offsetY=0;draw();};
$('fill').onclick=()=>{zoom=1;offsetX=offsetY=0;draw();};
$('fit').onclick=fit;
$('rotate-left').onclick=()=>{turns--;draw();};$('rotate-right').onclick=()=>{turns++;draw();};
$('mirror').onclick=()=>{mirror=!mirror;draw();};
$('reset-art').onclick=()=>{turns=0;mirror=false;fit();};
for(const axis of ['x','y'])$('pan-'+axis).oninput=e=>{if(axis==='x')offsetX=Number(e.target.value)*size/100;else offsetY=Number(e.target.value)*size/100;draw();};
function nudge(direction,step=1){const dx=direction==='left'?-step:direction==='right'?step:0,dy=direction==='up'?-step:direction==='down'?step:0;offsetX=Math.max(-size,Math.min(size,offsetX+dx));offsetY=Math.max(-size,Math.min(size,offsetY+dy));draw();}
document.querySelectorAll('[data-nudge]').forEach(b=>b.onclick=e=>nudge(b.dataset.nudge,e.shiftKey?10:1));
$('guides').onchange=draw;
$('background').oninput=draw;
let drag=null;
canvas.onpointerdown=e=>{if(busy||!photo)return;canvas.focus();canvas.setPointerCapture(e.pointerId);drag={x:e.clientX,y:e.clientY,ox:offsetX,oy:offsetY};};
canvas.onpointermove=e=>{if(!drag||busy)return;({x:offsetX,y:offsetY}=panFromPointer(drag,{x:e.clientX,y:e.clientY},canvas.getBoundingClientRect().width,size));draw();};
canvas.onpointerup=canvas.onpointercancel=canvas.onlostpointercapture=()=>{drag=null;};
canvas.onkeydown=e=>{const direction={ArrowLeft:'left',ArrowRight:'right',ArrowUp:'up',ArrowDown:'down'}[e.key];if(photo&&!busy&&direction){e.preventDefault();nudge(direction,e.shiftKey?10:1);}};
for(const event of ['dragenter','dragover'])$('badge-drop').addEventListener(event,e=>{e.preventDefault();if(!busy)$('badge-drop').classList.add('drag-over');});
$('badge-drop').ondragleave=()=>$('badge-drop').classList.remove('drag-over');
$('badge-drop').ondrop=e=>{e.preventDefault();$('badge-drop').classList.remove('drag-over');loadImage(e.dataTransfer.files[0]);};
$('download-badge').onclick=()=>{if(!photo)return;const output=document.createElement('canvas');output.width=size;output.height=badgeHeight;const c=output.getContext('2d');if(badgeRound()){c.beginPath();c.arc(size/2,size/2,size/2,0,Math.PI*2);c.clip();}c.drawImage(canvas,0,0);output.toBlob(blob=>{const url=URL.createObjectURL(blob),a=document.createElement('a');a.href=url;a.download=`dragon-badge-${badgeProfile}-${size}.png`;a.click();setTimeout(()=>URL.revokeObjectURL(url),30000);},'image/png');};

async function disconnect(){
  const link=serial;
  serial=null;firmwareVersion='';deviceProfile='';
  if(link)await link.close();
  $('device-label').textContent='USB NOT CONNECTED';
  draw();installEnabled();
}
async function connectDevice(){
  if(!navigator.serial||!window.isSecureContext){
    $('studio-status').textContent='Use desktop Chrome or Edge over HTTPS for USB. You can still edit and download your preview.';
    return;
  }
  if(busy||serial)return;
  busy=true;draw();installEnabled();
  $('studio-status').textContent='Choose your detector’s USB port.';
  let link;
  try{
    link=new BadgeSerial(await navigator.serial.requestPort());
    await link.open();
    const line=await deviceQuery(link,'badge info',s=>s.startsWith('BADGE_INFO '));
    if(/^BADGE_INFO \S+ \d+ NO_STORAGE /.test(line))throw new Error('The device could not mount its badge storage. Restart it and reconnect. If this repeats, use Fresh installation to recreate the storage, after backing up the flash if it holds files you need. Your preview can still be downloaded.');
    const info=parseBadgeInfo(line),profile=connectedProfile(info);
    if(!profile)throw new Error('Unrecognized board or firmware. Select its exact hardware profile in the installer.');
    serial=link;deviceProfile=profile;firmwareVersion=info.version;
    setBadgeProfile(profile);
    $('device-label').textContent=info.size+' × '+(boardProfiles[profile]?.height||info.size)+' · CONNECTED';
    $('studio-status').textContent=boardProfiles[profile].name+(supportsBadge(profile)?' connected. Your badge is ready to edit or upload.':' has no badge mode. Use Clock sync to set the time.');
    link.onLine(line=>{
      if(line===null&&serial===link&&!busy){
        void disconnect();
        $('studio-status').textContent='USB disconnected. Reconnect to upload your badge.';
      }
    });
  }catch(error){
    if(link)await link.close();
    serial=null;deviceProfile='';firmwareVersion='';
    $('studio-status').textContent=error.name==='NotFoundError'?'USB selection cancelled. Your preview is ready to edit.':error.message;
  }finally{
    if(serial?.failure)await disconnect();
    busy=false;draw();installEnabled();
  }
}
$('connect').onclick=connectDevice;
$('disconnect').onclick=async()=>{
  if(busy)return;
  busy=true;
  try{await disconnect();$('studio-status').textContent='USB disconnected. Your badge preview is still available.';}
  finally{busy=false;draw();installEnabled();}
};
$('upload').onclick=async()=>{
  if(!serial||!photo||busy||deviceProfile!==badgeProfile||!supportsBadge(deviceProfile))return;busy=true;const link=serial;
  $('disconnect').disabled=true;draw();
  $('progress').value=0;$('studio-status').textContent='Preparing your badge and waiting for the board…';
  try{
    const bytes=encodeBadge(ctx.getImageData(0,0,size,badgeHeight).data,size,badgeHeight);
    await uploadBadge(link,bytes,percent=>{
      $('progress').value=percent;$('studio-status').textContent=`Uploading ${percent}% · keep USB connected`;
    });
    $('studio-status').textContent='Saved and displayed. Your badge will return after a restart. Hold the image to open tools.';
  }catch(error){$('studio-status').textContent=error.message+' Reconnect to check the saved badge.';await disconnect();}
  finally{busy=false;draw();installEnabled();}
};

draw();loadStock();
const initialBoard=startupInstallBoard(location,boardProfiles);
if(initialBoard)void chooseBoard(initialBoard);
