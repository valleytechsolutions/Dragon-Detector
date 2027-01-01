import {validateManifest} from './board-profiles.js?v=0.14.18';

// Check availability before asking for USB access. The installer downloads the
// binaries itself before erasing; these HEAD requests do not verify their hash.
export async function checkRelease(board,mode,{fetchImpl=fetch,signal,timeoutMs=15000,appSlot=0,base=`firmware/${board}/`}={}){
  const controller=new AbortController();
  const cancel=()=>controller.abort();
  if(signal?.aborted)cancel();
  signal?.addEventListener('abort',cancel,{once:true});
  const timeout=setTimeout(cancel,timeoutMs);
  const options={cache:'no-cache',signal:controller.signal};
  try{
    const response=await fetchImpl(`${base}${mode}${appSlot===1?'-app1':''}.json`,options);
    if(!response.ok)throw new Error(`Firmware list unavailable (HTTP ${response.status}). Retry the release check.`);
    const manifest=validateManifest(await response.json(),board,mode,appSlot);
    if(manifest.sdResources?.required){
      const pack=await fetchImpl(manifest.sdResources.path,{...options,method:'HEAD'});
      if(!pack.ok||/text\/html/i.test(pack.headers.get('content-type')||'')||pack.headers.get('content-length')==='0')
        throw new Error('Required SD resource pack is unavailable. No installation was started.');
    }
    await Promise.all(manifest.builds[0].parts.map(async part=>{
      const file=await fetchImpl(base+part.path,{...options,method:'HEAD'});
      if(!file.ok)throw new Error(`${part.path} is unavailable (HTTP ${file.status}). No installation was started.`);
      // Cloudflare can omit Content-Length on HTTP/2 HEAD responses. Absence
      // is not an empty file; validate a declared size when one is provided.
      const length=file.headers.get('content-length'),size=length===null?null:Number(length);
      if((size!==null&&(!Number.isSafeInteger(size)||size<=0))||/text\/html/i.test(file.headers.get('content-type')||''))
        throw new Error(`${part.path} did not return a valid firmware file. Retry or report this release.`);
      const capacity=(['waveshare_206','watcher','waveshare','waveshare_p4_knob'].includes(board)?32:['waveshare_143c','m5dial','xiao_round'].includes(board)?8:16)*1024*1024;
      if(board==='waveshare_p4_knob'&&size!==null){
        const limits={'bootloader.bin':0x6000,'partitions.bin':0x1000,'boot_app0.bin':0x2000,'firmware.bin':0x600000,'littlefs.bin':0x11f0000};
        if(size>limits[part.path]||(part.path==='littlefs.bin'&&size!==limits[part.path]))throw new Error('P4 firmware file does not fit its partition.');
      }
      if(size!==null&&part.offset+size>capacity)throw new Error(`${part.path} exceeds this board's flash capacity.`);
    }));
    return manifest;
  }catch(error){
    if(controller.signal.aborted)throw new Error(signal?.aborted?'Release check cancelled.':'Release check timed out. Check your internet connection and retry.');
    if(error instanceof TypeError)throw new Error('Could not reach the firmware files. Check your internet connection and retry.');
    throw error;
  }finally{
    clearTimeout(timeout);signal?.removeEventListener('abort',cancel);
    controller.abort(); // Cancel remaining HEAD requests if one already failed.
  }
}

export function usbErrorText(error){
  switch(error?.name){
    case 'NotFoundError': return 'No USB port selected. Nothing was installed. If the list is empty, check the data cable, ESP32 drivers and BOOT/RESET instructions below.';
    case 'SecurityError': case 'NotAllowedError': return 'USB access was blocked. Open the direct flasher in a desktop browser, allow serial access, and try again.';
    case 'NetworkError': case 'InvalidStateError': return 'Could not open the USB port. Close other flashers, Badge Studio and serial monitors, reconnect the board, then select its port again.';
    default: return `Unable to start the installer: ${String(error?.message||'USB connection failed').replace(/[.\s]+$/,'')}. Check the connection help below.`;
  }
}

export function installDiagnostics({board,mode,version,status,installerReady,serialSupported,userAgent}){
  return ['Dragon Detector flasher: 2026-10-21',`Board selected: ${board||'none'}`,`Firmware: ${version||'not loaded'}`,
    `Mode: ${mode}`,`Installer loaded: ${!!installerReady}`,`Web Serial available: ${!!serialSupported}`,
    `Browser: ${userAgent}`,`Status: ${String(status).slice(0,1500)}`,
    'Please add the exact model printed on the board and the error shown inside the installer.'].join('\n');
}
