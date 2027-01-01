import {firmwareAtLeast,knownFirmware} from './firmware-version.js?v=0.14.18';
// Only protocol versions with a known compatible USB contract are accepted.
export function parseBadgeInfo(line){
  const match=/^BADGE_INFO (0\.(?:[3456789]|10|11|12|13|14)\.\d+) (240|360|410|412|466|480) (READY|RADAR_ONLY|LITE) (.+)$/.exec(line);
  if(match&&(match[2]==='410'||match[4]==='Waveshare ESP32-S3-Touch-AMOLED-2.06')&&(match[2]!=='410'||match[4]!=='Waveshare ESP32-S3-Touch-AMOLED-2.06'||match[3]!=='READY'||!firmwareAtLeast(match[1],'0.14.9')))return null;
  if(match&&match[2]==='412'&&(match[4]!=='Seeed SenseCAP Watcher'||!firmwareAtLeast(match[1],'0.13.29')))return null;
  if(match&&(match[2]==='480'||match[4]==='Waveshare ESP32-S3-Touch-AMOLED-2.16')){
    const minimum=match[4]==='Waveshare ESP32-S3-Touch-AMOLED-2.16'?'0.14.16':match[4]==='Espressif ESP-Mosaico'?'0.14.13':match[4]==='Elecrow CrowPanel 2.1 Rotary'?'0.13.20':null;
    if(match[2]!=='480'||!minimum||!firmwareAtLeast(match[1],minimum))return null;
  }
  if(match&&match[4]==='Espressif ESP-Mosaico'&&(match[2]!=='480'||match[3]!=='READY'||!firmwareAtLeast(match[1],'0.14.13')))return null;
  if(match&&match[2]==='240'&&!firmwareAtLeast(match[1],'0.9.2'))return null;
  if(match&&match[4]==='Waveshare ESP32-P4-Knob-Touch-AMOLED-1.75'&&(match[2]!=='466'||match[3]!=='READY'||!firmwareAtLeast(match[1],'0.14.8')))return null;
  if(match&&match[4]==='Waveshare ESP32-S3-Touch-AMOLED-1.43C'&&(match[2]!=='466'||match[3]!=='READY'||!firmwareAtLeast(match[1],'0.14.7')))return null;
  if(match&&match[4]==='Waveshare ESP32-S3-Touch-LCD-1.85B'&&(match[2]!=='360'||!firmwareAtLeast(match[1],'0.14.1')))return null;
  if(match&&match[4]==='Guition / Surenoo JC3636W518 Beta 1'&&(match[2]!=='360'||match[3]!=='READY'||!firmwareAtLeast(match[1],'0.14.2')))return null;
  if(match&&!knownFirmware(match[1]))return null;
  if(match){
    const lite=['Waveshare ESP32-S3-LCD-1.28 Lite','M5Stack Dial Beta','M5Stack Dial'].includes(match[4]);
    if(match[4]==='M5Stack Dial Beta'&&(match[3]!=='LITE'||!firmwareAtLeast(match[1],'0.13.26')))return null;
    if(match[4]==='M5Stack Dial'&&(match[3]!=='LITE'||!firmwareAtLeast(match[1],'0.13.27')))return null;
    if((match[3]!=='READY')!==lite)return null;
    if(match[3]==='LITE'&&!hasRetainedClock(match[1]))return null;
    if(lite&&(match[2]!=='240'||!firmwareAtLeast(match[1],'0.9.4')))return null;
  }
  return match?{version:match[1],size:Number(match[2]),board:match[4]}:null;
}
// A full board whose file storage did not mount reports NO_STORAGE in place of
// READY. Its identity, clock and install layout still answer, so steps that need
// no files read it here and get storage:false instead of a board mismatch.
export function parseBadgeIdentity(line){const m=/^(BADGE_INFO \S+ \d+) NO_STORAGE (.+)$/.exec(line??''),info=parseBadgeInfo(m?`${m[1]} READY ${m[2]}`:line);return info&&m?{...info,storage:false}:info;}
export const NoStorageMessage='The board reports that its file storage did not mount. Fresh installation recreates it; back up the flash first if it holds files you need.';
export function hasDetectorTools(version){return firmwareAtLeast(version,'0.4.0');}
export function hasActivityTools(version){return firmwareAtLeast(version,'0.6.0');}
export function hasRadarTools(version){return firmwareAtLeast(version,'0.7.0');}

export function hasWearableTools(version){return firmwareAtLeast(version,'0.9.0');}
export function hasRetainedClock(version){return firmwareAtLeast(version,'0.13.9');}
export function hasHardwareClockCheck(version){return firmwareAtLeast(version,'0.13.10');}
export function hasClockTools(board,version){return board==='waveshare_lite'?hasRetainedClock(version):hasWearableTools(version);}
export function hasWifiClock(board,version){return ['waveshare_216','esp_mosaico','chain_captain','waveshare_c5_169','waveshare_206','waveshare_p4_knob','waveshare_143c','guition_185_beta','waveshare_185b','watcher','lilygo_175','waveshare','waveshare_175','waveshare_175_gps','stopwatch','spotpear','xiao_round','elecrow_21'].includes(board)&&(board==='waveshare_216'?firmwareAtLeast(version,'0.14.16'):board==='esp_mosaico'?firmwareAtLeast(version,'0.14.13'):board==='waveshare_206'?firmwareAtLeast(version,'0.14.9'):board==='waveshare_143c'?firmwareAtLeast(version,'0.14.7'):board==='guition_185_beta'?firmwareAtLeast(version,'0.14.2'):board==='waveshare_185b'?firmwareAtLeast(version,'0.14.1'):hasRetainedClock(version));}

// Branded radar assets and indices 3..5 first shipped in 0.13.1.
export function hasBrandedThemes(version){return firmwareAtLeast(version,'0.13.1');}
export function hasCommunityThemes(version){return firmwareAtLeast(version,'0.13.6');}

// The CI / LockPickingLawyer theme first shipped in 0.13.8.
export function hasLplTheme(version){return firmwareAtLeast(version,'0.13.8');}

// Appended persistent theme IDs 29 and 30.
export function hasRunnerThemes(version){return firmwareAtLeast(version,'0.13.12');}

export function hasGreenArtThemes(version){return firmwareAtLeast(version,'0.13.23');}

export function hasCanCommanderTheme(version){return firmwareAtLeast(version,'0.13.18');}

export function hasCapsuleSparrowsThemes(version){return firmwareAtLeast(version,'0.13.15');}

export function hasMuldersRevengeTheme(version){return firmwareAtLeast(version,'0.13.24');}

export function hasMitmTheme(version){return firmwareAtLeast(version,'0.13.26');}

// Persistent ID 45: 44Delta, including its analog-only clock.
export function hasDelta44Theme(version){return firmwareAtLeast(version,'0.13.41');}

// Persistent IDs 46..48: DagNazty Dark and the two DagNazty digital themes (watches 49..51).
export function hasDagNaztyDarkTheme(version){return firmwareAtLeast(version,'0.14.9');}

// Persistent IDs 41..44: VectorPotential, Argyle, Law Lock Tools and Moki.
export function hasLocksportCollection(version){return firmwareAtLeast(version,'0.13.38');}
