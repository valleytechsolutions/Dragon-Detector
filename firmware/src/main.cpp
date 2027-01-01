#include "sd_resources.h"
#include "badusb.h"
#include "badusb_mode.h"
#include <Arduino.h>
#include "app.h"
#include "chain_alerts.h"
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_radio.h"
#endif
#include "wardrive.h"
#include "wardrive_upload.h"
#include "bluejay.h"
#include "personal_theme.h"
#include "notebook.h"
#include "vendor_registry.h"
#include "background_radio.h"
#include "ble_lab.h"
#include "recon.h"
#include "node_mode.h"
#include "usb_drive.h"
#include "board_pins.h"
#include "flash_budget.h"
#if BOARD_HAS_MIC
#include "voice_recorder.h"
#endif
#include <lvgl.h>
#include <esp_timer.h>
#include <esp_ota_ops.h>
#include <LittleFS.h>
#ifdef BOARD_WAVESHARE_P4_KNOB
static void printP4InstallLayout() {
  struct Entry { const char* label; esp_partition_type_t type; esp_partition_subtype_t subtype; uint32_t address, size; };
  constexpr Entry expected[] = {
    {"nvs", ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, 0x9000, 0x5000},
    {"otadata", ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_OTA, 0xe000, 0x2000},
    {"app0", ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, 0x10000, 0x600000},
    {"app1", ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, 0x610000, 0x600000},
    {"spiffs", ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, 0xc10000, 0x11f0000},
    {"cpbackup", ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x40), 0x1e00000, 0x200000},
  };
  bool matches = ESP.getFlashChipSize() == 0x2000000;
  for (const auto& entry : expected) {
    const auto* partition = esp_partition_find_first(entry.type, entry.subtype, entry.label);
    if (!partition || partition->address != entry.address || partition->size != entry.size) matches = false;
  }
  const auto* running = esp_ota_get_running_partition();
  const auto* boot = esp_ota_get_boot_partition();
  Serial.printf("P4_LAYOUT layout=%u revision=%u running=%u boot=%u\n", unsigned(matches),
                unsigned(ESP.getChipRevision()), unsigned(running ? running->address : 0),
                unsigned(boot ? boot->address : 0));
}
#endif
#if BOARD_HAS_STORAGE
#include <mbedtls/base64.h>
#endif
static String serialLine;
#ifndef BOARD_RADAR_LITE
SET_LOOP_TASK_STACK_SIZE(12288);
#endif
static bool serialOverflow=false;
static uint32_t lastHealth=0;
RTC_NOINIT_ATTR static volatile uint32_t captureTrace[2];
static constexpr uint32_t CAPTURE_TRACE_MAGIC=0xdd050001;
static uint32_t previousCaptureStage=0;
static void captureStage(uint32_t stage){captureTrace[0]=CAPTURE_TRACE_MAGIC;captureTrace[1]=stage;}
static bool serialBytes(const uint8_t* data,size_t length){
  size_t sent=0;uint32_t last=millis();
  while(sent<length){
    // Small writes with backpressure avoid the native USB driver's overflow
    // policy, which can discard already queued bytes during a stalled transfer.
    size_t room=Serial.availableForWrite();
    size_t n=room?Serial.write(data+sent,std::min<size_t>(128,std::min(room,length-sent))):0;
    if(n){sent+=n;last=millis();}else if(millis()-last>5000)return false;
    radioTransferTick();delay(1);
  }
  return true;
}
static lv_color_t* capturePixels=nullptr;
static int captureWidth=0,captureHeight=0;
static void (*panelFlush)(lv_disp_drv_t*,const lv_area_t*,lv_color_t*)=nullptr;
static void captureFlush(lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels){
  // Mirror the ordinary display refresh before a board driver swaps/reuses its
  // draw buffer. Do not create LVGL's temporary display/draw context on the stack.
  if(capturePixels && area->x1>=0 && area->y1>=0 && area->x2<captureWidth && area->y2<captureHeight){
    const int width=area->x2-area->x1+1;
    if(width>0)for(int y=area->y1;y<=area->y2;++y)
      memcpy(capturePixels+y*captureWidth+area->x1,pixels+(y-area->y1)*width,width*sizeof(lv_color_t));
  }
  panelFlush(driver,area,pixels);
}
static void screenshot(){
  // Finish pending partial refreshes before mirroring a complete frame.
  auto* display=lv_disp_get_default();
  lv_refr_now(display);
  captureWidth=lv_disp_get_hor_res(display);captureHeight=lv_disp_get_ver_res(display);
  const size_t bytes=size_t(captureWidth)*captureHeight*sizeof(lv_color_t);
  capturePixels=(lv_color_t*)ps_calloc(1,bytes);
  if(!capturePixels){Serial.println("SCREENSHOT_FAILED memory");return;}
  captureStage(1);RadioTransfer transfer;
  captureStage(2);panelFlush=display->driver->flush_cb;display->driver->flush_cb=captureFlush;
  _lv_inv_area(display,nullptr);lv_obj_invalidate(lv_scr_act());lv_refr_now(display);
  display->driver->flush_cb=panelFlush;
  // Reception continues while the mirrored pixels are streamed over USB.
  captureStage(3);
  const uint32_t crc=dragon::crc32((const uint8_t*)capturePixels,bytes)^0xffffffffu;
  Serial.printf("SCREENSHOT %u %u %u\n",captureWidth,captureHeight,unsigned(bytes));
  const bool complete=serialBytes((const uint8_t*)capturePixels,bytes);
  Serial.printf("\nSCREENSHOT_%s %08lx\n",complete?"END":"FAILED",crc);
  captureStage(4);free(capturePixels);capturePixels=nullptr;
  captureStage(5);captureStage(0);
}
static void health(){
  unsigned count=0;for(auto& c:contacts)if(c.used&&millis()-c.seen<30000)++count;
  Serial.printf("HEALTH uptime=%lu heap=%u psram=%u contacts=%u wifi=%lu ble=%lu alerts=%lu drops=%lu storage_drops=%lu malformed=%lu channel=%u phase=%s"
#if BOARD_HAS_STORAGE
    " sd=%s"
#elif defined(BOARD_RADAR_LITE)
    " storage=RADAR_ONLY"
#else
    " storage=FLASH"
#endif
    " audio=%u\n",
    millis(),ESP.getFreeHeap(),ESP.getFreePsram(),count,wifiFrames,bleFrames,alertTotal,queueDrops,storageDrops,malformedFrames,wifiChannel,radioEnabled?(blePhase?"BLE":"WIFI"):"IDLE",
#if BOARD_HAS_STORAGE
    sdReady?"OK":"MISSING",
#endif
    unsigned(audioStatus().mode));
  Serial.printf("DISPLAY %dx%d\n",lv_disp_get_hor_res(nullptr),lv_disp_get_ver_res(nullptr));
  Serial.printf("RUNTIME reset=%d stack_free=%u capture_previous=%lu\n",esp_reset_reason(),unsigned(uxTaskGetStackHighWaterMark(nullptr)),previousCaptureStage);
  Serial.printf("RADIO_STATS capacity=%u queue_high=%u batch_us=%lu lag_ms=%lu evictions=%lu cache_hits=%lu cache_misses=%lu active_ble=%u pool=%u handled=%lu late=%lu long_batches=%lu\n",unsigned(MAX_CONTACTS),radioQueueHigh,radioMaxBatchUs,radioMaxLagMs,contactEvictions,contactCacheHits,contactCacheMisses,activeBle,radioPoolSize(),radioHandled,radioLateHandled,radioLongBatches);
  if(batteryPercent()>=0)Serial.printf("BATTERY %d%% %s\n",batteryPercent(),batteryCharging()?"charging":"discharging");
}
static uint32_t loopLastUs[6]{},loopMaxUs[6]{};
static void command(const String& c){
#ifdef BOARD_ESP_MOSAICO
  if(c=="mosaico status"||c=="touch status"){extern void mosaicoHardwareStatus();mosaicoHardwareStatus();return;}
#endif
#ifdef BOARD_WAVESHARE_C5_169
  if(c=="c5 status"||c=="touch status"){extern void c5HardwareStatus();c5HardwareStatus();return;}
  if(c.startsWith("touch inject ")){int x,y,pressed;char extra;if(sscanf(c.c_str(),"touch inject %d %d %d %c",&x,&y,&pressed,&extra)==3&&x>=0&&x<SCREEN_RES&&y>=0&&y<SCREEN_HEIGHT&&(pressed==0||pressed==1)){extern void testTouch(int,int,bool);testTouch(x,y,pressed);Serial.println("TOUCH_INJECT_OK");}else Serial.println("TOUCH_INJECT_ERROR");return;}
#endif
  // USB drive mode (P4 Knob): its own commands, and no card commands while the PC has the card.
  if(usbDriveCommand(c))return;
  if(bluejayBusy()&&c!="status"&&c!="scan status"&&c!="memory status"&&c!="loop diagnostics"&&c!="screen bluejay"&&c!="ui status"&&c!="touch status"&&c!="amoled status"&&!c.startsWith("bluejay ")){
    Serial.println("BLUEJAY_BUSY close BlueJay first: bluejay close");return;
  }
#if BOARD_RADIO_AP_SURVEY_ONLY
  if(nodeBusy()&&!nodeAllowsCommand(c)){Serial.println("NODE_BUSY stop the node first: node stop");return;}
  if(c.startsWith("radio chip mode ")){
    const String value=c.substring(16);
    const unsigned mode=value=="both"?0:value=="wifi"?1:value=="ble"?2:3;
    if(!p4RadarSetScanMode(mode))Serial.println("P4RADIO_ERROR unsupported mode or save failed");
    else {Serial.printf("P4RADIO_MODE %u\n",unsigned(p4RadarScanMode()));p4CoprocStatus();}
    return;
  }
  if(c=="pause"||c=="resume"){
    if(c=="resume"&&radioStandby()){
      Serial.println("RADIO_STANDBY return to the radar to scan");
    }else{
      setRadio(c=="resume");
      p4CoprocStatus();
    }
    return;
  }
  if(c=="capture on"||c.startsWith("tool start ")||c.startsWith("recipe ")){
    Serial.println("RECON_ERROR this P4 radio tool requires unsupported frame access");
    return;
  }
#endif
  if(badusbCommand(c))return;
  if(badusbStatus().running&&c!="status"){Serial.println("BADUSB_BUSY stop the script first");return;}
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B) || defined(BOARD_WAVESHARE_P4_KNOB)
  // The removable card is the deliberate credential-editing surface. Do not
  // expose its secrets through generic Web Serial/USB file previews or dumps.
  if(c.startsWith("get ")){String path=c.substring(4);path.toLowerCase();
    // FAT is case-insensitive and can expose 8.3 aliases; protect the extension
    // as well as the long filename, including staging/backup variants.
    if(path.indexOf(".cfg")>=0){Serial.println("FILE_ERROR private configuration; edit on the SD card");return;}
  }
#endif
  // A wardriving node owns both radios until it is stopped. Only node commands, the
  // clock, a restart and read-only queries answer; the wardrive commands do not.
  if(nodeBusy()&&!nodeAllowsCommand(c)){Serial.println("NODE_BUSY stop the node first: node stop");return;}
  if(wardriveUploadCommand(c))return;
  if(wardriveUploadBusy()&&c!="status"&&c!="memory status"&&c!="ui status"&&c!="screen wardrive-upload"){
    Serial.println("UPLOAD_BUSY cancel or wait for the upload to finish");return;
  }
  if(wardriveCommand(c))return;
  if(wardriveBusy()&&c!="status"&&c!="scan status"&&c!="memory status"&&c!="loop diagnostics"&&c!="screen wardrive"&&c!="ui status"&&c!="touch status"&&c!="amoled status"){
    Serial.println("WARDRIVE_BUSY stop wardriving and wait for SD save first");return;
  }
  if(bluejayCommand(c))return;
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(c=="install layout"){printP4InstallLayout();return;}
#endif
  if(nodeCommand(c))return;
  if(personalThemeCommand(c))return;
#ifdef BOARD_WAVESHARE_185B
  if(sdMaintenanceCommand(c))return;
#endif
  if(c=="system restart"){
    // A running node resumes after the restart, so it does not block one.
    if(stopwatch.running||(reconOwnsRadio()&&!nodeBusy())||bleLabOwnsRadio()||reconStorageBusy()){Serial.println("SYSTEM_ERROR stop timing and radio sessions first");return;}
    Serial.println("SYSTEM_RESTARTING");Serial.flush();delay(50);ESP.restart();return;
  }
  if(c=="scan status"){Serial.printf("SCAN_STATUS enabled=%u ble_ms=%lu wifi_ms=%lu mode=%u lab=%u hunt=%d priority_channel=%u",radioEnabled,bleListenMs,wifiListenMs,unsigned(reconMode()),bleLabOwnsRadio()||reconOwnsRadio(),trackedContact,channelLock);for(unsigned i=1;i<=11;++i)Serial.printf(" ch%u=%lu",i,channelDwellMs[i]);Serial.printf(" standby=%u adv_frames=%lu adv_mismatch=%lu\n",radioStandby(),advertisedFrames,advertisedMismatch);return;}
  if(c=="radar signal"){radarSignalStatus();return;}
  if(c=="radar near"||c.startsWith("radar near ")){if(!nearbyCommand(c))Serial.println("NEAR_ERROR radar near [on|off|level -85..-55]");return;}
  if(c=="memory status"){auto* app=esp_ota_get_running_partition();size_t size=ESP.getSketchSize(),slot=app?app->size:0;Serial.printf("MEMORY flash=%u app=%u slot=%u app_free=%u reserve_percent=%u legacy_used=%u legacy_total=%u heap=%u psram=%u\n",ESP.getFlashChipSize(),unsigned(size),unsigned(slot),unsigned(slot>=size?slot-size:0),dragon::FlashReservePercent,LittleFS.usedBytes(),LittleFS.totalBytes(),ESP.getFreeHeap(),ESP.getFreePsram());return;}
#ifdef BOARD_GUITION_185_BETA
  if(c=="display hardware"){extern void guitionDisplayDiagnostics();guitionDisplayDiagnostics();return;}
#endif
  if(c=="loop diagnostics"){const char* names[]={"board","radio","history","audio","ui","badge"};for(int i=0;i<6;++i)Serial.printf("LOOP_TIMING %s last_us=%lu max_us=%lu\n",names[i],loopLastUs[i],loopMaxUs[i]);Serial.println("LOOP_END");return;}
#ifdef BOARD_RADAR_LITE
  // Only locally operable Lite pages and timing controls are added here. Radio
  // ownership, audio, badge upload and full touch menus remain unavailable.
  const bool allowed=c=="badge info"||c=="status"||c=="contacts"||c=="selftest"||c=="screenshot"||c=="ui status"||c=="radar status"||c=="display status"||c=="axon status"||c=="traffic status"||c=="detector status"||c=="alerts status"||c=="visits status";
  const bool timing=c.startsWith("time ")||c=="clock status"||c=="clock hardware"||c.startsWith("clock offset ")||c=="orientation status"||c=="stopwatch status"||c=="stopwatch laps"||c=="stopwatch start"||c=="stopwatch pause"||c=="stopwatch reset"||c=="stopwatch lap"||c=="stopwatch finish";
  const bool page=c=="screen radar"||c=="screen clock"||c=="screen stopwatch"||c=="screen signals"||c=="screen diagnostics"||c=="screen startup"||c=="screen node"||c=="screen modes"||c=="screen badusb";
#ifdef BOARD_M5DIAL
  const bool dial=c.startsWith("dial ")||c=="tone settings"||c=="tone stop"||c.startsWith("tone level ")||c.startsWith("tone config ")||c.startsWith("tone play ")||c.startsWith("radar theme ")||c=="clock diagnostics"||c=="touch status"||c=="rotary status"||c=="screen menu"||c=="screen tools"||c=="screen settings";
#else
  const bool dial=false;
#endif
  if(!allowed&&!timing&&!page&&!dial){Serial.println("LITE_LIMITED no touch menus, badge, audio or radio controls");return;}
#endif
  if(c.startsWith("vendor ")){uint8_t mac[6];unsigned v[6];char tail;if(sscanf(c.c_str(),"vendor %2x:%2x:%2x:%2x:%2x:%2x %c",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&tail)==6){for(unsigned i=0;i<6;++i)mac[i]=v[i];auto* name=dragon::registeredVendor(mac);Serial.printf("REGISTRY_VENDOR %s\n",name?name:"No universal registry match");}else Serial.println("REGISTRY_ERROR address");return;}
#if BOARD_HAS_STORAGE
  if(c=="resources status"){sdResourcesStatus();return;}
#endif
  if(c=="registry status"){
#ifdef BOARD_WAVESHARE_185B
    Serial.printf("REGISTRY entries=%u bits=24,28,36 source=SD_IEEE_MA_L_M_S fallback=unresolved ble_labels=%lu\n",dragon::vendorRegistryCount(),(unsigned long)sdResourceBleLabelCount());
#else
    Serial.printf("REGISTRY entries=%u bits=24 source=IEEE_MA_L\n",dragon::vendorRegistryCount());
#endif
    return;}
#ifndef BOARD_RADAR_LITE
  if(notebookCommand(c))return;
#endif
#ifdef BOARD_CHAIN_CAPTAIN
  if(chainCommand(c))return;
#endif
  if(reconCommand(c) || bleLabCommand(c) || badgeCommand(c) || wearableCommand(c) || detectorCommand(c) || audioCommand(c) || uiCommand(c))return;
  if(c=="status"){health();Serial.printf("SESSION %s\n",sessionPath.c_str());}
  else if(c=="selftest")runSelfTests();
#ifdef BOARD_XIAO_ROUND
  else if(c=="touch status"){extern void xiaoTouchStatus();xiaoTouchStatus();}
#endif
#if defined(BOARD_AMOLED_175) || defined(BOARD_AMOLED_175C) || defined(BOARD_WAVESHARE_206)
  else if(c=="touch status"||c=="amoled status"){extern void amoledHardwareStatus();amoledHardwareStatus();}
#endif
#ifdef BOARD_AMOLED_175C
  else if(c=="amoled sleep test"){uiAmoled175cSleep(15);}
#endif
#ifdef BOARD_WAVESHARE_185B
  else if(c=="touch status"||c=="185b status"){extern void waveshare185bDiagnostics();waveshare185bDiagnostics();}
#endif
#ifdef BOARD_WAVESHARE_143C
  else if(c=="display hardware"||c=="touch status"||c=="143c status"){extern void waveshare143cHardwareStatus();waveshare143cHardwareStatus();}
#endif
#ifdef BOARD_STOPWATCH
  else if(c=="touch status"){extern void stopwatchTouchStatus();stopwatchTouchStatus();}
  else if(c.startsWith("touch inject ")){int x,y,pressed;char extra;if(sscanf(c.c_str(),"touch inject %d %d %d %c",&x,&y,&pressed,&extra)==3&&x>=0&&x<466&&y>=0&&y<466&&(pressed==0||pressed==1)){extern void testTouch(int,int,bool);testTouch(x,y,pressed);Serial.println("TOUCH_INJECT_OK");}else Serial.println("TOUCH_INJECT_ERROR");}
#endif
#ifdef BOARD_CROWPANEL_21
  else if(c=="touch status"||c=="rotary status"){extern void crowInputStatus();crowInputStatus();}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  else if(c=="p4 status"||c=="touch status"||c=="rotary status"||c=="amoled status"){extern void p4KnobStatus();p4KnobStatus();}
  else if(c=="p4 sleep test"){uiAmoled175cSleep(15);}
  else if(c=="radio chip status"||c=="p4 radio status"){p4CoprocStatus();}
  else if(c=="radio chip probe"){p4CoprocCommand(false);}
  else if(c=="radio chip recover"){
    if(const char* reason=p4TransportRestartBlock())Serial.printf("P4RADIO_ERROR %s\n",reason);
    else p4RestartFailedTransport();
  }
  else if(c=="radio chip install"){p4CoprocCommand(true);}
  else if(c=="system download"){extern void p4KnobDownloadMode();p4KnobDownloadMode();}
  else if(c.startsWith("touch inject ")){int x,y,pressed;char extra;if(sscanf(c.c_str(),"touch inject %d %d %d %c",&x,&y,&pressed,&extra)==3&&x>=0&&x<SCREEN_RES&&y>=0&&y<SCREEN_RES&&(pressed==0||pressed==1)){extern void testTouch(int,int,bool);testTouch(x,y,pressed);Serial.println("TOUCH_INJECT_OK");}else Serial.println("TOUCH_INJECT_ERROR");}
#endif
#ifdef BOARD_WATCHER
  else if(c=="watcher sleep test"){extern bool watcherSleep(unsigned);if(!watcherSleep(5))Serial.println("SLEEP_ERROR busy");}
  else if(c=="watcher audio"){extern void watcherAudioDiagnostics();watcherAudioDiagnostics();}
  else if(c=="watcher touch recover"){extern void watcherRecoverTouch();watcherRecoverTouch();}
  else if(c=="watcher status"||c=="touch status"||c=="rotary status"){extern void watcherInputStatus();watcherInputStatus();}
  else if(c.startsWith("touch inject ")){int x,y,pressed;char extra;if(sscanf(c.c_str(),"touch inject %d %d %d %c",&x,&y,&pressed,&extra)==3&&x>=0&&x<412&&y>=0&&y<412&&(pressed==0||pressed==1)){extern void testTouch(int,int,bool);testTouch(x,y,pressed);Serial.println("TOUCH_INJECT_OK");}else Serial.println("TOUCH_INJECT_ERROR");}
#endif
  else if(c=="pause")Serial.println("RADIO_ALWAYS_ON select an explicit Waveshare radio mode instead");
  else if(c=="resume")setRadio(true);
  else if(c=="record")audioRecord();
  else if(c=="stop"){audioStop();
#if BOARD_HAS_MIC
    voiceRecordStop();voicePlayStop(); // the recording still saves in the background
#endif
  }
  else if(c.startsWith("screen "))uiShow(c.substring(7));
  else if(c=="audio status"){auto a=audioStatus();Serial.printf("AUDIO mode=%u seconds=%lu peak=%u volume=%u file=%s\n",unsigned(a.mode),a.seconds,a.peak,a.volume,a.message);}
  else if(c.startsWith("volume "))audioVolume(c.substring(7).toInt());
#if BOARD_HAS_STORAGE
  else if(c.startsWith("ls ") && sdReady){xSemaphoreTake(sdMutex,portMAX_DELAY);File dir=CardFS.open(c.substring(3));File f=dir.openNextFile();for(int i=0;f&&i<128;++i){Serial.printf("%s %u %s\n",f.isDirectory()?"DIR":"FILE",unsigned(f.size()),f.path());f.close();f=dir.openNextFile();}f.close();dir.close();xSemaphoreGive(sdMutex);}
  else if(c.startsWith("put ") && sdReady){
    int split=c.lastIndexOf(' ');String path=c.substring(4,split);long total=c.substring(split+1).toInt();
    if(split<5 || total<=0 || total>16*1024*1024 || path.indexOf("..")>=0 || (!path.startsWith("/music/")&&!path.startsWith("/dragon/"))){Serial.println("PUT_ERROR invalid path or length");return;}
    if(audioStatus().mode==AudioMode::Recording || audioStatus().mode==AudioMode::Playing){Serial.println("PUT_ERROR stop audio first");return;}
    // Staged as <path>.put.part, a name only put writes: a copy left by a reset
    // mid-transfer is overwritten. Another writer's <path>.part still blocks.
    const String part=path+".put.part";
    xSemaphoreTake(sdMutex,portMAX_DELAY);bool exists=CardFS.exists(path)||CardFS.exists(path+".part");File file;if(!exists)file=CardFS.open(part,FILE_WRITE);xSemaphoreGive(sdMutex);
    if(!file){Serial.println("PUT_ERROR file exists or cannot open");return;}
    RadioTransfer transfer;uint8_t buffer[1024];size_t written=0;uint32_t last=millis(),ack=last;
    bool ok=serialBytes((const uint8_t*)"PUT_READY\n",10);
    // Native USB may drop unchecked writes when its TX queue is full. Use
    // backpressure and repeat the cumulative offset so a missed ACK cannot
    // deadlock the host and device while both wait for the next block.
    auto acknowledge=[&](){char line[32];int n=snprintf(line,sizeof(line),"PUT_ACK %u\n",unsigned(written));ack=millis();return serialBytes((const uint8_t*)line,n);};
    while(ok&&written<size_t(total)&&millis()-last<5000){
      int available=Serial.available();
      if(available){
        size_t n=Serial.readBytes(buffer,std::min<size_t>(sizeof(buffer),std::min<size_t>(available,total-written)));
        if(n){xSemaphoreTake(sdMutex,portMAX_DELAY);size_t result=file.write(buffer,n);xSemaphoreGive(sdMutex);
          if(result!=n){ok=false;break;}written+=n;last=millis();ok=acknowledge();}
      }else if(millis()-ack>=250)ok=acknowledge();
      radioTransferTick();delay(1);
    }
    xSemaphoreTake(sdMutex,portMAX_DELAY);file.close();ok=ok&&written==size_t(total);if(ok)ok=CardFS.rename(part,path);if(!ok)CardFS.remove(part);xSemaphoreGive(sdMutex);
    char result[100];int n=snprintf(result,sizeof(result),ok?"PUT_OK\n":"PUT_ERROR incomplete transfer received=%u expected=%u\n",unsigned(written),unsigned(total));serialBytes((const uint8_t*)result,n);
  }
  else if(c.startsWith("get framed ") && sdReady){
    const String path=c.substring(11);
    if(!path.startsWith("/")||path.indexOf("..")>=0||path.length()>96||reconStorageBusy()||wardriveBusy()||nodeBusy()){Serial.println("DD_FILE_ERROR busy or invalid path");return;}
    xSemaphoreTake(sdMutex,portMAX_DELAY);File file=CardFS.open(path);xSemaphoreGive(sdMutex);
    if(!file||file.isDirectory()){file.close();Serial.println("DD_FILE_ERROR not found");return;}
    RadioTransfer transfer;const size_t expected=file.size();Serial.printf("DD_FILE_BEGIN %u base64\n",unsigned(expected));
    uint8_t raw[192],encoded[257];size_t offset=0;uint32_t crc=0xffffffffu;bool ok=true;
    while(offset<expected){xSemaphoreTake(sdMutex,portMAX_DELAY);size_t n=file.read(raw,std::min(sizeof(raw),expected-offset));xSemaphoreGive(sdMutex);
      if(!n){ok=false;break;}size_t length=0;
      if(mbedtls_base64_encode(encoded,sizeof(encoded),&length,raw,n)){ok=false;break;}
      char header[40];int headerLength=snprintf(header,sizeof(header),"DD_FILE_DATA %u ",unsigned(offset));
      ok=headerLength>0&&serialBytes((const uint8_t*)header,headerLength)&&serialBytes(encoded,length)&&serialBytes((const uint8_t*)"\n",1);
      if(!ok)break;crc=dragon::crc32(raw,n,crc);offset+=n;
    }
    xSemaphoreTake(sdMutex,portMAX_DELAY);file.close();xSemaphoreGive(sdMutex);
    if(ok&&offset==expected)Serial.printf("DD_FILE_END %u %08lx\n",unsigned(offset),static_cast<unsigned long>(crc^0xffffffffu));
    else Serial.printf("DD_FILE_ERROR incomplete %u of %u\n",unsigned(offset),unsigned(expected));
  }
  else if(c.startsWith("get ") && sdReady){
    xSemaphoreTake(sdMutex,portMAX_DELAY);File file=CardFS.open(c.substring(4));xSemaphoreGive(sdMutex);
    if(!file||file.isDirectory()){Serial.println("GET_ERROR");return;}RadioTransfer transfer;size_t remaining=file.size();Serial.printf("FILE_BYTES %u\n",unsigned(remaining));uint8_t data[1024];
    while(remaining){xSemaphoreTake(sdMutex,portMAX_DELAY);size_t n=file.read(data,std::min(sizeof(data),remaining));xSemaphoreGive(sdMutex);if(!n||!serialBytes(data,n))break;remaining-=n;}xSemaphoreTake(sdMutex,portMAX_DELAY);file.close();xSemaphoreGive(sdMutex);Serial.println("\nFILE_END");
  }
#endif
  else if(c.startsWith("play "))audioPlay(c.substring(5));
#if BOARD_HAS_STORAGE
  else if(c=="capture on")setCapture(true);
  else if(c=="capture off")setCapture(false);
#endif
  else if(c=="contacts"){for(auto& d:contacts)if(d.used){char mac[18];macText(d.mac,mac);Serial.printf("%s %s %d %s [%s] %s\n",d.ble?"BLE":"WIFI",mac,d.rssi,d.name,dragon::familyName(d.match.family),d.match.evidence);}}
  else if(c=="screenshot")screenshot();
  else Serial.println("Commands: status, contacts, selftest, resume, screen radar, screenshot"
#if BOARD_HAS_STORAGE
    ", ls /, get /path, get framed /path, capture on|off"
#elif !defined(BOARD_RADAR_LITE)
    ", screen files, screen captures, tool status, lab status"
#endif
  );
}
void setup(){
  // Before Serial: decide USB serial (normal) or one-shot keyboard mode.
  dragon::badusb::bootMode();
  // The native USB CDC default is only 256 bytes. Reserve room before begin()
  // so flash writes cannot overflow incoming, acknowledged image chunks.
  // Assert the Dial power latch before startup delays or allocations.
#ifdef BOARD_M5DIAL
  pinMode(DIAL_HOLD,OUTPUT);digitalWrite(DIAL_HOLD,HIGH);
#endif
  Serial.setRxBufferSize(4096);
#if !defined(BOARD_WAVESHARE_P4_KNOB) && !defined(BOARD_ESP_MOSAICO)
  Serial.setTxBufferSize(2048);  // TinyUSB CDC (P4 Knob) has a fixed transmit FIFO
#endif
  Serial.begin(115200);
#ifdef BOARD_WAVESHARE_C5_169
  Serial.setTxTimeoutMs(1);
#endif
  delay(500);Serial.println("DRAGON DETECTOR " DRAGON_VERSION " / " BOARD_NAME " / boot");
  previousCaptureStage=captureTrace[0]==CAPTURE_TRACE_MAGIC?captureTrace[1]:0;
  Serial.printf("PREVIOUS_CAPTURE stage=%lu reset=%d\n",previousCaptureStage,esp_reset_reason());captureStage(0);
  Serial.printf("Flash=%u PSRAM=%u reset=%d\n",ESP.getFlashChipSize(),ESP.getPsramSize(),esp_reset_reason());
#if defined(BOARD_M5DIAL)
  constexpr unsigned minimumPsram=0;
#elif defined(BOARD_RADAR_LITE)
  constexpr unsigned minimumPsram=2*1024*1024;
#else
  constexpr unsigned minimumPsram=4*1024*1024;
#endif
  if(ESP.getPsramSize()<minimumPsram){Serial.println("FATAL: insufficient PSRAM for board profile");while(true)delay(100);}
  contacts.data=(Contact*)
#ifdef BOARD_M5DIAL
    malloc(MAX_CONTACTS*sizeof(Contact));
#else
    ps_malloc(MAX_CONTACTS*sizeof(Contact));
#endif
  if(!contacts.data){Serial.println("FATAL: contact storage allocation failed");while(true)delay(100);}
  for(size_t i=0;i<MAX_CONTACTS;++i)new(&contacts[i]) Contact{};
  runSelfTests();boardBegin();personalThemeBegin();uiBegin();wearableBegin();
#ifdef BOARD_WAVESHARE_P4_KNOB
  lv_refr_now(nullptr);
  storageBegin();radioBegin();p4TransportBootWindow();
#endif
  uint32_t at=millis();while(millis()-at<1600){uiLoop();delay(5);}
#ifndef BOARD_WAVESHARE_P4_KNOB
  storageBegin();
#endif
  sdResourcesBegin();badgeInit();audioBegin();detectorBegin();notebookBegin();
#ifndef BOARD_RADAR_LITE
  if(!dragon::vendorRegistryBegin())Serial.println(
#ifdef BOARD_WAVESHARE_185B
    "REGISTRY labels unavailable: install SD lookup pack and restart; radar detection remains active"
#else
    "REGISTRY unavailable: PSRAM allocation or integrity check"
#endif
  );
#endif
#ifdef BOARD_CROWPANEL_21
  extern void crowInputStatus();crowInputStatus();
#endif
#ifndef BOARD_WAVESHARE_P4_KNOB
  radioBegin();
#endif
  bleLabBegin();reconBegin();wardriveBegin();wardriveUploadBegin();bluejayBegin();nodeBegin();badusbBegin();Serial.println("DRAGON READY");health();
  if(badusbKeyboardMode())uiShow("badusb");
}
void loop(){
  badusbLoop();
  uint32_t stamp=micros();auto measured=[&](int i){uint32_t end=micros();loopLastUs[i]=end-stamp;loopMaxUs[i]=std::max(loopMaxUs[i],loopLastUs[i]);stamp=end;};
  // LC76G command/reply exchanges span short cooperative waits. Other I2C
  // slaves must remain quiet until the reply has been consumed. Radios and SD
  // still run during these waits; touch IRQs stay latched for the next UI pass.
  if(!wardriveI2cBusy())boardLoop();wardriveLoop();wardriveUploadLoop();nodeLoop();usbDriveLoop();
  // A wardrive owns the radios and SD writer. Suspend unrelated analysis,
  // history writes, alerts and badge traffic until finalization completes.
  const bool quiet=!wardriveBusy()&&!wardriveUploadBusy()&&!nodeBusy(); // a node does nothing but act as a node
  if(quiet){bleLabLoop();reconLoop();}measured(0);
  radioLoop();measured(1);
  if(quiet){storageLoop();detectorLoop();}measured(2);
  if(quiet)audioLoop();measured(3);
  if(!wardriveI2cBusy())uiLoop();measured(4);
  // A radar frame is the longest step of the loop. Empty what arrived during
  // it now instead of one whole pass later; the time is booked under "radio".
  radioDrain();{uint32_t end=micros();loopLastUs[1]+=end-stamp;loopMaxUs[1]=std::max(loopMaxUs[1],loopLastUs[1]);stamp=end;}
  if(quiet)badgeLoop();measured(5);
  if(!wardriveI2cBusy()){
  while(Serial.available()){char c=Serial.read();if(c=='\n'){serialLine.trim();if(serialOverflow)Serial.println("COMMAND_ERROR too long");else command(serialLine);serialLine="";serialOverflow=false;}else if(serialLine.length()<1200)serialLine+=c;else serialOverflow=true;}
  if(millis()-lastHealth>10000){lastHealth=millis();health();}
  }
  delay(2);
}
