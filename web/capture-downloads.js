import {captureName,reconLines,exportCapture,hasReconTools} from './recon-transfer.js?v=0.14.14';
import {parseBadgeInfo} from './firmware-compat.js?v=0.14.14';
import {connectedProfile,boardProfiles} from './board-profiles.js?v=0.14.14';
import {deviceQuery} from './device-query.js?v=0.14.14';

export function parseCaptureList(lines){
  const files=[],seen=new Set();
  for(const line of lines){
    if(line==='RECON_OK')continue;
    const match=/^RECON_SAVED (\S+) (0|[1-9]\d*)$/.exec(line);
    if(!match)throw new Error('Invalid saved-file response. Reconnect and refresh the list.');
    const name=captureName(match[1]),bytes=Number(match[2]);
    if(!Number.isSafeInteger(bytes)||seen.has(name)||files.length>=32)throw new Error('Invalid saved-file list.');
    seen.add(name);files.push({name,bytes,downloadable:bytes>0&&bytes<=64*1024*1024});
  }
  return files;
}
export async function connectCaptureDevice(link){
  const line=await deviceQuery(link,'badge info',value=>value.startsWith('BADGE_INFO '));
  const info=parseBadgeInfo(line),profile=info&&connectedProfile(info);
  if(!profile||!hasReconTools(info.version)||boardProfiles[profile].lite)throw new Error('This firmware does not provide saved capture downloads. Connect a full Dragon Detector board.');
  return {...info,profile};
}
export async function listCaptures(link){return parseCaptureList(await reconLines(link,'recon files'));}
export async function downloadCapture(link,file,onProgress){
  const name=captureName(file.name);
  if(!Number.isSafeInteger(file.bytes)||file.bytes<1||file.bytes>64*1024*1024)throw new Error('This file is empty or exceeds the 64 MiB download limit.');
  const data=await exportCapture(link,name,onProgress);
  if(data.length!==file.bytes)throw new Error('The saved file changed. Refresh the list and download it again.');
  return data;
}
