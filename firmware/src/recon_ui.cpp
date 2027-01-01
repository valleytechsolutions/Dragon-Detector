#include "recon_internal.h"
#ifndef BOARD_RADAR_LITE
#include "app.h"
#include "ui_theme.h"
#include "ble_lab.h"
#include "portal.h"
#include "csi_monitor.h"
#include "network_tools.h"
#include "missions.h"
#include "recipes.h"
#include "wardrive.h"
#include "wardrive_upload.h"
#include "bluejay.h"
#include "node_mode.h"
#include <lvgl.h>
#include "lab_ui_scale.h"
using namespace dragon;
using namespace dragon::tx;
using namespace dragon::toolkit;
namespace {
using namespace dragon::labui;
enum View {Modes,Tools,WifiTools,BleTools,Networks,Stations,Confirm,Running,Capture,Library,FileDetail,Statistics,Probes,Filters,Portal,Csi,Network,NetworkProfiles,Missions,Recipes,Attacks,Wardrive,Uploads,GpsSetup,Bluejay};
View requested=Modes;bool pageRequested=false;
View view=Modes;lv_obj_t* root=nullptr;lv_obj_t* body=nullptr;lv_obj_t* info=nullptr;
bool redraw=true;uint32_t updated=0;
#ifndef BOARD_ESP_MOSAICO
AttackMode chosen=AttackMode::Beacon;
View networkReturn=WifiTools;
void sessionTime(char* out,size_t capacity,uint32_t now){
 if(!status.active){strlcpy(out,"Stopped",capacity);return;}
 const uint32_t elapsed=(now-status.started)/1000;
 if(!status.durationSeconds)snprintf(out,capacity,"Elapsed: %lus",static_cast<unsigned long>(elapsed));
 else snprintf(out,capacity,"%us remaining",status.durationSeconds>elapsed?unsigned(status.durationSeconds-elapsed):0);
}
#endif
#if BOARD_HAS_GPS
bool wardriveExitRequested=false;
lv_obj_t *driveTime=nullptr,*driveWifi=nullptr,*driveBle=nullptr,*driveGps=nullptr,*driveRows=nullptr,*driveSd=nullptr,*driveNotice=nullptr;
bool driveWasRunning=false,driveWasBusy=false,driveWasFailed=false;
lv_obj_t *bluejayGps=nullptr,*bluejayCount=nullptr,*bluejayLast=nullptr,*bluejayNotice=nullptr;
bool bluejayWasFixed=false,bluejayWasPresent=false;uint32_t bluejayWasCount=0;
#ifdef BOARD_WAVESHARE_185B
bool toolsWardriveAvailable=false;
bool gpsMenuInputReleased(){for(auto* input=lv_indev_get_next(nullptr);input;input=lv_indev_get_next(input))if(input->proc.state==LV_INDEV_STATE_PRESSED)return false;return true;}
#endif
#endif
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
lv_obj_t *uploadMessage=nullptr,*uploadFile=nullptr,*uploadProgress=nullptr,*uploadCounts=nullptr,*uploadConfig=nullptr;
bool uploadWasBusy=false,uploadWasCancelling=false;
lv_obj_t* gpsSetupStatus=nullptr;
bool gpsClockPending=false;uint32_t gpsClockRequestedAt=0;
char gpsSetupMessage[120]="Battery power is needed to retain time while USB is unplugged.";
#ifdef BOARD_GPS_UART
dragon::gpsuart::Config gpsSetupRendered;
#endif
#endif
char fileNames[32][48]{};size_t fileSizes[32]{};unsigned fileCount=0,fileIndex=0;
// Copy keys into the row model. A live scan can reuse the cache slot before tap.
uint8_t apKeys[ApCapacity][6]{},clientKeys[ClientCapacity][6]{};unsigned apRows=0,clientRows=0;
void action(lv_event_t*);void updateStatus();void csiRefresh();
lv_obj_t* text(lv_obj_t* parent,const String& s,int x,int y,int w=326,uint32_t color=uiColors().ink,const lv_font_t* font=font18()){auto* l=lv_label_create(parent);dragon::labui::pos(l,x,y);dragon::labui::width(l,w);lv_obj_set_style_text_font(l,uiFont(font),0);lv_obj_set_style_text_color(l,lv_color_hex(color),0);lv_label_set_text(l,s.c_str());return l;}
lv_obj_t* btn(lv_obj_t* parent,const char* s,int x,int y,int w,int h,int id){auto* b=lv_btn_create(parent);dragon::labui::pos(b,x,y);dragon::labui::size(b,w,h);lv_obj_set_style_bg_color(b,lv_color_hex(uiColors().surface),0);lv_obj_set_style_border_width(b,1,0);lv_obj_set_style_border_color(b,lv_color_hex(uiColors().border),0);lv_obj_set_style_pad_all(b,dragon::labui::px(10),0);lv_obj_set_style_radius(b,uiAscii()?0:dragon::labui::px(12),0);lv_obj_set_style_shadow_width(b,0,0);lv_obj_add_event_cb(b,action,LV_EVENT_CLICKED,(void*)(intptr_t)id);if(!*s)return b;auto* l=lv_label_create(b);lv_label_set_text(l,s);lv_obj_set_style_text_font(l,uiFont(font18()),0);lv_obj_center(l);return b;}
void row(const char* title,const char* detail,unsigned i,int id){auto* b=btn(body,"",0,i*70,338,64,id);auto* heading=text(b,title,0,-1,308,uiColors().ink,font18());auto* description=text(b,detail,0,24,308,uiColors().muted,font14());
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_set_style_pad_ver(b,5,0);
  for(auto* label:{heading,description}){lv_label_set_long_mode(label,LV_LABEL_LONG_DOT);lv_obj_set_height(label,lv_font_get_line_height(lv_obj_get_style_text_font(label,LV_PART_MAIN)));}
#elif defined(BOARD_WAVESHARE_C5_169)
  lv_obj_set_y(b,i*50);lv_obj_set_height(b,46);lv_obj_set_style_pad_all(b,4,0);
  lv_obj_set_pos(heading,0,0);lv_obj_set_pos(description,0,21);
  lv_obj_set_height(heading,18);lv_obj_set_height(description,16);
  lv_label_set_long_mode(heading,LV_LABEL_LONG_DOT);lv_label_set_long_mode(description,LV_LABEL_LONG_DOT);
#endif
}
bool inputIdle(){for(auto* input=lv_indev_get_next(nullptr);input;input=lv_indev_get_next(input))if(input->proc.state==LV_INDEV_STATE_PRESSED)return false;return true;}
// "Survey / select network" switches to Wi-Fi survey (every Wi-Fi contact on
// the radar) only while its Networks and Stations views are open; leaving
// returns the mode that was set before, unless something else changed it.
// A recording capture keeps its mode and keeps recording; the lists then come
// from what it hears. A paused radar stays paused: the lists come from the
// alert-free survey listen.
bool surveyModeOwned=false,surveyRadio=true,surveyListenOwned=false;ReconMode surveyPrevious=ReconMode::Radar;
void surveyRestore(){if(surveyListenOwned){surveyListenOwned=false;radioSurveyListen(false);}if(!surveyModeOwned)return;if(reconMode()==ReconMode::Wifi){if(!reconSetMode(surveyPrevious))return;if(!surveyRadio)setRadio(false);}surveyModeOwned=false;}
void change(View v){if(view==Running&&v!=Running)stop();if(view==Csi&&v!=Csi)csiSurvey(false);if(v!=Networks&&v!=Stations)surveyRestore();view=v;redraw=true;}
// Room motion picks its own network on its own screen: a passive list, Auto,
// last used, and Next when a network gives no motion data. Nothing here sets
// the attack target, a Hunt, a Watch rule or the radar channel lock.
CsiNetwork csiRows[8];unsigned csiCount=0;uint32_t csiShownKey=0,csiListedAt=0;bool csiShownActive=false,csiShownNoData=false;int csiScroll=0;
uint32_t csiKey(const CsiNetwork* r,unsigned n){uint32_t sum=n;for(unsigned i=0;i<n;++i){uint32_t h=2166136261u^unsigned(r[i].evidence)^(r[i].last<<4);for(uint8_t b:r[i].mac)h=(h^b)*16777619u;sum+=h;}return sum;}
lv_obj_t* fit(lv_obj_t* l){lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);lv_obj_set_height(l,lv_font_get_line_height(lv_obj_get_style_text_font(l,LV_PART_MAIN)));return l;}
void csiButton(const String& s,int x,int y,int w,int id){auto* b=btn(body,"",x,y,w,42,id);auto* l=fit(text(b,s,0,0,w-24,uiColors().ink,font18()));lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(l);}
String csiName(const char* name,uint8_t channel){if(*name)return displayName(name);return String("Hidden CH ")+channel;}
void drawCsi(){csiShownActive=csiActive();csiShownNoData=csiNoData();csiListedAt=millis();
 if(csiShownActive){csiButton("CHANGE NETWORK",0,0,164,87);csiButton("STOP",174,0,164,54);
  char next[33];if(!csiShownNoData)csiButton("RECALIBRATE",0,50,334,53);else if(csiNextName(next,sizeof(next)))csiButton(String("TRY NEXT: ")+displayName(next),0,50,334,88);else csiButton("CHANGE NETWORK",0,50,334,87);
  info=text(body,"",3,104,327,uiColors().ink,font16());updateStatus();return;}
 csiSurvey(true);csiCount=csiNetworks(csiRows,8);csiShownKey=csiKey(csiRows,csiCount);
 // Only Wi-Fi survey hops on the lock alone; Dragon radar keeps sweeping every
 // channel with extra dwell on the locked one.
 const bool locked=radioEnabled&&channelLock&&reconRadio()==1;char lockNote[150]="";
 if(locked)snprintf(lockNote,sizeof(lockNote),"Only CH %u is listed: the radar is locked to it by Channel monitor or a Hunt. Clear the lock or stop the Hunt to list every channel.",channelLock);
 int last=-1;for(unsigned i=0;i<csiCount;++i)if(csiRows[i].last&&csiRows[i].evidence!=dragon::csi::Evidence::NoData)last=i;
 if(last>=0){csiButton("AUTO",0,0,104,52);csiButton(String("LAST: ")+csiName(csiRows[last].name,csiRows[last].channel),114,0,224,89);}else csiButton("AUTO: BEST NETWORK",0,0,334,52);
 text(body,csiMessage(),3,50,327,uiColors().muted,font14());
 for(unsigned i=0;i<csiCount;++i){auto& r=csiRows[i];char detail[64];snprintf(detail,sizeof(detail),"CH %u / %d dBm%s%s",r.channel,r.rssi,r.evidence==dragon::csi::Evidence::Ofdm?" / motion data seen":r.evidence==dragon::csi::Evidence::NoData?" / no motion data":"",r.last?" / last used":"");
  auto* b=btn(body,"",0,96+i*70,338,64,3000+i);fit(text(b,csiName(r.name,r.channel),0,-1,308,uiColors().ink,font18()));fit(text(b,detail,0,24,308,uiColors().muted,font14()));}
 if(!csiCount)text(body,radioStandby()?"Leave clock or timer to list networks.":radioEnabled&&reconRadio()==2?"This radio mode hears BLE only. Pick Dragon radar or Wi-Fi survey in Modes to list networks.":locked?lockNote:!radioEnabled&&!radioSurveyListening()?"Another radio tool is running. Stop it to list networks.":"Listening for nearby networks...\nThe list fills in a few seconds.",3,96,327,uiColors().ink,font16());
 else text(body,String("Networks that gave motion data first, then strongest signal. Set the detector down, then tap. Choosing one transmits nothing and sets no Hunt or Watch.")+(radioSurveyListening()?" The radar stays paused while you choose.":"")+(locked?String("\n")+lockNote:String()),3,96+csiCount*70,327,uiColors().muted,font14());
 if(csiScroll){lv_obj_update_layout(body);lv_obj_scroll_to_y(body,csiScroll,LV_ANIM_OFF);csiScroll=0;}
}
// Rebuild at most every 3 s and never under a finger: a rebuild deletes the
// pressed button. A run starting or stopping only waits for the touch to end.
void csiRefresh(){if(!inputIdle())return;
 if(csiActive()!=csiShownActive){redraw=true;return;}
 if(csiShownActive){if(csiNoData()!=csiShownNoData&&millis()-csiListedAt>=3000)redraw=true;return;}
 if(millis()-csiListedAt<3000)return;CsiNetwork r[8];unsigned n=csiNetworks(r,8);
 if(csiKey(r,n)!=csiShownKey){csiScroll=body?lv_obj_get_scroll_y(body):0;redraw=true;}else csiListedAt=millis();}
#if BOARD_HAS_GPS
void updateWardrive(){
  auto s=wardriveSnapshot();
  if(s.running!=driveWasRunning||s.busy!=driveWasBusy||s.failed!=driveWasFailed){redraw=true;return;}
  auto set=[](lv_obj_t* label,const char* value){if(label&&strcmp(lv_label_get_text(label),value))lv_label_set_text(label,value);};
  char line[160];uint32_t seconds=s.elapsedMs/1000;
  snprintf(line,sizeof(line),"%s  %02lu:%02lu:%02lu",s.running?"SCANNING":s.busy?"SAVING":s.failed?"ERROR":"READY",seconds/3600,seconds/60%60,seconds%60);set(driveTime,line);
  snprintf(line,sizeof(line),"%lu",s.seenWifi);set(driveWifi,line);snprintf(line,sizeof(line),"%lu",s.seenBle);set(driveBle,line);
  snprintf(line,sizeof(line),"GPS %s  /  %u satellites",s.fixed?"FIX":s.present?"WAITING":"NO DATA",s.satellites);set(driveGps,line);
  snprintf(line,sizeof(line),"Located rows: Wi-Fi %lu  /  BLE %lu",s.wifi,s.ble);set(driveRows,line);
  snprintf(line,sizeof(line),"SD %llu KB  /  queue %lu B\nDropped %lu  /  late %lu",(unsigned long long)(s.bytes/1024),s.queued,s.drops,s.late);set(driveSd,line);
  set(driveNotice,s.failed?s.message:s.busy?(s.running?(s.fixed?"Saving GPS-tagged observations":"Waiting for GPS: located rows paused"):"Finishing file; keep the SD card inserted"):s.message);
}
void drawWardrive(){
  auto s=wardriveSnapshot();driveWasRunning=s.running;driveWasBusy=s.busy;driveWasFailed=s.failed;
  auto centered=[&](const char* value,int x,int y,int w,const lv_font_t* font,uint32_t color){auto* l=text(root,value,x,y,w,color,font);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_clear_flag(l,LV_OBJ_FLAG_CLICKABLE);return l;};
  centered("WARDRIVE",75,45,316,font26(),uiColors().accent);
  driveTime=centered("",65,84,336,font18(),uiColors().ink);
  for(unsigned i=0;i<2;++i){
    auto* panel=lv_obj_create(root);dragon::labui::pos(panel,68+i*172,121);dragon::labui::size(panel,158,98);
    lv_obj_set_style_bg_color(panel,lv_color_hex(uiColors().surface),0);lv_obj_set_style_border_color(panel,lv_color_hex(uiColors().border),0);
    lv_obj_set_style_radius(panel,dragon::labui::px(12),0);lv_obj_clear_flag(panel,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    centered(i?"BLE":"WiFi",68+i*172,133,158,font18(),uiColors().muted);
    auto* count=centered("0",68+i*172,162,158,font26(),uiColors().ink);if(i)driveBle=count;else driveWifi=count;
  }
  driveGps=centered("",55,232,356,font18(),uiColors().accent);
  driveRows=centered("",45,261,376,font16(),uiColors().ink);
  driveSd=centered("",65,287,336,font14(),uiColors().muted);
  driveNotice=centered("",65,329,336,font14(),uiColors().ink);
  auto* end=btn(root,s.running?"END & RETURN TO MENU":s.busy?"SAVING...":"START WARDRIVE",92,365,282,44,s.running?72:71);
  lv_obj_set_style_text_font(lv_obj_get_child(end,0),uiFont(font16()),0);
  if((s.busy&&!s.running)||(!s.busy&&!wardriveAvailable()))lv_obj_add_state(end,LV_STATE_DISABLED);
  if(!s.busy){
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
    auto* gps=btn(root,"GPS",138,414,48,30,81);lv_obj_set_style_text_font(lv_obj_get_child(gps,0),uiFont(font14()),0);
    auto* uploads=btn(root,"UPLOADS",192,414,82,30,75);lv_obj_set_style_text_font(lv_obj_get_child(uploads,0),uiFont(font14()),0);
    auto* menu=btn(root,"MENU",280,414,48,30,74);lv_obj_set_style_text_font(lv_obj_get_child(menu,0),uiFont(font14()),0);
#else
    btn(root,"MENU",183,424,100,28,74);
#endif
  }
  updateWardrive();redraw=false;updated=millis();
}
void updateBluejay(){
  auto s=bluejaySnapshot();
  if(s.fixed!=bluejayWasFixed||s.count!=bluejayWasCount){redraw=true;return;}
  bluejayWasPresent=s.present;
  auto set=[](lv_obj_t* label,const char* value){if(label&&strcmp(lv_label_get_text(label),value))lv_label_set_text(label,value);};
  char line[160];
  snprintf(line,sizeof(line),"GPS %s  /  %u satellites",s.fixed?"FIX":s.present?"WAITING":"NO DATA",s.satellites);set(bluejayGps,line);
  snprintf(line,sizeof(line),"Sightings: %lu",(unsigned long)s.count);set(bluejayCount,line);
  snprintf(line,sizeof(line),"Last: %s",s.lastUtc[0]?s.lastUtc:"(none)");set(bluejayLast,line);
  set(bluejayNotice,s.message);
}
void drawBluejay(){
  auto s=bluejaySnapshot();bluejayWasFixed=s.fixed;bluejayWasPresent=s.present;bluejayWasCount=s.count;
  auto centered=[&](const char* value,int x,int y,int w,const lv_font_t* font,uint32_t color){auto* l=text(root,value,x,y,w,color,font);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);lv_obj_clear_flag(l,LV_OBJ_FLAG_CLICKABLE);return l;};
  centered("BLUEJAY",75,45,316,font26(),uiColors().accent);
  centered("Manual ALPR / Flock GPS log",55,84,356,font16(),uiColors().muted);
  bluejayGps=centered("",55,140,356,font18(),uiColors().accent);
  bluejayCount=centered("",65,180,336,font26(),uiColors().ink);
  bluejayLast=centered("",45,230,376,font16(),uiColors().ink);
  bluejayNotice=centered("",45,270,376,font14(),uiColors().muted);
  auto* log=btn(root,"LOG SIGHTING",92,330,282,48,90);
  lv_obj_set_style_text_font(lv_obj_get_child(log,0),uiFont(font18()),0);
  if(!s.fixed)lv_obj_add_state(log,LV_STATE_DISABLED);
  btn(root,"CLEAR",92,388,130,36,91);
  btn(root,"MENU",244,388,130,36,92);
  updateBluejay();redraw=false;updated=millis();
}
#endif
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
void updateGpsSetup(){
#ifdef BOARD_GPS_UART
  auto c=gpsExternalConfig();if(c.enabled!=gpsSetupRendered.enabled||c.rx!=gpsSetupRendered.rx||c.baud!=gpsSetupRendered.baud){redraw=true;return;}
#endif
  auto s=wardriveSnapshot();char line[160];
  if(gpsClockPending){
    // Touch callbacks may arrive while LC76G owns the shared I2C bus.
    // Wait for a free transaction slot instead of making the user tap again.
    if(s.fixed&&!wardriveI2cBusy()){
      gpsClockPending=false;strlcpy(gpsSetupMessage,wardriveSyncClock()?"Clock saved to RTC from a fresh GPS fix.":"RTC write failed; clock sync was not confirmed.",sizeof(gpsSetupMessage));
    }else if(millis()-gpsClockRequestedAt>=5000){gpsClockPending=false;strlcpy(gpsSetupMessage,"Clock not changed: waiting for a fresh GPS fix.",sizeof(gpsSetupMessage));}
  }
  snprintf(line,sizeof(line),"%s / %u satellites\n%s",s.fixed?"GPS FIX":s.present?"GPS DATA":"NO GPS DATA",s.satellites,gpsSetupMessage);
  if(gpsSetupStatus&&strcmp(lv_label_get_text(gpsSetupStatus),line))lv_label_set_text(gpsSetupStatus,line);
}
void drawGpsSetup(){
  auto centered=[&](const char* value,int y,int width,const lv_font_t* font){auto* l=text(root,value,(466-width)/2,y,width,uiColors().ink,font);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);return l;};
  centered("GPS SETUP",46,320,font26());
#ifdef BOARD_GPS_UART
  auto c=gpsExternalConfig();gpsSetupRendered=c;char line[120];
  btn(root,c.enabled?"EXTERNAL GPS: ON":"EXTERNAL GPS: OFF",83,91,300,44,82);
#ifdef BOARD_WAVESHARE_185B
  centered("UART RX GPIO44 / fixed connector",154,350,font16());
#elif defined(BOARD_AMOLED_216)
  centered("UART RX GPIO44 / UART pads",154,350,font16());
#else
  snprintf(line,sizeof(line),"RX GPIO%d / header pin %u",c.rx,dragon::gpsuart::headerPin(c.rx));btn(root,line,83,145,300,44,83);
#endif
  snprintf(line,sizeof(line),"BAUD %lu",(unsigned long)c.baud);btn(root,line,83,199,300,44,84);
#ifdef BOARD_WAVESHARE_185B
  centered("GPS TX to RX44; common GND\nJ8 power and UART: 3.3 V only\nGPS RX unused; not a 5 V Grove port",254,350,font14());
#else
  snprintf(line,sizeof(line),"GPS TX to GPIO%d; common GND\n3.3 V signal only; GPS RX unconnected\nPower module at its rated voltage",c.rx);centered(line,254,350,font14());
#endif
#else
  centered("BUILT-IN LC76G",100,330,font18());
  centered("Onboard GPS over I2C\nConnect the GPS antenna\nA fresh fix can restore an unset clock",157,330,font16());
#endif
  gpsSetupStatus=centered("",310,330,font14());dragon::labui::height(gpsSetupStatus,64);lv_label_set_long_mode(gpsSetupStatus,LV_LABEL_LONG_DOT);
  auto* sync=btn(root,"SYNC CLOCK FROM GPS",95,378,276,38,85);lv_obj_set_style_text_font(lv_obj_get_child(sync,0),uiFont(font16()),0);
  btn(root,"BACK",183,422,100,30,74);updateGpsSetup();redraw=false;updated=millis();
}
void updateUploads(){
  auto s=wardriveUploadSnapshot();if(s.busy!=uploadWasBusy||s.cancelling!=uploadWasCancelling){redraw=true;return;}
  auto set=[](lv_obj_t* label,const char* value){if(label&&strcmp(lv_label_get_text(label),value))lv_label_set_text(label,value);};
  char line[192];set(uploadMessage,s.message);set(uploadFile,s.file);
  snprintf(line,sizeof(line),"%s  %lu / %lu KB",s.service,(unsigned long)(s.sent/1024),(unsigned long)(s.size/1024));set(uploadProgress,line);
  snprintf(line,sizeof(line),"Accepted %lu  /  queued %lu\nSkipped %lu  /  failed %lu",s.accepted,s.pending,s.skipped,s.failed);set(uploadCounts,line);
  snprintf(line,sizeof(line),"SD keys: WiGLE %s  /  WDGoWars %s",s.wigleConfigured?"set":"missing",s.wdgConfigured?"set":"missing");set(uploadConfig,line);
}
void drawUploads(){
  auto s=wardriveUploadSnapshot();uploadWasBusy=s.busy;uploadWasCancelling=s.cancelling;
  auto centered=[&](const char* value,int y,int width,const lv_font_t* font,uint32_t color){auto* l=text(root,value,(466-width)/2,y,width,color,font);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);return l;};
  centered("WARDRIVE UPLOADS",48,350,font26(),uiColors().accent);
  uploadMessage=centered("",94,320,font16(),uiColors().ink);dragon::labui::height(uploadMessage,63);lv_label_set_long_mode(uploadMessage,LV_LABEL_LONG_DOT);
  uploadFile=centered("",162,320,font14(),uiColors().muted);dragon::labui::height(uploadFile,22);lv_label_set_long_mode(uploadFile,LV_LABEL_LONG_DOT);
  uploadProgress=centered("",192,320,font18(),uiColors().accent);
  uploadCounts=centered("",224,330,font16(),uiColors().ink);
  uploadConfig=centered("",272,350,font14(),uiColors().muted);
  if(s.busy){auto* cancel=btn(root,s.cancelling?"CANCELLING...":"CANCEL UPLOAD",105,351,256,48,79);if(s.cancelling)lv_obj_add_state(cancel,LV_STATE_DISABLED);}
  else{
    btn(root,"WiGLE",68,306,158,44,76);btn(root,"WDGoWars",240,306,158,44,77);
    auto* check=btn(root,"CHECK JOBS",88,361,142,38,78);lv_obj_set_style_text_font(lv_obj_get_child(check,0),uiFont(font14()),0);
    auto* retry=btn(root,"RETRY UNCLEAR",238,361,142,38,80);lv_obj_set_style_text_font(lv_obj_get_child(retry,0),uiFont(font14()),0);
    btn(root,"BACK",183,420,100,32,70);
  }
  updateUploads();redraw=false;updated=millis();
}
#endif
void updateStatus(){if(view==Csi)csiRefresh();if(!info)return;char line[520];if(view==Wardrive){wardriveStatus(line,sizeof(line));}else if(view==Recipes){recipeStatus(line,sizeof(line));}else if(view==Missions){missionStatus(line,sizeof(line));}else if(view==Network){networkStatus(line,sizeof(line),true);}else if(view==Csi){csiStatus(line,sizeof(line));}else if(view==Portal){portalStatus(line,sizeof(line),true);}else if(view==Statistics){snprintf(line,sizeof(line),"PASSIVE WI-FI OBSERVATIONS\n\nFrames: %lu   Retries: %lu\nBeacons: %lu   Probes: %lu\nDisconnects: %lu\nEAPOL: %lu   Protected: %lu\nPwnagotchi: %lu   Detections: %lu\n\nEAPOL key-message candidates\nM1 %lu  M2 %lu  M3 %lu  M4 %lu\nCounts do not prove a complete\nhandshake. Export PCAP to inspect.",counters.frames,counters.retries,counters.beacons,counters.probes,counters.disconnect,counters.eapol,counters.protectedFrames,counters.peers,counters.detections,counters.keyMessages[1],counters.keyMessages[2],counters.keyMessages[3],counters.keyMessages[4]);}
#ifndef BOARD_ESP_MOSAICO
 else if(view==Running){char timing[64];sessionTime(timing,sizeof(timing),millis());if(attackDefinitions[unsigned(status.attack)].ble)snprintf(line,sizeof(line),"%s\n\n%s\n\n%s\nStarts accepted: %lu   Errors: %lu\n\nHost starts, not RF packet counts.\nEffect requires receiver verification.",attackDefinitions[unsigned(status.attack)].name,status.message,timing,status.accepted,status.errors);else snprintf(line,sizeof(line),"%s\n\n%s\n\n%s\nAccepted: %lu   Errors: %lu\nAuth replies: %lu   EAPOL: %lu\n\nAccepted = driver accepted.\nEffect requires receiver verification.",attackDefinitions[unsigned(status.attack)].name,status.message,timing,status.accepted,status.errors,status.responses,status.eapol);}
#endif
 else{snprintf(line,sizeof(line),"%s\n\n%s\n%lu records / %u KB\n\n%s\nStorage: %s",status.recording?"RECORDING":status.saving?"SAVING":"CAPTURE IDLE",status.message,status.records,unsigned(status.bytes/1024),bleLabStorageOnCard()?"64 KB queue / 32 MB SD segments.\nStop finalizes automatically.":"RAM capture / Stop then Save.",bleLabStorageName());}if(strcmp(lv_label_get_text(info),line))lv_label_set_text(info,line);}
#ifndef BOARD_ESP_MOSAICO
void drawRunning(){
 dragon::labui::height(body,214);
 info=text(body,"",3,0,327);updateStatus();
 btn(root,"STOP NOW",109,340,248,48,33);
}
#endif
void draw(){
 lv_obj_clean(root);info=nullptr;lv_obj_set_style_bg_color(root,lv_color_hex(uiColors().bg),0);
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 uploadMessage=uploadFile=uploadProgress=uploadCounts=uploadConfig=nullptr;
 gpsSetupStatus=nullptr;
 if(view==Uploads){body=nullptr;drawUploads();return;}
 if(view==GpsSetup){body=nullptr;drawGpsSetup();return;}
#endif
#if BOARD_HAS_GPS
 driveTime=driveWifi=driveBle=driveGps=driveRows=driveSd=driveNotice=nullptr;
 bluejayGps=bluejayCount=bluejayLast=bluejayNotice=nullptr;
 if(view==Wardrive){body=nullptr;drawWardrive();return;}
 if(view==Bluejay){body=nullptr;drawBluejay();return;}
#endif
#ifdef BOARD_ESP_MOSAICO
 const char* titles[]={
   "MISSION MODES","RADIO TOOLKIT","","","NETWORK SURVEY","OBSERVED CLIENTS","","",
   "CAPTURE STUDIO","CAPTURE LIBRARY","SAVED CAPTURE","WI-FI ANALYSIS","PROBE REQUESTS",
   "CAPTURE FILTERS","","ROOM MOTION","NETWORK TOOLS","SAVED NETWORKS","RECON SESSIONS",
   "","","GPS WARDRIVE","WARDRIVE UPLOADS","GPS SETUP","BLUEJAY"
 };
#else
 const char* titles[]={"MISSION MODES","RADIO TOOLKIT","WI-FI ATTACKS","BLE ATTACKS","SELECT NETWORK","SELECT CLIENT","REVIEW TEST","LIVE SESSION","CAPTURE STUDIO","CAPTURE LIBRARY","SAVED CAPTURE","WI-FI ANALYSIS","PROBE REQUESTS","CAPTURE FILTERS","PORTAL LAB","ROOM MOTION","NETWORK TOOLS","SAVED NETWORKS","RECON SESSIONS","RECON RECIPES","ATTACKS","GPS WARDRIVE","WARDRIVE UPLOADS","GPS SETUP","BLUEJAY"};
#endif
 auto* heading=text(root,titles[view],63,40,340,uiColors().accent,font26());lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);
 auto* subtitle=text(root,reconModes[unsigned(reconMode())].name,70,78,326,uiColors().muted,font16());lv_obj_set_style_text_align(subtitle,LV_TEXT_ALIGN_CENTER,0);
 body=lv_obj_create(root);dragon::labui::pos(body,57,110);dragon::labui::size(body,352,274);lv_obj_set_style_bg_opa(body,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(body,0,0);lv_obj_set_style_pad_all(body,0,0);
 btn(root,"HOME",123,397,102,42,1);btn(root,view==Modes?"TOOLS":"BACK",239,397,102,42,2);
 unsigned n=0;
 if(view==Modes){row(NodeBiscuitName,"Biscuit wardriving node / Wi-Fi",n++,7120);row(NodeJcmkName,"JCMK wardriving node / Wi-Fi + BLE",n++,7121);for(unsigned i=0;i<unsigned(ReconMode::Count);++i){
#ifdef BOARD_ESP_MOSAICO
 if(i==unsigned(ReconMode::BleActive))continue;
#endif
 row(reconModes[i].name,reconModes[i].detail,n++,100+i);}row("Foxhunt a target","Choose a radar contact / live signal graph",n++,12);
#ifdef BOARD_ESP_MOSAICO
 row("BLE Lab","Bluetooth discovery",n++,13);
 row("Radio toolkit","Passive surveys and capture files",n++,14);
#else
 row("BLE Lab","GATT discovery / profile emulation",n++,13);
 row("Radio toolkit","Wi-Fi + BLE tests / capture files",n++,14);
#endif
 }
#ifndef BOARD_ESP_MOSAICO
 else if(view==Attacks){row("Wi-Fi attacks",target.hasAp?"Selected network / choose a test":"Select a scanned network / choose a test",n++,20);row("BLE attacks","Pairing advertisements / start and stop",n++,21);row("Radio toolkit","Capture / recon sessions / network tools",n++,14);}
#endif
 else if(view==Tools){
#if BOARD_HAS_GPS
#ifdef BOARD_WAVESHARE_185B
 toolsWardriveAvailable=wardriveAvailable();
#endif
 if(wardriveAvailable())row("GPS wardrive","WiFi + BLE / GPS-tagged SD / WiGLE",n++,70);
 if(bluejayAvailable())row("BlueJay","Manual ALPR / Flock GPS sightings / SD CSV",n++,93);
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 row("GPS setup","Receiver settings / restore clock from GPS",n++,81);
#endif
#endif
#ifndef BOARD_ESP_MOSAICO
 row("Recon recipes","Reviewed steps / timed runs / web editor",n++,67);row("Recon sessions","Persistent observations / RCN1 export",n++,63);row("Connected network","Saved profiles / IP tools / local ping scan",n++,55);row("Room motion","Still detector / tap a nearby network",n++,51);row("Portal / KARMA lab","Local AP / captured probe SSID / timed",n++,47);row("Wi-Fi statistics","Frames / EAPOL / PMKID / SAE",n++,40);row("Probe-request inventory","Requested SSIDs / signal / age",n++,41);row("Wi-Fi attacks","Select target and rate",n++,20);row("BLE attacks","Interactive pairing-advertisement tests",n++,21);row("Survey / select network","Passive AP + associated-client inventory",n++,22);row("Capture studio","Wi-Fi PCAP / raw BLE advertisement CSV",n++,23);row("Saved captures","Inspect files / download over USB",n++,24);row("Channel monitor","Channel activity and manual channel lock",n++,25);}
#else
 row("Recon sessions","Persistent observations",n++,63);
 row("Connected network","Saved Wi-Fi profiles",n++,55);
 row("Room motion","Still detector / tap a nearby network",n++,51);
 row("Wi-Fi statistics","Observed frames and disconnects",n++,40);
 row("Probe-request inventory","Requested SSIDs / signal / age",n++,41);
 row("Network survey","Passive AP and associated-client inventory",n++,22);
 row("Capture studio","Wi-Fi PCAP / BLE advertisements",n++,23);
 row("Saved captures","Inspect files / download over USB",n++,24);
 row("Channel monitor","Channel activity and manual channel lock",n++,25);
 }
#endif
#ifndef BOARD_ESP_MOSAICO
 else if(view==WifiTools||view==BleTools){if(view==WifiTools){char title[64],detail[90];if(target.hasAp){char mac[18];displayMac(target.bssid,mac);snprintf(title,sizeof(title),"Network: %.20s",*target.ssid?displayName(target.ssid).c_str():"Hidden SSID");snprintf(detail,sizeof(detail),"%s / CH%u / tap to change",mac,target.channel);}else{strlcpy(title,"Select scanned network",sizeof(title));strlcpy(detail,"Choose an AP from the live Wi-Fi survey",sizeof(detail));}row(title,detail,n++,22);}else row("Find My Beeper","Choose a tracker / request one beep",n++,69);for(unsigned i=0;i<unsigned(AttackMode::Count);++i){auto& d=attackDefinitions[i];if(d.ble!=(view==BleTools))continue;row(d.name,d.needsClient?"Needs AP + observed client":d.needsAp?"Needs a recently observed AP":d.ble?bleTimingDescription(AttackMode(i)):"Own source / configured lab SSID",n++,200+i);}}
#endif
 else if(view==Networks){row("Save Wi-Fi survey","Snapshot to SD when mounted / internal otherwise",n++,73);apRows=0;int order[ApCapacity];unsigned count=0;for(unsigned i=0;aps&&i<ApCapacity;++i)if(aps[i].used&&millis()-aps[i].seen<30000)order[count++]=i;
 for(unsigned i=1;i<count;++i){int x=order[i],j=i;while(j&&aps[order[j-1]].rssi<aps[x].rssi){order[j]=order[j-1];--j;}order[j]=x;}
 row("Refresh list","Wait a complete channel sweep, then refresh",n++,22);
 for(unsigned j=0;j<count;++j){auto& a=aps[order[j]];char mac[18],detail[80];displayMac(a.mac,mac);snprintf(detail,sizeof(detail),"%s / CH%u / %d dBm",mac,a.channel,a.rssi);memcpy(apKeys[apRows],a.mac,6);row(*a.name?displayName(a.name).c_str():"Hidden SSID",detail,n++,1000+apRows++);}
 if(!count)text(body,"Listening for AP beacons...",0,155);
 }else if(view==Stations){clientRows=0;
#ifdef BOARD_ESP_MOSAICO
  row("Capture studio","Record observed traffic",n++,26);
#else
  row("Use AP / all its clients","AP-directed test; no individual client selected",n++,26);
#endif
  row("Refresh clients","Only clients observed on this AP are shown",n++,27);for(unsigned i=0;clients&&i<ClientCapacity;++i){auto& c=clients[i];if(!c.used||memcmp(c.ap,target.bssid,6)||millis()-c.seen>=30000)continue;char mac[18],detail[80];displayMac(c.mac,mac);snprintf(detail,sizeof(detail),"%d dBm / %lu frames",c.rssi,c.packets);memcpy(clientKeys[clientRows],c.mac,6);row(mac,detail,n++,2000+clientRows++);}}
#ifndef BOARD_ESP_MOSAICO
 else if(view==Confirm){auto& d=attackDefinitions[unsigned(chosen)];String summary=d.name;summary+="\n\n";const String lifetime="Until stopped";
 if(d.ble){summary+="BLE advertisement test\n";if(chosen==AttackMode::IBeacon){auto& v=reconIBeacon();char uuid[37];ibeacon::uuidText(v,uuid);summary+=String(uuid)+"\nMajor "+v.major+" / Minor "+v.minor+"\nMeasured power "+int(v.power)+" dBm\n";}summary+=lifetime+"\n";summary+=bleFixedTiming(chosen)?String("Mode timing\n")+bleTimingDescription(chosen):String(bleRate)+" payload refreshes/sec\n"+bleTimingDescription(chosen);summary+="\n\nHome or Stop ends transmission.";text(body,summary,3,0,327);if(!bleFixedTiming(chosen))btn(body,"RATE",45,310,248,40,29);btn(body,"START TEST",30,366,278,48,32);}
 else{char mac[18],client[18];displayMac(target.bssid,mac);displayMac(target.client,client);summary+=String(target.ssid)+"\nAP: "+(target.hasAp?mac:"own lab source")+"\nClient: "+(target.hasClient?client:"AP scope / not selected")+"\nCH "+target.channel+" / destination CH "+target.destinationChannel+"\n\n"+lifetime+" / "+rate+" frames/sec\n\nHome or Stop ends transmission.";text(body,summary,3,0,327);int y=360;btn(body,"NETWORK",0,y,164,40,22);btn(body,"CLIENT",174,y,164,40,27);btn(body,"RATE",0,y+48,338,40,29);btn(body,"CHANNEL",0,y+96,164,40,30);btn(body,"CSA CHANNEL",174,y+96,164,40,31);btn(body,"START TEST",30,y+152,278,48,32);}}
 else if(view==Running)drawRunning();
#endif
 else if(view==Capture){info=text(body,"",3,0,327);updateStatus();btn(body,"FILTERS",80,248,178,36,42);btn(body,"WI-FI RECORD",0,290,164,44,34);btn(body,"BLE RECORD",174,290,164,44,35);btn(body,"STOP",0,342,164,44,36);btn(body,"SAVE",174,342,164,44,37);btn(body,"SAVED FILES",0,394,164,44,24);btn(body,"DISCARD",174,394,164,44,38);}
 else if(view==Statistics){info=text(body,"",3,0,327,uiColors().ink,font16());updateStatus();btn(body,"PROBE INVENTORY",15,280,308,42,41);}
 else if(view==Probes){row("Refresh inventory","Requested networks are not sender identity",n++,41);for(unsigned i=0;probes&&i<96;++i){auto& p=probes[i];if(!p.used)continue;char mac[18],ssid[33],detail[95];displayMac(p.mac,mac);safeText(ssid,sizeof(ssid),p.ssid,p.length);snprintf(detail,sizeof(detail),"%s / %d dBm / %lus",mac,p.rssi,(millis()-p.seen)/1000);row(p.length?displayName(ssid).c_str():"Wildcard probe",detail,n++,-1);}}
 else if(view==Filters){row(analysis::filterNames[unsigned(captureFilter)],"Tap to cycle packet type",n++,43);row(captureSelected?"Only selected AP":"All observed APs","Tap to switch capture scope",n++,44);row("Hop: all 11 channels","180 ms per channel",n++,45);row("Hop: 1 / 6 / 11","350 ms per channel",n++,46);text(body,"Filter and hop controls apply to Wi-Fi capture/survey. Select a fresh network for AP-only recording. Settings cannot change mid-recording.",4,n*70+5,326,uiColors().muted,font16());}
#ifndef BOARD_ESP_MOSAICO
 else if(view==Portal){info=text(body,"",3,0,327,uiColors().ink,font16());updateStatus();btn(body,"START 30 SECONDS",0,200,334,44,48);btn(body,"STOP PORTAL",0,252,334,44,49);btn(body,"SAVE SESSION LOG",0,304,334,44,50);text(body,"Choose the AP name, captured probe or custom HTML in web Radio tools. Default: Dragon-Lab, a clearly labeled test page.",4,366,326,uiColors().muted,font16());}
#endif
 else if(view==Csi)drawCsi();
#ifndef BOARD_ESP_MOSAICO
 else if(view==Recipes){info=text(body,"",3,0,327,uiColors().ink,font16());updateStatus();text(body,"Create and review recipes in the web Radio tools. No automatic startup. Home cancels a running recipe and restores the previous radio mode.",3,180,327,uiColors().muted,font16());btn(body,"STOP RECIPE",0,342,334,44,68);}
#endif
 else if(view==Missions){info=text(body,"",3,0,327,uiColors().ink,font16());updateStatus();btn(body,"START WI-FI",0,310,164,42,64);btn(body,"START BLE",174,310,164,42,65);btn(body,"STOP + SAVE",0,362,334,42,66);}
 else if(view==Network){btn(body,"SAVED NETWORKS",0,0,334,42,56);info=text(body,"",3,54,327,uiColors().ink,font16());updateStatus();btn(body,"PING GATEWAY",0,390,334,42,57);
#ifndef BOARD_ESP_MOSAICO
 btn(body,"SCAN LOCAL /24",0,440,334,42,58);
#endif
 btn(body,"STOP SCAN",0,490,334,42,59);btn(body,"SAVE RESULTS",0,540,334,42,60);btn(body,"DISCONNECT",0,590,334,42,61);btn(body,"CLEAR RESULTS",0,640,334,42,62);text(body,"Add profiles in the web Radio tools. Saved passwords remain on this device. No automatic connection at boot. Session limit: 15 minutes.",4,694,326,uiColors().muted,font16());}
 else if(view==NetworkProfiles){char names[8][33];unsigned slots[8];unsigned count=networkProfiles(names,slots,8);for(unsigned i=0;i<count;++i)row(names[i],"Tap to join / pauses radar until disconnect",n++,700+slots[i]);if(!count)text(body,"Add a network in the web flasher\'s Radio tools, then return here.",4,8);}
 else if(view==Library){fileCount=fileList(fileNames,fileSizes,32);for(unsigned i=0;i<fileCount;++i){char detail[80];snprintf(detail,sizeof(detail),"%u bytes / tap to inspect",unsigned(fileSizes[i]));row(fileNames[i],detail,n++,600+i);}if(!fileCount)text(body,"No saved captures.\nSD: Stop finalizes the file.\nRAM: Stop, then choose Save.\n\nDownloads are available in the\nGitHub flasher's Radio tools.",3,8);}
 else if(view==FileDetail){text(body,String(fileNames[fileIndex])+"\n\n"+unsigned(fileSizes[fileIndex])+" bytes\n\nUse Radio tools in the web flasher\nto download this capture over USB.\n\nWi-Fi: Radiotap PCAP.\nBLE: raw advertisement CSV.\nwigle- files: WiGLE CSV.",3,8);btn(body,"DELETE FILE",45,300,248,48,39);}
 redraw=false;updated=millis();
}
void action(lv_event_t* e){int id=(intptr_t)lv_event_get_user_data(e);
 if(wardriveUploadBusy()){if(id==79||id==1||id==2)wardriveUploadCancel();return;}
 if(wardriveBusy()&&id!=72){if(id==1||id==2)reconEndWardrive();return;}
 if(bluejayBusy()&&view==Bluejay&&id!=90&&id!=91&&id!=92&&id!=1&&id!=2)return;
 if(id==2&&view==Bluejay){bluejayClose();uiShow("menu");return;}
if(id==1){recipeStop();reconStop();bluejayClose();uiShow("radar");return;}
#ifndef BOARD_ESP_MOSAICO
 if(id==2){if(view==Modes)change(Tools);else if(view==Running){stop();change(Tools);}else if(view==Confirm)change(attackDefinitions[unsigned(chosen)].ble?BleTools:WifiTools);else if(view==WifiTools||view==BleTools)change(Attacks);else if(view==Attacks)uiShow("menu");else if(view==Capture||view==Library||view==Statistics||view==Probes||view==Filters||view==Portal||view==Csi||view==Network)change(Tools);else if(view==NetworkProfiles)change(Network);else if(view==Networks)change(networkReturn);else if(view==Stations)change(Confirm);else if(view==FileDetail)change(Library);else change(Modes);return;}
#else
  if(id==2){
   if(view==Modes)change(Tools);
   else if(view==Stations)change(Networks);
   else if(view==FileDetail)change(Library);
   else if(view==NetworkProfiles)change(Network);
   else if(view==Tools)change(Modes);
   else change(Tools);
   return;
 }
#endif
 // A mode picked here ends a running recipe without its restore replacing the pick.
 if(id>=100&&id<100+unsigned(ReconMode::Count)){const uint32_t was=reconModeChanges();if(reconSetMode(ReconMode(id-100))){if(reconModeChanges()!=was)recipeModeChosen();uiShow("radar");}return;}
#ifndef BOARD_ESP_MOSAICO
 if(id>=200&&id<200+unsigned(AttackMode::Count)){chosen=AttackMode(id-200);change(Confirm);return;}
#endif
#ifndef BOARD_ESP_MOSAICO
 if(id>=1000&&id<1000+int(apRows)){for(unsigned i=0;aps&&i<ApCapacity;++i)if(aps[i].used&&!memcmp(aps[i].mac,apKeys[id-1000],6)){if(selectAp(i))change(networkReturn);break;}return;}
 if(id>=2000&&id<2000+int(clientRows)){for(unsigned i=0;clients&&i<ClientCapacity;++i)if(clients[i].used&&!memcmp(clients[i].mac,clientKeys[id-2000],6)&&!memcmp(clients[i].ap,target.bssid,6)){if(selectClient(i))change(Confirm);break;}return;}
#else
 if(id>=1000&&id<1000+int(apRows)){
   for(unsigned i=0;aps&&i<ApCapacity;++i){
     if(aps[i].used&&!memcmp(aps[i].mac,apKeys[id-1000],6)){
       if(selectAp(i))change(Stations);
       break;
     }
   }
   return;
 }
#endif
 if(id>=3000&&id<3000+int(csiCount)){csiStartNetwork(csiRows[id-3000].mac);redraw=true;return;}
 if(id>=700&&id<708){networkConnect(id-700);change(Network);return;}
 if(id>=600&&id<600+int(fileCount)){fileIndex=id-600;change(FileDetail);return;}
 switch(id){
 case 12:uiShow("targets");break;case 13:reconStop();uiShow("lab");break;case 14:change(Tools);break;
 // BISCUIT NODE / JCMK Node: the node screen takes over; a refusal stays on Modes.
 case 7120:case 7121:{const NodeKind kind=id==7120?NodeKind::Biscuit:NodeKind::Jcmk;if(nodeStart(kind)){uiShow("node");break;}
   auto* box=uiMessageBox(root,nodeName(kind),*nodeError()?nodeError():"Could not start the node",nullptr,true);dragon::labui::width(box,330);lv_obj_center(box);break;}
 case 73:{char name[24];snprintf(name,sizeof(name),"survey-%08lx",esp_random());say(surveySave(name)?"Survey saved in /surveys":"Survey save failed");uiNotify("Wi-Fi survey",status.message,nullptr,false);break;}
#if BOARD_HAS_GPS
 case 70:
#ifdef BOARD_WAVESHARE_185B
   if(!wardriveBusy()&&!wardriveAvailable()){change(GpsSetup);break;}
#endif
   change(Wardrive);break;
 case 71:
#ifdef BOARD_WAVESHARE_185B
   if(!wardriveAvailable()){change(GpsSetup);break;}
#endif
   wardriveExitRequested=false;wardriveStart();redraw=true;break;
 case 72:reconEndWardrive();break;
 case 74:wardriveExitRequested=false;uiShow("menu");break;
 case 93:
#ifdef BOARD_WAVESHARE_185B
   if(!bluejayAvailable()){change(GpsSetup);break;}
#endif
   if(!bluejayOpen()){uiNotify("BlueJay unavailable",bluejaySnapshot().message,nullptr,false);break;}
   change(Bluejay);break;
 case 90:bluejayLog();redraw=true;break;
 case 91:{static const char* buttons[]={"Keep","Clear",""};auto* box=uiMessageBox(root,"Clear sightings?","Erase /dragon/bluejay/sightings.csv on the SD card?",buttons,true);dragon::labui::width(box,330);lv_obj_center(box);lv_obj_add_event_cb(box,[](lv_event_t* ev){auto* box=lv_event_get_current_target(ev);if(lv_msgbox_get_active_btn(box)==1)bluejayClear();lv_msgbox_close(box);redraw=true;},LV_EVENT_VALUE_CHANGED,nullptr);break;}
 case 92:bluejayClose();uiShow("menu");break;
#endif
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 case 75:change(Uploads);break;
 case 81:change(GpsSetup);break;
#ifdef BOARD_GPS_UART
 case 82:case 83:case 84:{auto c=gpsExternalConfig();
   if(id==82)c.enabled=!c.enabled;
   if(id==83)c.rx=dragon::gpsuart::Pins[(dragon::gpsuart::index(dragon::gpsuart::Pins,c.rx)+1)%dragon::gpsuart::PinCount];
   if(id==84)c.baud=dragon::gpsuart::Bauds[(dragon::gpsuart::index(dragon::gpsuart::Bauds,c.baud)+1)%dragon::gpsuart::BaudCount];
   strlcpy(gpsSetupMessage,gpsExternalConfigure(c)?"Saved. NMEA data enables Wardrive; RMC + GGA supplies GPS fixes.":"Cannot apply GPS settings; stop sessions and retry.",sizeof(gpsSetupMessage));redraw=true;break;}
#endif
 case 85:gpsClockPending=true;gpsClockRequestedAt=millis();strlcpy(gpsSetupMessage,"Waiting for a fresh GPS fix and free RTC bus...",sizeof(gpsSetupMessage));redraw=true;break;
 case 76:case 77:wardriveUploadStart(id==77);redraw=true;break;
 case 78:wardriveUploadStart(true,true);redraw=true;break;
 case 80:{static const char* buttons[]={"WiGLE","WDGoWars","Cancel",""};auto* box=uiMessageBox(root,"Retry uncertain upload?","Check the service first. A previous upload may have arrived even when its reply was lost.",buttons,true);dragon::labui::width(box,330);lv_obj_center(box);lv_obj_add_event_cb(box,[](lv_event_t* ev){auto* box=lv_event_get_current_target(ev);unsigned choice=lv_msgbox_get_active_btn(box);if(choice<2)wardriveUploadStart(choice==1,false,true);lv_msgbox_close(box);redraw=true;},LV_EVENT_VALUE_CHANGED,nullptr);break;}
#endif
#ifndef BOARD_ESP_MOSAICO
 case 69:reconStop();uiShow("findmy-beeper");break;
#endif
 #ifndef BOARD_ESP_MOSAICO
 case 20:change(WifiTools);break;case 21:change(BleTools);break;
#endif
 case 22:if(!reconOwnsRadio()&&!bleLabOwnsRadio()){
#ifndef BOARD_ESP_MOSAICO
 if(view!=Networks&&view!=Stations)networkReturn=view==Confirm?Confirm:WifiTools;
#endif
 const ReconMode before=reconMode();const bool listening=radioEnabled;if(!status.recording&&reconSetMode(ReconMode::Wifi)&&!surveyModeOwned&&before!=ReconMode::Wifi){surveyPrevious=before;surveyRadio=listening;surveyModeOwned=true;}change(Networks);if(!listening&&radioEnabled){setRadio(false);surveyListenOwned=radioSurveyListen(true);}}break;
 case 23:change(Capture);break;case 24:change(Library);break;case 25:uiShow("channels");break;
#ifndef BOARD_ESP_MOSAICO
 case 26:target.hasClient=false;change(Confirm);break;case 27:change(Stations);break;
 case 29:if(attackDefinitions[unsigned(chosen)].ble){if(!bleFixedTiming(chosen))bleRate=bleRate<2?2:bleRate<5?5:bleRate<10?10:1;redraw=true;break;}rate=rate<10?10:rate<25?25:rate<50?50:rate<100?100:1;redraw=true;break;
 case 30:if(!target.hasAp)target.channel=target.channel%11+1;redraw=true;break;
 case 31:target.destinationChannel=target.destinationChannel%11+1;redraw=true;break;
 case 32:start(chosen,true);change(Running);break;case 33:stop();break;
#else
 case 26:target.hasClient=false;change(Capture);break;
 case 27:change(Stations);break;
#endif
 case 34:captureStart(false);break;case 35:captureStart(true);break;case 36:captureStop();break;case 37:captureSave();break;
 #ifndef BOARD_ESP_MOSAICO
 case 67:change(Recipes);break;case 68:recipeStop();break;
#endif
 case 63:change(Missions);break;case 64:case 65:{char name[24];snprintf(name,sizeof(name),"session-%08lx",esp_random());missionStart(id==65,name);break;}case 66:missionStop();break;
 case 62:networkCommand("net clear");break;case 55:change(Network);break;case 56:change(NetworkProfiles);break;case 57:networkPingGateway();break;
#ifndef BOARD_ESP_MOSAICO
 case 58:networkScanLocal();break;
#endif
 case 59:networkCommand("net scan stop");break;case 60:networkSaveResults();break;case 61:networkStop();break;
 case 51:change(Csi);break;case 52:csiStartAuto();redraw=true;break;case 53:csiCommand("csi calibrate");break;case 54:csiStop();redraw=true;break;
 case 87:csiStop();redraw=true;break;case 88:csiStartNext();redraw=true;break;case 89:for(unsigned i=0;i<csiCount;++i)if(csiRows[i].last){csiStartNetwork(csiRows[i].mac);break;}redraw=true;break;
#ifndef BOARD_ESP_MOSAICO
 // The portal snapshots a 30 s run; the USB/recipe timed-test duration stays as set.
 case 47:change(Portal);break;case 48:{const uint16_t timed=seconds;seconds=30;portalStart();seconds=timed;break;}case 49:portalStop();break;case 50:portalCommand("portal save");break;
#endif
 case 40:change(Statistics);break;case 41:change(Probes);break;case 42:change(Filters);break;
 case 43:setCaptureFilter((unsigned(captureFilter)+1)%unsigned(analysis::Filter::Count),captureSelected);redraw=true;break;
 case 44:setCaptureFilter(unsigned(captureFilter),!captureSelected);redraw=true;break;
 case 45:reconCommand("recon hop 2047 180");break;case 46:reconCommand("recon hop 1057 350");break;
 case 39:{static const char* buttons[]={"Keep","Delete",""};auto* box=uiMessageBox(root,"Delete saved capture?",fileNames[fileIndex],buttons,true);dragon::labui::width(box,330);lv_obj_center(box);lv_obj_add_event_cb(box,[](lv_event_t* ev){auto* box=lv_event_get_current_target(ev);if(lv_msgbox_get_active_btn(box)==1){if(fileRemove(fileNames[fileIndex]))change(Library);else say("Could not delete capture");}lv_msgbox_close(box);},LV_EVENT_VALUE_CHANGED,nullptr);break;}
 case 38:{static const char* buttons[]={"Keep","Discard",""};auto* box=uiMessageBox(root,"Discard capture?","Remove the unsaved RAM recording? Saved files stay intact.",buttons,true);dragon::labui::width(box,330);lv_obj_center(box);lv_obj_add_event_cb(box,[](lv_event_t* ev){auto* box=lv_event_get_current_target(ev);if(lv_msgbox_get_active_btn(box)==1)reconCommand("recon capture discard");lv_msgbox_close(box);},LV_EVENT_VALUE_CHANGED,nullptr);break;}
 }
}
}
// A survey mode left behind while a node ran is restored on the way back in.
void reconView(void* p,bool tools){root=(lv_obj_t*)p;surveyRestore();view=pageRequested?requested:tools?Tools:Modes;pageRequested=false;redraw=true;draw();}
void reconPage(const String& name){
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 if(name=="wardrive-upload"){requested=Uploads;pageRequested=true;return;}
 if(name=="gps-setup"){requested=GpsSetup;pageRequested=true;return;}
#endif
#ifdef BOARD_WAVESHARE_185B
 if(name=="wardrive"&&!wardriveBusy()&&!wardriveAvailable()){requested=GpsSetup;pageRequested=true;return;}
#endif
#if !BOARD_HAS_GPS
 if(name=="wardrive"||name=="bluejay")return;
#endif
if(name=="bluejay"){
  if(!bluejayOpen()){requested=Tools;pageRequested=true;return;}
  requested=Bluejay;pageRequested=true;return;
}
#ifndef BOARD_ESP_MOSAICO
if(name=="ibeacon"){chosen=AttackMode::IBeacon;requested=Confirm;pageRequested=true;return;}requested=name=="wardrive"?Wardrive:name=="ble-attacks"?BleTools:name=="files"?Library:name=="attacks"?Attacks:name=="recipes"?Recipes:name=="missions"?Missions:name=="network"?Network:name=="csi"?Csi:name=="portal"?Portal:name=="analysis"?Statistics:name=="probes"?Probes:name=="filters"?Filters:Capture;pageRequested=true;}
#else
 requested=name=="wardrive"?Wardrive:name=="files"?Library:name=="missions"?Missions:
   name=="network"?Network:name=="csi"?Csi:name=="analysis"?Statistics:
   name=="probes"?Probes:name=="filters"?Filters:name=="capture"?Capture:Tools;
 pageRequested=true;}
#endif
void reconEndWardrive(){
#if BOARD_HAS_GPS
 wardriveExitRequested=true;wardriveStop();reconPage("wardrive");
#endif
}
void reconViewLoop(){
 if(!root)return;
#if BOARD_HAS_GPS
 if(wardriveExitRequested&&!wardriveBusy()){
   wardriveExitRequested=false;
   if(!wardriveSnapshot().failed){pageRequested=false;uiShow("menu");return;}
   // Failed writes retain their .part file. Keep the error visible for review.
   redraw=true;
 }
#endif
 if(pageRequested){pageRequested=false;change(requested);}
#ifdef BOARD_WAVESHARE_185B
 if(view==Wardrive&&!wardriveBusy()&&!wardriveSnapshot().failed&&!wardriveAvailable()&&gpsMenuInputReleased())change(GpsSetup);
 if(view==Tools&&toolsWardriveAvailable!=wardriveAvailable()&&gpsMenuInputReleased())redraw=true;
#endif
 if(redraw)draw();else if(millis()-updated>=300){updated=millis();
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 if(view==Uploads){updateUploads();return;}
 if(view==GpsSetup){updateGpsSetup();return;}
#endif
#if BOARD_HAS_GPS
 if(view==Wardrive){updateWardrive();return;}
 if(view==Bluejay){updateBluejay();return;}
#endif
 if(view==Running||view==Capture||view==Statistics||view==Portal||view==Csi||view==Network||view==Missions||view==Recipes)updateStatus();}
}
// A node that just started owns the radios and already ended every recon session.
void reconLeave(){if(!nodeBusy()){reconStop();csiSurvey(false);surveyRestore();}if(bluejayBusy())bluejayClose();root=body=info=nullptr;
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
 gpsSetupStatus=nullptr;gpsClockPending=false;
#endif
#if BOARD_HAS_GPS
 driveTime=driveWifi=driveBle=driveGps=driveRows=driveSd=driveNotice=nullptr;wardriveExitRequested=false;
 bluejayGps=bluejayCount=bluejayLast=bluejayNotice=nullptr;
#endif
}
#endif
