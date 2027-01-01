import {knownFirmware,firmwareAtLeast} from './firmware-version.js?v=0.14.18';

const official='https://valleytechsolutions.github.io/Dragon-Detector-Flasher/';
// Beta and hardware-branch packages come from this site and never consult the official release catalog.
export const separatePackages=Object.freeze(['chain_captain','waveshare_c5_169','guition_185_beta','waveshare_p4_knob']);
// Version of the stable board packages this site publishes in firmware/<board>/ (tools/validate_release.py
// keeps it equal to DRAGON_VERSION). They were verified against their SHA-256 lists when the site was built.
export const sitePackageVersion='0.14.18';
export const sitePackages=Object.freeze(['waveshare_216','waveshare_206','waveshare_143c','waveshare_185b','watcher','m5dial','lilygo_175','elecrow_21','waveshare_175_gps','waveshare_175','spotpear','waveshare','stopwatch','xiao_round','waveshare_lite']);

// A stable board installs from the official release flasher only when its catalog lists a newer matching build
// than this site's own package; otherwise, and when the catalog is unavailable or malformed, this site's copy is used.
export async function firmwareBase(board,{fetchImpl=fetch,signal}={}){
  const local=`firmware/${board}/`;
  if(separatePackages.includes(board))return local;
  const own=sitePackages.includes(board);
  let catalog;
  try {
    const response=await fetchImpl(`${official}catalog.json`,{cache:'no-cache',signal});
    if(!response.ok)throw new Error('The official firmware release catalog is unavailable. Retry shortly.');
    catalog=await response.json();
  } catch(error){if(signal?.aborted||!own)throw error;return local;}
  const version=typeof catalog?.tag==='string'?catalog.tag.slice(1):'';
  const path=`firmware/${catalog?.tag}/${board}`;
  const matching=knownFirmware(version)&&Array.isArray(catalog?.boards)&&catalog.boards.some(item=>item?.id===board&&item.version===version&&item.path===path);
  if(own&&(!matching||firmwareAtLeast(sitePackageVersion,version)))return local;
  if(!matching)throw new Error('The official release catalog has no matching build for this board.');
  return `${official}${path}/`;
}
