import {knownFirmware,firmwareAtLeast} from './firmware-version.js?v=0.14.13-captain1';

const official='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
// Board updates retain the release engines and add the rectangular display work.
const watchUpdates=new Set(['waveshare_206','waveshare_c5_169']);
const watchUpdateVersion='0.14.13';

export async function firmwareBase(board,{fetchImpl=fetch,signal}={}){
  if(board==='chain_captain'||board==='guition_185_beta'||board==='waveshare_p4_knob')return `firmware/${board}/`;
  let response;
  try {response=await fetchImpl(`${official}catalog.json`,{cache:'no-cache',signal});}
  catch(error){if(signal?.aborted||!watchUpdates.has(board))throw error;return `firmware/${board}/`;}
  if(!response.ok&&watchUpdates.has(board))return `firmware/${board}/`;
  if(!response.ok)throw new Error('The official firmware release catalog is unavailable. Retry shortly.');
  const catalog=await response.json(),version=typeof catalog?.tag==='string'?catalog.tag.slice(1):'';
  const path=`firmware/${catalog?.tag}/${board}`;
  const matching=knownFirmware(version)&&Array.isArray(catalog.boards)&&catalog.boards.some(item=>item?.id===board&&item.version===version&&item.path===path);
  if(watchUpdates.has(board)&&(!matching||firmwareAtLeast(watchUpdateVersion,version)))return `firmware/${board}/`;
  if(!knownFirmware(version)||!Array.isArray(catalog.boards)||!catalog.boards.some(item=>item?.id===board&&item.version===version&&item.path===path))
    throw new Error('The official release catalog has no matching build for this board.');
  return `${official}${path}/`;
}
