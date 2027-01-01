import {BadgeSerial} from './serial.js?v=0.14.18';
import {deviceQuery} from './device-query.js?v=0.14.18';
import {parseBadgeIdentity} from './firmware-compat.js?v=0.14.18';
import {connectedProfile} from './board-profiles.js?v=0.14.18';

// SHA-256 of every file a P4 Knob package this site serves can write. When an
// installation starts, the page downloads and checks each file once and hands the
// installer those checked bytes, so nothing is fetched again between check and write.
export const p4PackageFiles=Object.freeze({
  '0.14.18':Object.freeze({
    'bootloader.bin':'d32c922d7b5f3e2c7b296d1dd2d718d3465094178c51c252eb1f6dae0c7437ba',
    'partitions.bin':'7e42d4acd26b400012278870445afe765b4f246c809f01222512a1d1ab955b98',
    'boot_app0.bin':'f94c5d786a7a8fab06ac5d10e33bf37711a6697636dc037559ea19cc410a17f0',
    'firmware.bin':'57d74d7ab0200df5e07f06e152b041749d41704bc73033f54c876ffaceb6a037',
    'littlefs.bin':'cb16d693f6862b3de40c1c7cbcb41fe1b4b6c1370614aeec30755a7c0ab46e1f',
  }),
});

const noPins='This P4 package has no pinned checksums. Reload the page.';
export function requireP4Pins(manifest){
  if(!Object.hasOwn(p4PackageFiles,manifest?.version))throw new Error(noPins);
  return p4PackageFiles[manifest.version];
}

async function sha256(data){
  return [...new Uint8Array(await crypto.subtle.digest('SHA-256',data))].map(byte=>byte.toString(16).padStart(2,'0')).join('');
}

// Download every part of a validated P4 manifest and compare it with its pinned
// SHA-256. Returns the checked bytes by file name.
export async function verifyP4Files(manifest,base,{fetchImpl=fetch,signal,timeoutMs=120000}={}){
  const pins=requireP4Pins(manifest),files=new Map();
  const controller=new AbortController(),cancel=()=>controller.abort();
  if(signal?.aborted)cancel();
  signal?.addEventListener('abort',cancel,{once:true});
  const timeout=setTimeout(cancel,timeoutMs);
  try{
    const parts=manifest.builds.flatMap(build=>build.parts);
    for(const part of parts)if(!Object.hasOwn(pins,part.path))throw new Error(`${part.path} has no pinned checksum.`);
    await Promise.all(parts.map(async part=>{
      const response=await fetchImpl(base+part.path,{cache:'no-cache',signal:controller.signal});
      if(!response.ok)throw new Error(`${part.path} could not be downloaded (HTTP ${response.status}). No installation was started.`);
      const data=await response.arrayBuffer();
      if(await sha256(data)!==pins[part.path])throw new Error(`${part.path} failed checksum verification. No installation was started. Reload the page and try again.`);
      files.set(part.path,data);
    }));
    return files;
  }catch(error){
    if(controller.signal.aborted)throw new Error(signal?.aborted?'Release check cancelled.':'The P4 file check timed out. Check your internet connection and try again.');
    if(error instanceof TypeError)throw new Error('Could not reach the P4 firmware files. Check your internet connection and retry.');
    throw error;
  }finally{
    clearTimeout(timeout);signal?.removeEventListener('abort',cancel);
    controller.abort(); // Stop the other downloads when one file already failed.
  }
}

// The manifest the installer opens: the same manifest with each part pointing at
// the checked bytes held in this page. ESP Web Tools reads blob: manifests and
// parts as it reads published ones. revoke() releases them after the install.
export function p4InstallerManifest(manifest,files,{createURL=URL.createObjectURL,revokeURL=URL.revokeObjectURL}={}){
  const urls=[],copy=structuredClone(manifest);
  const revoke=()=>{for(const url of urls.splice(0))revokeURL(url);};
  try{
    for(const part of copy.builds.flatMap(build=>build.parts)){
      const data=files.get(part.path);
      if(!data)throw new Error(`${part.path} was not checked. No installation was started.`);
      const url=createURL(new Blob([data],{type:'application/octet-stream'}));urls.push(url);part.path=url;
    }
    const manifestURL=createURL(new Blob([JSON.stringify(copy)],{type:'application/json'}));urls.push(manifestURL);
    return {manifest:copy,manifestURL,revoke};
  }catch(error){revoke();throw error;}
}

export function p4UpdateSlot(line){
  const match=/^P4_LAYOUT layout=1 revision=(\d+) running=(\d+) boot=(\d+)$/.exec(line);
  if(!match)throw new Error('The installed partition layout could not be verified.');
  const [revision,running,boot]=match.slice(1).map(Number);
  if(revision<300||revision>399)throw new Error('This firmware requires an ESP32-P4 revision 3 device.');
  if(running!==boot)throw new Error('An OTA boot change is pending. Restart the board and try again.');
  if(running===0x10000)return 0;
  if(running===0x610000)return 1;
  throw new Error('The running application is outside the supported P4 slots.');
}

export async function readP4UpdateSlot(port,{makeLink=p=>new BadgeSerial(p)}={}){
  const link=makeLink(port);
  try{
    await link.open();
    // Update writes only the running app slot, never file storage: NO_STORAGE is still this board.
    let identity;
    try{identity=parseBadgeIdentity(await deviceQuery(link,'badge info',line=>line.startsWith('BADGE_INFO ')));}
    catch(error){
      if(error.message?.includes('timed out'))
        throw new Error('P4 Update needs Dragon Detector running on native USB. Exit USB Disk and reconnect. If only CH343 appears, reverse the USB-C plug at the knob. For factory firmware or recovery, choose Fresh installation.');
      throw error;
    }
    if(connectedProfile(identity)!=='waveshare_p4_knob')throw new Error('Connect the running Waveshare P4 knob to update it.');
    let layout;
    try{layout=await deviceQuery(link,'install layout',line=>line.startsWith('P4_LAYOUT '));}
    catch(error){throw new Error('Update needs a running P4 build that reports its active slot. '+error.message);}
    return p4UpdateSlot(layout);
  }finally{await link.close();}
}
