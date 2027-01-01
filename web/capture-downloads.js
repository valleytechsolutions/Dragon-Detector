import {captureName,isCaptureName,reconLines,exportCapture,hasReconTools} from './recon-transfer.js?v=0.14.18';
import {parseBadgeIdentity} from './firmware-compat.js?v=0.14.18';
import {connectedProfile,boardProfiles} from './board-profiles.js?v=0.14.18';
import {deviceQuery} from './device-query.js?v=0.14.18';

// The board lists every .csv/.pcap in its capture folders, including files it
// did not make (a user's notes.csv, macOS ._ files, names cut at 47 characters).
// Skip those. The board strips folders, so a path still fails the response.
// It lists /wardrive, then /captures, and serves wigle- names from /wardrive and
// the rest from /captures, so a name in both folders keeps the copy it serves.
export function parseCaptureList(lines){
  const files=[],seen=new Map(),twice=new Set();let rows=0;
  for(const line of lines){
    if(line==='RECON_OK')continue;
    const match=/^RECON_SAVED ([^/\\]+) (0|[1-9]\d*)$/.exec(line);
    if(!match)throw new Error('Invalid saved-file response. Reconnect and refresh the list.');
    const name=match[1],bytes=Number(match[2]);
    if(!Number.isSafeInteger(bytes)||++rows>32)throw new Error('Invalid saved-file list.');
    if(!isCaptureName(name))continue;
    const file={name,bytes,downloadable:bytes>0&&bytes<=64*1024*1024};
    if(!seen.has(name)){seen.set(name,files.push(file)-1);continue;}
    if(twice.has(name))throw new Error('Invalid saved-file list.');
    twice.add(name);if(!name.startsWith('wigle-'))files[seen.get(name)]=file;
  }
  return files;
}
export async function connectCaptureDevice(link){
  const line=await deviceQuery(link,'badge info',value=>value.startsWith('BADGE_INFO '));
  // Captures use the SD card or the recon partition where the board has one, so
  // a board whose badge storage did not mount (NO_STORAGE) is still the right board.
  const info=parseBadgeIdentity(line),profile=info&&connectedProfile(info);
  if(!profile||!hasReconTools(info.version)||boardProfiles[profile].lite)throw new Error('This firmware does not provide saved capture downloads. Connect a full Dragon Detector board.');
  return {...info,profile};
}
export async function listCaptures(link){return parseCaptureList(await reconLines(link,'recon files'));}
export async function downloadCapture(link,file,onProgress,options){
  const name=captureName(file.name);
  if(!Number.isSafeInteger(file.bytes)||file.bytes<1||file.bytes>64*1024*1024)throw new Error('This file is empty or exceeds the 64 MiB download limit.');
  const data=await exportCapture(link,name,onProgress,options);
  if(data.length!==file.bytes)throw new Error('The saved file changed. Refresh the list and download it again.');
  return data;
}
