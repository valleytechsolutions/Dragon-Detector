#include "app.h"
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_radio.h"
#include "p4_contact_label.h"
#endif
#include "wardrive.h"
#include "wardrive_upload.h"
#include "personal_theme.h"
#include "notebook.h"
#include "ble_rate_history.h"
#include "vendor_registry.h"
#include "ble_lab.h"
#include "badusb.h"
#include "badusb_ui.h"
#include "recon.h"
#ifdef BOARD_WAVESHARE_185B
#include "recon_internal.h"
#include "waveshare_185b_performance.h"
#endif
#include "recipes.h"
#if defined(BOARD_AMOLED_175C) || defined(BOARD_WAVESHARE_P4_KNOB)
#include "missions.h"
#endif
#include "radar_colors.h"
#include "board_pins.h"
#include "board_waveshare_185b.h"
#ifdef BOARD_WAVESHARE_143C
#include "waveshare_143c_input.h"
#endif
#include "sd_resources.h"
#include "radar_layout.h"
#include "radar_interaction.h"
#include "notifications.h"
#include "ui_theme.h"
#include "rotary_ui.h"
#include "chain_alerts.h"
#include "node_mode.h"
#include "node_ui.h"
#if BOARD_HAS_MIC
#include "voice_recorder.h"
#endif
#include "usb_drive.h"
#include <lvgl.h>
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
#include <array>
#endif
#include <math.h>
#include <esp_heap_caps.h>
#include <Preferences.h>
#include <time.h>

extern void scr_lvgl_init();
extern void set_brightness(uint8_t);
extern const lv_img_dsc_t vts_logo;
extern const lv_img_dsc_t radar_logo;
extern lv_img_dsc_t radar_logo_valleytech,radar_logo_biscuit,radar_logo_marauder,radar_logo_toool,radar_logo_church,watch_logo_church,radar_logo_ci,watch_logo_ci,watch_logo_mcnally;
extern lv_img_dsc_t watch_logo_lpl;
extern lv_img_dsc_t radar_logo_awok,watch_logo_awok,radar_logo_baph,watch_logo_baph,radar_logo_wdgwars,watch_logo_wdgwars,radar_logo_n3rdsec,watch_logo_n3rdsec,radar_logo_halehound,watch_logo_halehound,watch_logo_halehound_splash,radar_logo_waveshare,watch_logo_waveshare,radar_logo_m5stack,watch_logo_m5stack,radar_logo_lab5,watch_logo_lab5,radar_logo_sasquach,watch_logo_sasquach,radar_logo_nyan,watch_logo_nyan,radar_logo_dmac,watch_logo_dmac,radar_logo_seeed,watch_logo_seeed,radar_logo_dagnazty,watch_dial_dagnazty,watch_dial_dagnazty_dark,watch_skull_dagnazty,watch_skull_dagnazty_dark,radar_logo_dagnazty_dark,radar_logo_deflock,watch_logo_deflock;
// The layout is authored for the 360 px round panel. S() maps it onto the
// board's panel; label/button/row helpers apply it, so callers pass 360 px units.
#if (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))
#define S(v) ((v)*lv_disp_get_hor_res(nullptr)/360)
#elif SCREEN_RES<=240
// Keep one-pixel strokes and tiny history samples visible after downscaling.
#define S(v) (((v)*SCREEN_RES+((v)>=0?180:-180))/360)
#else
#define S(v) ((v)*SCREEN_RES/360)
#endif
#if (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
#define F12 (&lv_font_montserrat_12)
#define F14 (&lv_font_montserrat_14)
#define F16 (&lv_font_montserrat_16)
#define F20 (&lv_font_montserrat_18)
#define FCALLOUT (&lv_font_montserrat_10)
#define FTIMER (&lv_font_montserrat_28)
#elif SCREEN_RES<=240
#define F12 (&lv_font_montserrat_8)
#define F14 (&lv_font_montserrat_10)
#define F16 (&lv_font_montserrat_12)
#define F20 (&lv_font_montserrat_14)
#define FCALLOUT (&lv_font_montserrat_8)
#define FTIMER (&lv_font_montserrat_22)
#elif SCREEN_RES>=400
#define F12 (&lv_font_montserrat_16)
#define F14 (&lv_font_montserrat_18)
#define F16 (&lv_font_montserrat_20)
#define F20 (&lv_font_montserrat_26)
#define FCALLOUT (&lv_font_montserrat_14)
#define FTIMER (&lv_font_montserrat_40)
#else
#define F12 (&lv_font_montserrat_12)
#define F14 (&lv_font_montserrat_14)
#define F16 (&lv_font_montserrat_16)
#define F20 (&lv_font_montserrat_20)
// Two lines must fit the 26px inner height of a 360px-panel callout.
#define FCALLOUT (&lv_font_montserrat_10)
#define FTIMER (&lv_font_montserrat_32)
#endif
static const int CENTER=SCREEN_RES/2;
#include "target_pages.h"
enum Page {Boot,Radar,Menu,Devices,Details,Alerts,Channels,Files,Audio,Settings,About,Badge,Hunt,Detectors,History,HistoryDetail,Rules,Controls,Display,Diagnostics,Activity,RadarStyle,Stopwatch,Laps,Clock,ClockEdit,Orientation,FamilyColors,BleLab,Recon,Notebook,NotebookProbes,NotebookBle,NotebookDetail,ClockSettings,ClockWheels,Startup,BadUsb,Node,Recorder,Player,UsbDrive
#ifdef BOARD_CHAIN_CAPTAIN
  ,ChainModules
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  ,P4ActivityHub,P4Media=P4ActivityHub+2,P4Library,P4Channels,P4Beacons,P4Modes,P4BleLab,P4Profiles=P4BleLab+3
  ,P4GattPicker,P4Gatt,P4AdvertChanges,P4Sessions
#endif
  ,BleViews,BleMonitor,BleAnalyzer
};
static unsigned notebookPage=0,notebookRows=0;
static dragon::DeviceKey notebookKeys[10];
static dragon::notebook::Advert notebookSelection;
static Page page=Boot,pending=Boot;
#if (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)) || (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
static Page watchReturnPage=Menu;
#endif
static lv_obj_t *root,*body,*statusLabel,*audioLabel,*audioMeter,*radar,*micBadge;
static bool openRadioTools=false;
#ifdef BOARD_WAVESHARE_185B
static bool menuWardriveAvailable=false;
static bool gpsMenuInputReleased(){for(auto* input=lv_indev_get_next(nullptr);input;input=lv_indev_get_next(input))if(input->proc.state==LV_INDEV_STATE_PRESSED)return false;return true;}
#endif
static int menuTab=0,filter=0,selected=-1,filePage=0,brightness=100,historyPage=0;
static bool radarLabels=true;
static dragon::RadarTapGesture radarGesture;
static dragon::RadarPress radarPress;
static uint32_t radarTouches=0,radarHits=0;
static lv_obj_t* radarSummary=nullptr;
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
static constexpr uint8_t DefaultRadarTheme=0;
#else
static constexpr uint8_t DefaultRadarTheme=1;
#endif
static uint8_t radarTheme=DefaultRadarTheme;
static bool covert(){return radarTheme==9;}
static bool lpu(){return radarTheme==28;}
static bool lpl(){return radarTheme==26;}
static bool sparrows(){return radarTheme==32;}
static bool lawLockTools(){return radarTheme==43;}
static bool delta44(){return radarTheme==45;}
static bool moki(){return radarTheme==44;}
static bool argyle(){return radarTheme==42;}
static bool vectorPotential(){return radarTheme==41;}
static bool dmac(){return radarTheme==21;}
static bool locksport(){return radarTheme==6||radarTheme==8||covert()||dmac()||lpl()||lpu()||sparrows()||vectorPotential()||argyle()||lawLockTools()||moki()||delta44()||radarTheme==dragon::VladTheme||radarTheme==dragon::LockPickingDevTheme||(radarTheme==dragon::PersonalThemeId&&(personalTheme().flags&8));}
static bool locksportDark(){return locksport()&&radarTheme!=6&&!argyle()&&!lawLockTools();}
static uint32_t locksportBg(){return uiColors().bg;}
static uint32_t locksportInk(){return uiColors().ink;}
static uint32_t locksportAccent(){return uiColors().accent;}
#include "radar_theme_catalog.h"
static HistoryRecord historySelection;
static int devicePage=0,deviceRows=0,deviceTotal=0,devicePages=1;
static dragon::DeviceKey deviceKeys[10];
static constexpr int FindMyContacts=4,IBeaconContacts=5;
static BleContactSort bleContactSort=BleContactSort::Signal;
static bool bleRecentOnly=true;
static bool bleContactView(){return filter==2||filter==FindMyContacts||filter==IBeaconContacts;}
static BleContactCategory bleContactCategory(){return filter==FindMyContacts?BleContactCategory::FindMy:filter==IBeaconContacts?BleContactCategory::IBeacon:BleContactCategory::All;}
static dragon::BleRateHistory<60> bleRateHistory;
static lv_obj_t *bleRateGraph=nullptr,*bleRateLabel=nullptr,*bleMonitorLabel=nullptr;
static lv_obj_t* diagnosticsLabel=nullptr;
static lv_obj_t *activityLabel=nullptr,*radarActivity=nullptr;
static bool radarActivityCue=false; // the label shows the near count, in the theme text colour
static uint32_t radarPrepared=0;
static uint32_t radarFrameAt=0;
static int radarOrder[MAX_CONTACTS],radarCount=0;
static dragon::DeviceKey historyKeys[10],controlKey,ruleKeys[RULE_LIMIT];
static uint8_t historyFamilies[10]{};
static uint8_t controlChannel=0;
static int historyRows=0;
static lv_obj_t *huntValue=nullptr,*huntMeta=nullptr,*huntGauge=nullptr,*huntGraph=nullptr,*notice=nullptr;
static dragon::DeviceKey noticeKey;static bool noticeHasKey=false,noticeWatch=false;static uint32_t noticeAt=0;
static unsigned noticePriority=0;
// Detection cards (radar only) and notices without a device (system messages,
// shown on any page that takes notices; see uiLoop). noticeShown is the one on screen.
static dragon::NoticeQueue noticeQueue,systemQueue;static dragon::DetectionNotice noticeShown;
static uint8_t selectedMac[6]{};static bool selectedBle=false;static uint8_t selectedType=0;
static void selectContact(int i){selected=i;memcpy(selectedMac,contacts[i].mac,6);selectedBle=contacts[i].ble;selectedType=contacts[i].addressType;}
static bool selectionValid(){return selected>=0 && contacts[selected].used && !memcmp(selectedMac,contacts[selected].mac,6) && selectedBle==contacts[selected].ble && selectedType==contacts[selected].addressType;}
static lv_obj_t* trackingLabel=nullptr;
static uint32_t pageAt=0,lastUpdate=0,lastInteraction=0;
static uint32_t inputActions=0;
static int lastInputAction=-1;
static int outputBrightness=-1;
static Preferences settings;
static lv_obj_t *timerValue=nullptr,*timerState=nullptr,*timerLap=nullptr,*timerStartButton=nullptr,*timerSecondary=nullptr,*timerSplit=nullptr,*clockValue=nullptr,*clockDate=nullptr,*editValue=nullptr;
static int editOffset=0;
static lv_obj_t* clockPrompt=nullptr;
#ifdef BOARD_WAVESHARE_143C
static uint32_t clockPromptOpenedAt=0;
#endif
static lv_obj_t* resetBox=nullptr;
#if BOARD_HAS_STORAGE
static String directory="/";
struct FileRow {String path;bool dir;uint32_t size;};static FileRow files[96];static int fileCount=0;static bool filesTruncated=false;
#endif
struct Dot {int x,y,index;dragon::DeviceKey key;int labelSlot=-1;};static Dot dots[MAX_CONTACTS];static int dotCount=0;
static lv_color_t color(uint32_t c){return lv_color_hex(c);}
// Root menu rows use the native height; child rows retain their text spacing.
static int pageY(lv_obj_t* parent,int y){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(parent==root&&page!=Radar&&page!=Clock&&page!=Boot&&page!=Startup)
    return y*lv_disp_get_ver_res(nullptr)/360;
#endif
  #if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  if(parent==root&&page!=Clock&&page!=Stopwatch)return y*SCREEN_HEIGHT/360;
#endif
  return S(y);
}
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
static void panelRow(lv_obj_t* parent,int& x,int& w){
  if(parent==root&&page!=Radar&&page!=Clock&&page!=Stopwatch&&x>=44&&x+w<=316){
    x=8+(x-44)*344/272;w=w*344/272;
  }
}
#else
static void panelRow(lv_obj_t*,int&,int&){}
#endif
static lv_obj_t* label(lv_obj_t* parent,const char* text,int x,int y,int w=0,const lv_font_t* font=F14,uint32_t c=uiColors().ink){
  panelRow(parent,x,w);auto* o=lv_label_create(parent);lv_label_set_text(o,text);lv_obj_set_pos(o,S(x),pageY(parent,y));if(w)lv_obj_set_width(o,S(w));lv_obj_set_style_text_font(o,uiFont(font),0);lv_obj_set_style_text_color(o,color(c),0);return o;
}
static void go(Page p){
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(p==BleLab || p==Recon || p==Channels)p=Diagnostics;
#endif
// A wardriving node keeps its screen up; a key asks it to stop instead (nodeKey).
if(nodeBusy()&&p!=Node)return;
#ifdef DRAGON_USB_DRIVE
// The PC has the card: its screen stays until Done, an eject or an unplug (usbDriveLoop).
if(usbDriveOn()&&p!=UsbDrive)return;
#endif
if(wardriveUploadBusy()&&p!=Recon){wardriveUploadCancel();reconPage("wardrive-upload");pending=Recon;return;}
if(wardriveBusy()&&p!=Recon){reconEndWardrive();pending=Recon;return;}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
if(p==Clock)watchReturnPage=Menu;
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
if(p==Clock&&page!=Clock&&page!=Boot&&page!=Startup)watchReturnPage=page;
#endif
if(p==Radar){recipeStop();reconStop();bleLabStop();}
#ifndef BOARD_RADAR_LITE
// Recon was already left in this pass (its view forgot the screen): build it again.
if(page==Recon&&p==Recon&&pending!=Recon)page=Boot;
if(page==Recon&&p!=Recon)reconLeave();
#endif
if(page==BadUsb&&p!=BadUsb)badusbLeave();
if(page==BleLab&&p!=BleLab)bleLabStop();pending=p;}
// The node screen calls this when the node has stopped (or changed kind) from
// inside an LVGL event or nodeScreenLoop(); uiLoop() changes the page next pass.
static bool nodeLeft=false;
static void nodeExited(){nodeLeft=true;}
// While a node runs, keys and the knob's own shortcuts never leave the node
// screen. A short press wakes a dark panel, or shows for a moment how to leave;
// it is never an exit request, so a bump or a bouncing contact cannot end a
// drive. A key held down (hold true, where the board reports holds) counts like
// a tap on EXIT, and a second exit request confirms. True while a node runs.
static bool nodeKey(const char* source,bool hold=false){
  if(!nodeBusy())return false;
  const bool dark=outputBrightness==0;lastInteraction=millis();
  const bool shown=!dark&&page==Node&&pending==Node&&nodeScreenShown();
  Serial.printf("NODE_EXIT_PRESS source=%s dark=%u counted=%u\n",source,dark,shown&&hold);
  if(shown){if(hold)nodeScreenExitPress(NodeExitInput::Hold);else nodeScreenKeyHint();}
  return true;
}
static void action(lv_event_t* e);
static void runAction(int id);
#ifdef BOARD_WAVESHARE_P4_KNOB
static bool p4UnavailableAction(int id){
  switch(id){
    case 23: case 24: case 45: case 46: case 77: case 98:
    case 200:
    case 7000: case 7001: case 7002:
    case 7100: case 7102: case 7103: case 7105: case 7109: return true;
    default: return id>=201 && id<=211;
  }
}
#endif
static lv_obj_t* button(lv_obj_t* parent,const char* text,int x,int y,int w,int h,int id){
  panelRow(parent,x,w);auto* b=lv_btn_create(parent);lv_obj_set_pos(b,S(x),pageY(parent,y));lv_obj_set_size(b,S(w),S(h));lv_obj_set_style_pad_all(b,S(8),0);lv_obj_set_style_bg_color(b,color(uiColors().surface),0);lv_obj_set_style_radius(b,uiAscii()?0:S(13),0);lv_obj_set_style_border_width(b,1,0);lv_obj_set_style_border_color(b,color(uiColors().border),0);lv_obj_set_style_shadow_width(b,0,0);
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(p4UnavailableAction(id)){
    lv_obj_add_state(b,LV_STATE_DISABLED);
    lv_obj_set_style_opa(b,LV_OPA_50,LV_STATE_DISABLED);
  }
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(parent==root)lv_obj_set_height(b,std::min(S(h),h*lv_disp_get_ver_res(nullptr)/360));
#endif
  lv_obj_add_event_cb(b,action,LV_EVENT_CLICKED,(void*)(intptr_t)id);auto* t=label(b,text,0,0,w-16);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_CENTER,0);lv_obj_center(t);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(parent==root&&page==Menu&&id>=20){
    constexpr int margin=16,gap=10;
    const int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
    const bool paired=w<=125;
    const int tileWidth=paired?(width-2*margin-gap)/2:width-2*margin;
    lv_obj_set_x(b,paired&&x>=180?width-margin-tileWidth:margin);
    lv_obj_set_size(b,tileWidth,std::min(S(h)+6,h*height/360));
    lv_obj_set_width(t,lv_pct(100));
  }
#endif
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  lv_obj_set_height(b,pageY(parent,h));lv_obj_set_style_pad_all(b,3,0);lv_obj_set_width(t,S(w)-8);lv_obj_center(t);
#endif
  return b;
}
static void dismissNotice(){if(notice){lv_obj_del(notice);notice=nullptr;}}
// Notices wait while one of these owns the screen.
static bool noticeDeferred(){return clockPrompt||page==Boot||page==Startup||page==BleLab||page==BadUsb||page==Stopwatch||page==Clock||page==ClockSettings||page==ClockWheels||page==ClockEdit;}
static bool sameNotice(const dragon::DetectionNotice& a,const dragon::DetectionNotice& b){return !strcmp(a.title,b.title)&&!strcmp(a.detail,b.detail);}
static lv_obj_t* circleLogo(lv_obj_t* parent,const lv_img_dsc_t* source,int y){
  auto* clip=lv_obj_create(parent);lv_obj_remove_style_all(clip);lv_obj_set_size(clip,source->header.w,source->header.h);lv_obj_align(clip,LV_ALIGN_TOP_MID,0,S(y));lv_obj_set_style_radius(clip,LV_RADIUS_CIRCLE,0);lv_obj_set_style_clip_corner(clip,true,0);lv_obj_clear_flag(clip,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
  auto* image=lv_img_create(clip);lv_img_set_src(image,source);lv_obj_center(image);lv_obj_clear_flag(image,LV_OBJ_FLAG_CLICKABLE);
  return clip;
}
static void locksportColors(lv_obj_t* object){
  if(lv_obj_check_type(object,&lv_label_class))lv_obj_set_style_text_color(object,color(uiColors().ink),0);
  if(lv_obj_check_type(object,&lv_btn_class)||lv_obj_check_type(object,&lv_msgbox_class)){
    lv_obj_set_style_bg_color(object,color(uiColors().surface),0);lv_obj_set_style_border_color(object,color(uiColors().accent),0);
  }
  if(lv_obj_check_type(object,&lv_btnmatrix_class)){
    lv_obj_set_style_bg_color(object,color(locksportBg()),LV_PART_ITEMS);lv_obj_set_style_text_color(object,color(locksportAccent()),LV_PART_ITEMS);
  }
  for(unsigned i=0;i<lv_obj_get_child_cnt(object);++i)locksportColors(lv_obj_get_child(object,i));
}
void uiNotify(const char* text,const char* detail,const dragon::DeviceKey* key,bool watched){
  if(wardriveBusy()||wardriveUploadBusy()||nodeBusy()||usbDriveOn())return;
  dragon::DetectionNotice item;strlcpy(item.title,text,sizeof(item.title));strlcpy(item.detail,detail,sizeof(item.detail));item.watched=watched;item.at=millis();item.hasKey=key!=nullptr;if(key){item.key=*key;int i=findContact(*key);if(i>=0)item.family=contacts[i].match.family;}
  for(unsigned f=0;f<unsigned(Family::Count);++f)if(!strcmp(text,dragon::familyName(Family(f)))){item.family=Family(f);break;}
  if(key&&!dragon::detectionPopupAllowed(page==Radar,pending==Radar))return;
  if(key&&notice&&noticeHasKey&&noticeKey==*key)return; // already on screen
  if(!key){if(notice&&!noticeHasKey&&sameNotice(noticeShown,item))return;for(unsigned i=0;i<systemQueue.count;++i)if(sameNotice(systemQueue.entries[i],item))return;} // already on screen or waiting
  if(noticeDeferred()||(notice&&noticePriority>=item.priority())){(key?noticeQueue:systemQueue).push(item);return;}
  dismissNotice();noticeAt=millis();noticeWatch=watched;noticeHasKey=key!=nullptr;if(key)noticeKey=*key;noticeShown=item;
  noticePriority=item.priority();uint32_t accent=uiColors().accent;
  if(detector.wakeAlert)lastInteraction=millis();
  notice=lv_obj_create(lv_layer_top());lv_obj_set_size(notice,S(260),S(108));lv_obj_set_pos(notice,S(50),S(218));lv_obj_clear_flag(notice,LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(notice,color(uiColors().bg),0);lv_obj_set_style_border_color(notice,color(accent),0);lv_obj_set_style_border_width(notice,2,0);lv_obj_set_style_radius(notice,uiAscii()?0:S(16),0);lv_obj_set_style_pad_all(notice,0,0);
  auto* heading=label(notice,text,10,7,240,F16,accent);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);
  String safe=detector.privacy?String("Detection observed. Open evidence for details."):String(detail);
  auto* message=label(notice,safe.c_str(),12,31,236,F12);lv_obj_set_height(message,S(30));lv_label_set_long_mode(message,LV_LABEL_LONG_DOT);
  if(key)button(notice,"HUNT",14,69,100,30,90);
  button(notice,"DISMISS",key?124:64,69,122,30,89);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  lv_obj_set_pos(notice,6,SCREEN_HEIGHT-116);lv_obj_set_size(notice,228,110);
  lv_obj_set_pos(heading,8,6);lv_obj_set_width(heading,208);
  lv_obj_set_pos(message,8,29);lv_obj_set_size(message,208,36);
  for(unsigned i=0;i<lv_obj_get_child_cnt(notice);++i){auto* b=lv_obj_get_child(notice,i);if(!lv_obj_check_type(b,&lv_btn_class))continue;
    const bool dismiss=i==lv_obj_get_child_cnt(notice)-1;
    lv_obj_set_pos(b,key?(dismiss?118:8):60,73);lv_obj_set_size(b,102,30);lv_obj_set_width(lv_obj_get_child(b,0),94);lv_obj_center(lv_obj_get_child(b,0));
  }
#endif
#ifdef BOARD_WAVESHARE_143C
  waveshare143cPictureChanged(false);lv_obj_add_event_cb(notice,[](lv_event_t*){waveshare143cPictureChanged(true);},LV_EVENT_DELETE,nullptr);
#endif
}
#ifdef BOARD_WAVESHARE_P4_KNOB
// A box over the start-up screen while the P4 sets up its radio chip (the
// first start after a radio firmware change). nullptr removes it.
void uiSetupStatus(const char* text,const char* detail){
  static lv_obj_t *box=nullptr,*heading=nullptr,*message=nullptr;
  if(!text){if(box){lv_obj_del(box);box=heading=message=nullptr;lv_timer_handler();}return;}
  if(!box){
    uint32_t accent=uiColors().accent;
    box=lv_obj_create(lv_layer_top());lv_obj_set_size(box,S(260),S(84));lv_obj_set_pos(box,S(50),S(230));lv_obj_clear_flag(box,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(box,color(uiColors().bg),0);lv_obj_set_style_border_color(box,color(accent),0);lv_obj_set_style_border_width(box,2,0);
    lv_obj_set_style_radius(box,uiAscii()?0:S(16),0);lv_obj_set_style_pad_all(box,0,0);
    heading=label(box,text,10,9,240,F16,accent);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);
    message=label(box,"",12,36,236,F12);lv_obj_set_style_text_align(message,LV_TEXT_ALIGN_CENTER,0);
  }
  lv_label_set_text(heading,text);lv_label_set_text(message,detail?detail:"");
  lastInteraction=millis();
  lv_timer_handler();
}
#endif
static void title(const char* text,const char* subtitle=nullptr){
  auto* t=label(root,text,55,39,250,F20);lv_obj_set_style_text_align(t,LV_TEXT_ALIGN_CENTER,0);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  const int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
  lv_obj_set_pos(t,16,25);lv_obj_set_width(t,width-32);
  if(subtitle){auto* s=label(root,subtitle,0,0,0,F12,uiColors().muted);lv_obj_set_pos(s,16,61);lv_obj_set_width(s,width-32);lv_obj_set_style_text_align(s,LV_TEXT_ALIGN_CENTER,0);}
  auto* home=button(root,LV_SYMBOL_HOME,149,307,62,33,1);
  lv_obj_set_pos(home,(width-112)/2,height-68);lv_obj_set_size(home,112,50);
#elif defined(BOARD_WAVESHARE_185B)
  if(subtitle){auto* s=label(root,subtitle,55,67,250,F12,uiColors().muted);lv_obj_set_style_text_align(s,LV_TEXT_ALIGN_CENTER,0);}
  auto* home=button(root,LV_SYMBOL_HOME,130,305,100,35,1);lv_obj_set_ext_click_area(home,S(10));
#else
  if(subtitle){auto* s=label(root,subtitle,55,67,250,F12,uiColors().muted);lv_obj_set_style_text_align(s,LV_TEXT_ALIGN_CENTER,0);}
  button(root,LV_SYMBOL_HOME,149,307,62,lawLockTools()?23:33,1);
#endif
}
static void legible(lv_obj_t* o){lv_obj_set_style_bg_color(o,color(uiColors().surface),0);lv_obj_set_style_bg_opa(o,LV_OPA_80,0);lv_obj_set_style_radius(o,7,0);}
// Each LVGL setter invalidates its object even when nothing changes, and on
// the radar that repaints the field beneath it. Per-frame updates use these.
static void setText(lv_obj_t* o,const char* text){if(strcmp(lv_label_get_text(o),text))lv_label_set_text(o,text);}
static void setTextColor(lv_obj_t* o,uint32_t c){const lv_color_t v=color(c);if(lv_obj_get_style_text_color(o,0).full!=v.full)lv_obj_set_style_text_color(o,v,0);}
static void setBgColor(lv_obj_t* o,uint32_t c){const lv_color_t v=color(c);if(lv_obj_get_style_bg_color(o,0).full!=v.full)lv_obj_set_style_bg_color(o,v,0);}
static void setHidden(lv_obj_t* o,bool hidden){if(lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN)==hidden)return;if(hidden)lv_obj_add_flag(o,LV_OBJ_FLAG_HIDDEN);else lv_obj_clear_flag(o,LV_OBJ_FLAG_HIDDEN);}
static lv_obj_t* scrollBody(int y=91,int h=211){
  auto* o=lv_obj_create(root);lv_obj_set_pos(o,S(44),pageY(root,y));lv_obj_set_size(o,S(272),pageY(root,y+h)-pageY(root,y));lv_obj_set_style_bg_opa(o,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(o,0,0);lv_obj_set_style_pad_all(o,0,0);lv_obj_set_scroll_dir(o,LV_DIR_VER);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_set_x(o,16);lv_obj_set_width(o,lv_disp_get_hor_res(nullptr)-32);
  if(y==91&&h==211){lv_obj_set_y(o,90);lv_obj_set_height(o,lv_disp_get_ver_res(nullptr)-166);}
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  lv_obj_set_pos(o,6,pageY(root,y));lv_obj_set_size(o,SCREEN_RES-12,pageY(root,h));
#endif
  return o;
}
static void row(lv_obj_t* parent,const char* top,const char* bottom,int index,int id,uint32_t c=uiColors().ink){
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(p4UnavailableAction(id))bottom="Unavailable with this passive radio";
#endif
  auto* b=button(parent,"",1,index*59,256,54,id);auto* heading=label(b,top,0,0,231,F14,c);auto* detail=label(b,bottom,0,22,231,F12,uiColors().muted);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  // LVGL has not resolved the new scroll body's size during row creation.
  lv_obj_set_width(b,lv_disp_get_hor_res(nullptr)-42);
  lv_obj_set_pos(b,0,index*76);lv_obj_set_height(b,70);lv_obj_set_style_pad_all(b,12,0);
  lv_obj_set_width(heading,lv_pct(100));lv_obj_set_width(detail,lv_pct(100));
  lv_obj_set_y(detail,28);
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  lv_obj_set_y(b,index*48);lv_obj_set_height(b,44);
  lv_obj_set_x(b,0);lv_obj_set_width(b,LV_PCT(100));
  lv_obj_set_style_pad_hor(b,6,0);
  lv_obj_set_width(heading,LV_PCT(100));lv_obj_set_width(detail,LV_PCT(100));
  lv_obj_set_pos(heading,0,1);lv_obj_set_pos(detail,0,21);
#endif
  if(uiColors().light&&c!=uiColors().ink){lv_obj_set_style_bg_color(heading,color(dragon::RadarLabelBackground),0);lv_obj_set_style_bg_opa(heading,LV_OPA_COVER,0);}
  lv_label_set_long_mode(heading,LV_LABEL_LONG_DOT);lv_obj_set_height(heading,S(19));lv_label_set_long_mode(detail,LV_LABEL_LONG_DOT);lv_obj_set_height(detail,S(17));
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_set_height(heading,24);lv_obj_set_height(detail,20);
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  lv_obj_set_height(heading,18);lv_obj_set_height(detail,16);
#endif
}
static void centered(lv_obj_t* o){lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);}
static void durationText(char* out,size_t length,uint64_t us){
  uint64_t cs=us/10000;unsigned h=cs/360000;
  if(h)snprintf(out,length,"%u:%02u:%02u.%02u",h,unsigned(cs/6000%60),unsigned(cs/100%60),unsigned(cs%100));
  else snprintf(out,length,"%02u:%02u.%02u",unsigned(cs/6000),unsigned(cs/100%60),unsigned(cs%100));
}
static lv_obj_t* timerOrbit=nullptr;
static void updateTimerOrbit(uint64_t elapsed);
static void updateTimer(){
  if(!timerValue)return;uint64_t elapsed=stopwatch.elapsed(stopwatchNow());char text[48],lap[90],split[40];durationText(text,sizeof(text),elapsed);lv_label_set_text(timerValue,text);
  lv_obj_set_style_text_font(timerValue,elapsed>=360000000000ull?uiFont(F20):uiAscii()?&dragon_ascii_digits:FTIMER,0);
  updateTimerOrbit(elapsed);
  lv_label_set_text(timerState,locksport()?(stopwatch.running?"P I C K I N G":stopwatch.finished?"O P E N E D":stopwatch.elapsed(0)?"P A U S E D":"R E A D Y"):(stopwatch.running?"M E A S U R I N G":"R E A D Y"));
  lv_label_set_text(lv_obj_get_child(timerStartButton,0),stopwatch.running?"PAUSE":stopwatch.elapsed(0)?"RESUME":"START");
  lv_label_set_text(lv_obj_get_child(timerSecondary,0),stopwatch.running?(locksport()?"OPEN":"LAP"):"RESET");
  if(timerSplit){if(stopwatch.running)lv_obj_clear_state(timerSplit,LV_STATE_DISABLED);else lv_obj_add_state(timerSplit,LV_STATE_DISABLED);}
  if(locksport()){
    bool enabled=stopwatch.running||stopwatch.elapsed(0);
    if(enabled)lv_obj_clear_state(timerSecondary,LV_STATE_DISABLED);else lv_obj_add_state(timerSecondary,LV_STATE_DISABLED);
    lv_obj_set_style_text_color(lv_obj_get_child(timerSecondary,0),color(!enabled&&locksportDark()?uiColors().muted:uiColors().onAccent),0);
  }
  if(auto* l=stopwatch.newest()){durationText(split,sizeof(split),l->split);snprintf(lap,sizeof(lap),"%s %lu   %s",locksport()?"SPLIT":"LAP",l->number,split);}else strcpy(lap,locksport()?(stopwatch.running?"OPEN stops this attempt":stopwatch.elapsed(0)?"Resume when ready":"Start when your pick is ready"):"No laps yet");lv_label_set_text(timerLap,lap);
}
static void resetStopwatch(){
  if(stopwatch.running||!stopwatch.elapsed(stopwatchNow())||resetBox)return;
  static const char* choices[]={"Keep","Reset",""};
  resetBox=uiMessageBox(root,locksport()?"NEW ATTEMPT?":"RESET STOPWATCH?",locksport()?"Clear this attempt and its splits?":"Clear elapsed time and all laps?",choices,true);lv_obj_set_width(resetBox,S(260));lv_obj_center(resetBox);
  lv_obj_add_event_cb(resetBox,[](lv_event_t* e){auto* box=lv_event_get_current_target(e);if(lv_msgbox_get_active_btn(box)==1)stopwatch.reset();lv_msgbox_close(box);resetBox=nullptr;updateTimer();},LV_EVENT_VALUE_CHANGED,nullptr);
  lv_obj_add_event_cb(resetBox,[](lv_event_t*){resetBox=nullptr;},LV_EVENT_DELETE,nullptr);
}
#include "clock_settings.inc"
#include "voice_ui.inc"
static void radarPick(lv_draw_ctx_t* ctx,float radians);
static void radarAwokArt(lv_draw_ctx_t* ctx);
static void radarBaphArt(lv_draw_ctx_t* ctx);
static void radarWdgArt(lv_draw_ctx_t* ctx);
static void radarGhostArt(lv_draw_ctx_t* ctx);
static void radarN3rdArt(lv_draw_ctx_t* ctx);
static void radarHaleArt(lv_draw_ctx_t* ctx);
static void radarWaveArt(lv_draw_ctx_t* ctx);
static void radarM5Art(lv_draw_ctx_t* ctx);
static void radarLabArt(lv_draw_ctx_t* ctx);
static void radarSasquachArt(lv_draw_ctx_t* ctx);
static void radarNyanArt(lv_draw_ctx_t* ctx);
static void radarSeeedArt(lv_draw_ctx_t* ctx);
static void radarDagArt(lv_draw_ctx_t* ctx);
static void radarDeflockArt(lv_draw_ctx_t* ctx);
static void radarPigArt(lv_draw_ctx_t* ctx);
static void radarPigSweep(lv_draw_ctx_t* ctx,float angle);
static void asciiMark(lv_draw_ctx_t* ctx,const char* text,int x,int y,uint32_t ink);
#ifdef BOARD_WAVESHARE_P4_KNOB
static constexpr int P4RecentContacts=3;
static size_t p4ContactTitle(char (&out)[64],int index){
  return dragon::p4::contactTitle(out,contacts[index],unsigned(index),detector.privacy);
}
static bool p4FittedContactTitle(char (&out)[64],int index,const lv_font_t* font,int pixels){
  const size_t suffix=p4ContactTitle(out,index);
  dragon::p4::fitTitle(out,suffix,pixels,[font](const char* s,size_t length){
    return lv_txt_get_width(s,length,font,0,LV_TEXT_FLAG_NONE);
  });
  return suffix==0;
}
#endif
static String contactPageTitle(int index,const char* mac){
#ifdef BOARD_WAVESHARE_P4_KNOB
  char text[64];p4ContactTitle(text,index);return String(text);
#else
  auto& c=contacts[index];
  return *c.name?displayName(c.name):String(mac);
#endif
}
#include "radar_renderer.inc"
#include "watch_faces.inc"
static void radarPick(lv_draw_ctx_t* ctx,float radians){
  watchPick(ctx,radians/WatchTau+.25f,pickMcTickler,pickMcTicklerTriangles,true,1.16f);
}
static void selectRadarTheme(unsigned selected){
  if(!radarThemeAllowed(selected))return;
  radarTheme=selected;dismissNotice();uiApplyTheme(radarTheme);settings.putUChar("radar-theme",radarTheme);
  if(radarTheme==dragon::PersonalThemeId){watchFace=dragon::PersonalWatchId;settings.putUChar("watch-face",watchFace);return;}
  if(radarTheme==0){watchFace=0;settings.putUChar("watch-face",watchFace);}
  if(locksport()){watchFace=radarTheme==dragon::LockPickingDevTheme?dragon::LockPickingDevWatch:radarTheme==dragon::VladTheme?dragon::VladWatch:delta44()?Delta44Watch:lawLockTools()?LawLockToolsWatch:moki()?MokiWatch:argyle()?ArgyleWatch:vectorPotential()?VectorPotentialWatch:sparrows()?35:lpu()?31:lpl()?29:dmac()?24:covert()?12:locksportDark()?11:9;settings.putUChar("watch-face",watchFace);}
  else if(radarTheme==7){watchFace=10;settings.putUChar("watch-face",watchFace);}
  else if(radarTheme>=10){watchFace=radarTheme+3;settings.putUChar("watch-face",watchFace);}
}
static void huntDraw(lv_event_t* e){
  auto* ctx=lv_event_get_draw_ctx(e);auto* obj=lv_event_get_target(e);lv_area_t area;lv_obj_get_coords(obj,&area);
  for(int i=0;i<4;++i)line(ctx,area.x1,area.y1+S(i*14),area.x2,area.y1+S(i*14),uiColors().border);
  if(trackedContact<0)return;auto& trace=contacts[trackedContact].trace;
  uint32_t now=millis();
  for(unsigned i=0;i<48;++i){int current=trace.recent(i,now);if(current==dragon::SignalHistory::Gap)continue;int b=constrain((-current-25)*42/80,0,42);
    // Sparse advertisers may never fill adjacent buckets. Keep each received
    // sample visible without drawing across the missing reception between them.
    disc(ctx,area.x1+S(i*240/47),area.y1+S(b),S(1),uiColors().accent);
    int previous=i?trace.recent(i-1,now):dragon::SignalHistory::Gap;if(previous==dragon::SignalHistory::Gap)continue;int a=constrain((-previous-25)*42/80,0,42);
    line(ctx,area.x1+S((i-1)*240/47),area.y1+S(a),area.x1+S(i*240/47),area.y1+S(b),uiColors().accent,2);
  }
}
static uint32_t observedBleReports(){
#ifdef BOARD_WAVESHARE_P4_KNOB
  return p4RadarBleReports();
#else
  return bleFrames;
#endif
}
static void bleRateDraw(lv_event_t* e){
  auto* ctx=lv_event_get_draw_ctx(e);lv_area_t area;lv_obj_get_coords(lv_event_get_target(e),&area);
  const int w=area.x2-area.x1,h=area.y2-area.y1;
  for(int i=0;i<4;++i)line(ctx,area.x1,area.y1+i*h/3,area.x2,area.y1+i*h/3,uiColors().border);
  const uint32_t peak=std::max<uint32_t>(1,bleRateHistory.peak());
  for(size_t i=0;i<bleRateHistory.count();++i){
    const int x=area.x1+int(i*w/59),y=area.y2-int(uint64_t(bleRateHistory.value(i))*h/peak);
    disc(ctx,x,y,S(1),uiColors().accent);
    if(i)line(ctx,area.x1+int((i-1)*w/59),area.y2-int(uint64_t(bleRateHistory.value(i-1))*h/peak),x,y,uiColors().accent,2);
  }
}
static void updateBleMonitor(){
  unsigned retained=0,recent=0;int strongest=-127;uint32_t lastAge=UINT32_MAX,now=millis();
  for(const auto& c:contacts)if(bleContactVisible(c,BleContactCategory::FindMy,false,now)){
    ++retained;lastAge=std::min(lastAge,uint32_t(now-c.seen));
    if(bleContactVisible(c,BleContactCategory::FindMy,true,now)){++recent;strongest=std::max(strongest,int(c.rssi));}
  }
  char text[290];snprintf(text,sizeof(text),"Find My / DULT family\n%u addresses in last 60s\n%u retained in RAM\n",recent,retained);
  if(recent)snprintf(text+strlen(text),sizeof(text)-strlen(text),"Strongest: %d dBm\n",strongest);
  if(retained)snprintf(text+strlen(text),sizeof(text)-strlen(text),"Last report: %lus ago\n",(unsigned long)(lastAge/1000));
  strlcat(text,"\nUses current received observations.\nScan gaps affect counts. Addresses can change; these are not counts of people or verified tracker models.",sizeof(text));
  setText(bleMonitorLabel,text);
}
static void appendIBeaconDetails(String& text,const dragon::notebook::Advert& advert){
  char detail[240];dragon::lab::describeIBeacon(dragon::lab::inspectAdvertisement(advert.data,advert.length,advert.boundary),detail,sizeof(detail),detector.privacy);
  if(detail[0])text+="\n\n"+String(detail);
}
// Themes drawn with the phosphor sweep also get dark glass pills with a
// hairline in the sweep colour. Locksport themes keep their own styling.
static bool radarSleek(){return !locksport()&&radarSweepKind(radarTheme)!=RadarSweep::Custom&&radarTheme!=24;}
static uint32_t radarHairline(){return radarTheme==3?0xb89a5c:radarPalette(radarTheme).sweep;}
static uint32_t radarPlate(){return fxBlend(radarPalette(radarTheme).panel,0x000000,.5f);}
static uint32_t radarCueText(){return radarTheme==3?valley::Ice:radarPalette(radarTheme).text;}
static uint32_t radarCuePlate(){return radarSleek()?radarPlate():radarPalette(radarTheme).panel;}
static void updateRadarSummary(){
  if(!radarSummary)return;
  int index=radarHasSelection&&uint32_t(millis()-radarSelectedAt)<10000?findContact(radarSelectedKey):-1;
  if(index<0){setHidden(radarSummary,true);return;}
  auto& c=contacts[index];char summary[160];
#ifdef BOARD_WAVESHARE_P4_KNOB
  char titleText[64];p4FittedContactTitle(titleText,index,uiFont(F12),S(194)-4);
  snprintf(summary,sizeof(summary),"%s\n%d dBm / tap for details",titleText,c.rssi);
#else
  snprintf(summary,sizeof(summary),"%s / %02X:%02X\n%d dBm / tap here for details",radarFamilyName(c.match.family),c.mac[4],c.mac[5],c.rssi);
#endif
  setText(radarSummary,summary);setTextColor(radarSummary,contactColor(c));setHidden(radarSummary,false);
}
static void radarTap(lv_event_t* event){
  auto code=lv_event_get_code(event);
  if(code==LV_EVENT_PRESS_LOST){radarPress.clear();return;}
  if(code==LV_EVENT_CLICKED){
    dragon::DeviceKey key;if(!radarPress.take(key))return;
    int index=findContact(key);if(index<0){radarGesture.clear();return;}
    radarSelectedKey=key;radarHasSelection=true;radarSelectedAt=millis();updateRadarSummary();
    if(radarGesture.tap(key,millis())){selectContact(index);go(Details);}
    return;
  }
  if(code!=LV_EVENT_PRESSED)return;
  ++radarTouches;radarPress.clear();
  auto* input=lv_indev_get_act();if(!input)return;lv_point_t p;lv_indev_get_point(input,&p);
  int nearest=INT32_MAX,idx=-1;
  for(int i=0;i<dotCount;++i){auto& dot=dots[i];if(!contacts[dot.index].used||!(contactKey(contacts[dot.index])==dot.key))continue;
    if(dragon::radarHit(dot.x,dot.y,p.x,p.y,S(24),nearest))idx=dot.index;
  }
  if(idx<0)for(int i=0;i<dotCount;++i)if(dots[i].labelSlot>=0&&contacts[dots[i].index].used&&contactKey(contacts[dots[i].index])==dots[i].key){auto box=radarLabelBox(dots[i].labelSlot);if(p.x>=box.x&&p.x<=box.x+box.w&&p.y>=box.y&&p.y<=box.y+box.h){idx=dots[i].index;break;}}
  if(idx>=0){
    ++radarHits;radarSelectedKey=contactKey(contacts[idx]);radarHasSelection=true;radarSelectedAt=millis();radarPress.begin(radarSelectedKey);
  }else{radarGesture.clear();radarHasSelection=false;}
  updateRadarSummary();radarForgetMarks();lv_obj_invalidate(radar); // the next frame repaints in full too
}
#if BOARD_HAS_STORAGE
static void loadFiles(){
  fileCount=0;filesTruncated=false;if(!sdReady)return;
  xSemaphoreTake(sdMutex,portMAX_DELAY);File dir=CardFS.open(directory);
  if(dir&&dir.isDirectory()){File f=dir.openNextFile();while(f){if(fileCount>=96){filesTruncated=true;f.close();break;}String name=f.name();String path=directory=="/"?"/"+name:directory+"/"+name;files[fileCount++]={path,f.isDirectory(),uint32_t(f.size())};f.close();f=dir.openNextFile();}}dir.close();xSemaphoreGive(sdMutex);
}
#endif
#include "startup_logo.inc"
static void drawStartup(){showStartupLogo(root);}
#ifdef SD_BLE_LABELS
static const char* ui185bResourceState(){
  if(sdLookupNamesReady())return "ready";
  for(const char* state:{sdResourceVendorState(),sdResourceBleLabelState()})
    if(strstr(state,"invalid")||strstr(state,"corrupt")||strstr(state,"outdated")||!strcmp(state,"short read"))return "invalid";
  for(const char* state:{sdResourceVendorState(),sdResourceBleLabelState()})
    if(strcmp(state,"ready")&&strncmp(state,"missing",7))return "unavailable";
  return "missing";
}
#ifdef BOARD_WAVESHARE_185B
static void build185bSystem(){
  button(root,"Settings",60,115,240,32,40);button(root,"GPS setup",60,151,240,32,7110);
  char title[48];snprintf(title,sizeof(title),"SD resources: %s",ui185bResourceState());
  button(root,title,60,187,240,32,7111);
  button(root,"Recon notebook",60,223,240,32,153);button(root,"Radio health",70,259,220,32,99);
}
#endif
static void show185bResources(){
  char message[400];snprintf(message,sizeof(message),
#ifdef BOARD_WAVESHARE_185B
    "IEEE names: %s\nBLE names: %s\n\nGet the 1.85B lookup pack from the web flasher. Extract dragon/ to the FAT32 card root:\nvendors.ddr + ble-labels.ddb\ninside /dragon/resources/\n\nRestart to load changed files. Core radar works without lookup names.",
#else
    "IEEE names: %s\nBLE names: %s\n\nThe built-in names always work. For more, get the lookup pack from the web flasher and extract dragon/ to the FAT32 card root:\nvendors.ddr + ble-labels.ddb\ninside /dragon/resources/\n\nRestart to load changed files. Core radar works without lookup names.",
#endif
    sdResourceVendorState(),sdResourceBleLabelState());
  auto* box=uiMessageBox(root,"SD RESOURCES",message,nullptr,true);lv_obj_set_size(box,S(260),S(244));lv_obj_center(box);
  if(auto* heading=lv_msgbox_get_title(box))lv_obj_set_style_text_font(heading,uiFont(F16),0);
  if(auto* text=lv_msgbox_get_text(box))lv_obj_set_style_text_font(text,uiFont(F12),0);
  auto* content=lv_msgbox_get_content(box);lv_obj_set_height(content,S(172));lv_obj_set_scroll_dir(content,LV_DIR_VER);lv_obj_add_flag(content,LV_OBJ_FLAG_SCROLLABLE);
}
#endif
#ifdef DRAGON_USB_DRIVE
// Tools > Utilities > USB Drive: the PC has the card. Done (touch, or the knob's
// click on its only button) gives it back; usb_drive.cpp does the rest.
static lv_obj_t *usbState=nullptr,*usbMessage=nullptr,*usbDetail=nullptr,*usbDone=nullptr;
static void usbDriveUpdate(){
  if(!usbState)return;char detail[96];usbDriveDetail(detail,sizeof(detail));const bool confirm=usbDriveConfirming();
  setText(usbState,usbDriveStateText());setText(usbDetail,detail);
  setText(usbMessage,confirm?"The PC may still be using the card. Tap Done again to finish anyway.":"Your PC sees the card as a drive. Eject it on the PC or tap Done.");
  setText(lv_obj_get_child(usbDone,0),confirm?"Tap again":"Done");
}
static void usbDriveView(){
  centered(label(root,"USB DRIVE",55,40,250,F20));
  usbState=label(root,"",55,84,250,F20,uiColors().accent);centered(usbState);
  usbMessage=label(root,"",64,124,232,F14);centered(usbMessage);
  usbDetail=label(root,"",64,204,232,F12,uiColors().muted);centered(usbDetail);
  usbDone=button(root,"Done",110,258,140,44,7121);
  usbDriveUpdate();
}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_ui_bindings.inc"
static lv_obj_t *p4RetryButton=nullptr;
static bool uiSideKeyModalOpen();
static bool p4GesturesAllowed(){
  return root && outputBrightness && page==pending && page!=Boot && page!=Startup &&
         !nodeBusy() && !usbDriveOn() && !voiceRecording() && !wardriveBusy() &&
         !wardriveUploadBusy() && !clockPrompt && !resetBox &&
         (p4Info || notice || !uiSideKeyModalOpen());
}
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
#include "rectangular_launcher.inc"
#endif
static void build(){
#ifdef BOARD_ESP_MOSAICO
  extern void mosaicoResetPointer();mosaicoResetPointer();
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(page==P4Gatt && pending!=P4Gatt)p4GattCancel();
#endif
#ifdef BOARD_WAVESHARE_185B
  waveshare185bResetPointer();
#endif
#ifdef ROTARY_TOUCH_UI
  rotaryUiReset();
#endif
#ifdef BOARD_WAVESHARE_143C
  waveshare143cPictureChanged(true);
#endif
  if(pending!=Radar){if(noticeHasKey)dismissNotice();noticeQueue.count=0;}
#if BOARD_HAS_MIC
  if(page==Player&&pending!=Player)voicePlayStop(); // leaving the player stops the file
  voiceUiForget();
#endif
  // BLE Lab owns its complete screen and returns before the shared mic label
  // is rebuilt. Never retain a label from the page that is about to be freed.
  micBadge=nullptr;radarSummary=nullptr;radarGesture.clear();radarPress.clear();
  timerOrbit=nullptr;timerValue=timerState=timerLap=timerStartButton=timerSecondary=timerSplit=clockValue=clockDate=editValue=nullptr;
  if(page==BadUsb)badusbLeave();
#ifdef DRAGON_USB_DRIVE
  usbState=usbMessage=usbDetail=usbDone=nullptr;
#endif
  badgeUnload();page=pending;
#ifdef BOARD_WAVESHARE_P4_KNOB
  p4ObserveRoute();
  p4Launcher.forget();
  p4RetryButton=nullptr;
#endif
  pageAt=millis();statusLabel=audioLabel=audioMeter=radar=trackingLabel=huntValue=huntMeta=huntGauge=huntGraph=diagnosticsLabel=activityLabel=radarActivity=nullptr;radarPrepared=0;
  bleRateGraph=bleRateLabel=bleMonitorLabel=nullptr;
  // A node owns the radios: standby is left as it was and settles after the node.
  if(!nodeBusy())setRadioStandby(page==Clock||page==Stopwatch||page==Laps||page==ClockSettings||page==ClockWheels||page==ClockEdit
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    ||page==Recorder||page==Player
#endif
  );
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  watchLauncher.forget();
#endif
#if (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)) || (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  if(page!=Clock)releaseRectangularClockArt();
#endif
  nodeScreenClose();lv_obj_clean(root);lv_obj_set_style_bg_color(root,color(uiColors().bg),0);
#ifdef RADAR_BACKDROP
  radarForgetMarks();
#if !defined(BOARD_WAVESHARE_206) && !defined(BOARD_ESP_MOSAICO)
  if(page==Radar)prepareRadarBackdrop();
#endif
#endif
  #ifndef BOARD_RADAR_LITE
  if(page==BleLab){bleLabView(root);return;}
  if(page==Recon){reconView(root,openRadioTools);return;}
#endif
  if(page==BadUsb){badusbView(root);return;}
  if(page==Node){
    // BISCUIT NODE / JCMK Node: the device does nothing but act as a node. The
    // EXIT button is the only control on screen; the knob reaches it only by a hold.
    dismissNotice();lv_obj_set_style_bg_color(root,color(0x000000),0);
    NodeScreenOptions options;options.exitButton=true;options.exited=nodeExited;
#if defined(BOARD_WAVESHARE_P4_KNOB)
    options.keyHint="HOLD BOOT TO EXIT";options.keyHintShort="HOLD BOOT";   // BOOT is the knob's select key; touch EXIT works as on other boards
#elif defined(BOARD_CHAIN_CAPTAIN)
    options.keyHint="HOLD OK TO EXIT";options.keyHintShort="HOLD OK";
#elif defined(BOARD_CROWPANEL_21) || defined(BOARD_WATCHER)
    options.keyHint="HOLD KNOB TO EXIT";options.keyHintShort="HOLD KNOB";   // a knob click only shows this; touch EXIT works as on other boards
#endif
    nodeScreenOpen(root,options);return;
  }
#ifdef DRAGON_USB_DRIVE
  if(page==UsbDrive){dismissNotice();usbDriveView();return;}
#endif
  if(page==Startup){dismissNotice();drawStartup();return;}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(page==Menu){buildWatchLauncher();return;}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  else if(p4BuildPage()){}
#endif
  else if(page==Badge){lv_obj_set_style_bg_color(root,color(0x000000),0);badgeView(root);
  }else if(page==Radar){
    radar=lv_obj_create(root);lv_obj_remove_style_all(radar);lv_obj_set_pos(radar,0,0);lv_obj_set_size(radar,SCREEN_RES,RadarHeight);lv_obj_clear_flag(radar,LV_OBJ_FLAG_SCROLLABLE|LV_OBJ_FLAG_SCROLL_CHAIN);lv_obj_add_flag(radar,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_add_event_cb(radar,radarDraw,LV_EVENT_DRAW_MAIN,nullptr);lv_obj_add_event_cb(radar,radarTap,LV_EVENT_PRESSED,nullptr);lv_obj_add_event_cb(radar,radarTap,LV_EVENT_CLICKED,nullptr);lv_obj_add_event_cb(radar,radarTap,LV_EVENT_PRESS_LOST,nullptr);
    radarFrameAt=millis();radarFrame(radarFrameAt); // the first paint and status line show the contacts as they are now, not at the last visit
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
    if(const auto* source=radarLogo(radarTheme);source&&source->header.w&&source->header.h){
      auto* logo=lv_img_create(root);lv_img_set_src(logo,source);
      const int longSide=std::max<int>(source->header.w,source->header.h);
      lv_img_set_pivot(logo,0,0);lv_img_set_zoom(logo,std::min(256,34*256/longSide));
      lv_obj_set_pos(logo,7,5);lv_obj_clear_flag(logo,LV_OBJ_FLAG_CLICKABLE);
    }
#elif !(defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))
    if(radarTheme==8||radarTheme==14||dmac()||radarTheme==22||radarTheme==23||radarTheme==DagNaztyDigitalTheme)circleLogo(root,radarLogo(radarTheme),17);
    else if(radarTheme!=dragon::LockPickingDevTheme&&radarTheme!=dragon::VladTheme&&!lawLockTools()&&!moki()&&!delta44()&&!argyle()&&!vectorPotential()&&radarTheme!=13&&radarTheme!=24&&radarTheme!=32&&radarTheme!=CanCommanderTheme&&radarTheme!=MuldersRevengeTheme&&!greenArtTheme(radarTheme)){auto* logo=lv_img_create(root);lv_img_set_src(logo,radarLogo(radarTheme));lv_obj_align(logo,LV_ALIGN_TOP_MID,0,S(17));lv_obj_clear_flag(logo,LV_OBJ_FLAG_CLICKABLE);if(radarTheme==10||radarTheme==3){lv_obj_set_style_img_recolor(logo,color(radarTheme==3?0xd6b46e:0xffffff),0);lv_obj_set_style_img_recolor_opa(logo,LV_OPA_COVER,0);}}
#endif
    const auto& theme=radarPalette(radarTheme);
    statusLabel=label(root,
#ifdef BOARD_WAVESHARE_P4_KNOB
      p4RadarStatus(),
#else
      "LISTENING",
#endif
      56,(radarTheme==dragon::VladTheme||radarTheme==dragon::LockPickingDevTheme)?30:66,248,F12,theme.text);lv_obj_set_style_text_align(statusLabel,LV_TEXT_ALIGN_CENTER,0);legible(statusLabel);lv_obj_set_style_bg_color(statusLabel,color(theme.panel),0);lv_obj_set_style_bg_opa(statusLabel,LV_OPA_60,0);
    radarActivity=label(root,"",75,(radarTheme==dragon::VladTheme||radarTheme==dragon::LockPickingDevTheme)?48:84,210,F12,0xffbc76);lv_obj_set_style_text_align(radarActivity,LV_TEXT_ALIGN_CENTER,0);legible(radarActivity);lv_obj_add_flag(radarActivity,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(radarActivity,action,LV_EVENT_CLICKED,(void*)116);radarActivityCue=false;
    radarSummary=label(root,"",65,244,194,F12,theme.text);
    lv_obj_set_height(radarSummary,S(34));lv_obj_set_style_text_align(radarSummary,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_set_style_bg_color(radarSummary,color(dragon::RadarLabelBackground),0);lv_obj_set_style_bg_opa(radarSummary,LV_OPA_COVER,0);
    lv_obj_set_style_radius(radarSummary,S(5),0);lv_obj_add_flag(radarSummary,LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(radarSummary,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(radarSummary,action,LV_EVENT_CLICKED,(void*)159);
    trackingLabel=label(root,"",70,280,220,F12,theme.text);lv_obj_set_style_text_align(trackingLabel,LV_TEXT_ALIGN_CENTER,0);
    lv_obj_add_flag(trackingLabel,LV_OBJ_FLAG_CLICKABLE);lv_obj_add_event_cb(trackingLabel,action,LV_EVENT_CLICKED,(void*)152);
    auto* targets=button(root,"TARGETS",90,301,90,32,96);
    auto* tools=button(root,"TOOLS",187,301,78,32,2);
    auto* quiet=button(root,detector.quiet?LV_SYMBOL_MUTE:LV_SYMBOL_VOLUME_MAX,270,257,38,34,97);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
    lv_obj_set_pos(statusLabel,42,11);lv_obj_set_width(statusLabel,154);
    lv_label_set_long_mode(statusLabel,LV_LABEL_LONG_DOT);lv_obj_set_height(statusLabel,19);
    lv_obj_set_pos(radarActivity,35,40);lv_obj_set_width(radarActivity,170);
    lv_obj_set_pos(radarSummary,26,SCREEN_HEIGHT-84);lv_obj_set_size(radarSummary,188,34);
    lv_obj_set_pos(trackingLabel,32,SCREEN_HEIGHT-51);lv_obj_set_width(trackingLabel,176);legible(trackingLabel);
    setHidden(trackingLabel,true);
    lv_obj_set_pos(targets,6,SCREEN_HEIGHT-35);
    lv_obj_set_pos(tools,122,SCREEN_HEIGHT-35);
    for(auto* b:{targets,tools}){
      lv_obj_set_size(b,112,30);
      auto* caption=lv_obj_get_child(b,0);lv_obj_set_width(caption,104);lv_obj_center(caption);
    }
    lv_obj_set_pos(quiet,203,6);lv_obj_set_size(quiet,31,28);
    lv_obj_set_width(lv_obj_get_child(quiet,0),23);lv_obj_center(lv_obj_get_child(quiet,0));
#endif
#ifdef BOARD_WAVESHARE_185B
    lv_obj_set_pos(radarSummary,S(65),S(238));
    lv_obj_set_pos(trackingLabel,S(70),S(274));
    lv_obj_set_pos(targets,S(90),S(292));lv_obj_set_size(targets,S(90),S(44));
    lv_obj_set_pos(tools,S(184),S(292));lv_obj_set_size(tools,S(90),S(44));
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    const int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
    lv_obj_set_size(radar,width,height);
    const int toolbarY=dragon::rectangularRadarButton(0,width,height).y;
    const int statusWidth=std::min(width-32,326);
    lv_obj_set_pos(statusLabel,(width-statusWidth)/2,13);lv_obj_set_width(statusLabel,statusWidth);
    lv_obj_set_pos(radarActivity,(width-statusWidth)/2,38);lv_obj_set_width(radarActivity,statusWidth);
    lv_obj_set_pos(trackingLabel,16,toolbarY-25);lv_obj_set_width(trackingLabel,width-32);
    lv_obj_set_pos(radarSummary,16,toolbarY-66);lv_obj_set_size(radarSummary,width-32,40);
    unsigned index=0;
    for(auto* control:{targets,tools,quiet}){
      const auto b=dragon::rectangularRadarButton(index++,width,height);
      lv_obj_set_pos(control,b.x,b.y);lv_obj_set_size(control,b.w,b.h);
      lv_obj_set_style_pad_all(control,6,0);
      auto* caption=lv_obj_get_child(control,0);
      lv_obj_set_width(caption,lv_pct(100));lv_label_set_long_mode(caption,LV_LABEL_LONG_CLIP);
      lv_obj_set_style_text_font(caption,uiFont(F16),0);lv_obj_center(caption);
    }
#endif
    for(auto* b:{targets,tools,quiet}){lv_obj_set_style_bg_color(b,color(theme.panel),0);lv_obj_set_style_bg_opa(b,LV_OPA_80,0);lv_obj_set_style_border_color(b,color(theme.ring),0);lv_obj_set_style_border_opa(b,LV_OPA_60,0);if(locksport()||radarTheme==31)lv_obj_set_style_text_color(lv_obj_get_child(b,0),color(theme.text),0);}
    if(radarSleek()){
      const uint32_t hair=radarHairline(),plate=radarPlate();
      for(auto* o:{statusLabel,radarActivity}){lv_obj_set_style_bg_color(o,color(plate),0);lv_obj_set_style_bg_opa(o,LV_OPA_80,0);lv_obj_set_style_border_color(o,color(hair),0);lv_obj_set_style_border_opa(o,90,0);lv_obj_set_style_border_width(o,1,0);lv_obj_set_style_radius(o,S(10),0);lv_obj_set_style_pad_ver(o,1,0);}
      for(auto* b:{targets,tools,quiet}){lv_obj_set_style_bg_color(b,color(plate),0);lv_obj_set_style_border_color(b,color(hair),0);lv_obj_set_style_border_opa(b,140,0);}
    }
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
    if(radarTheme==0){
      for(auto* control:{targets,tools,quiet,statusLabel}){
        lv_obj_set_style_bg_color(control,color(theme.panel),0);
        lv_obj_set_style_bg_opa(control,LV_OPA_COVER,0);
      }
    }
#endif
  }else if(page==Menu){
#ifdef BOARD_WAVESHARE_185B
    menuWardriveAvailable=wardriveAvailable();
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    title("Tools");const char* tabs[]={"Recon","Utilities","System"};
#else
    title("COMMAND");const char* tabs[]={"ACTION","UTILITIES","SYSTEM"};
#endif
    for(int i=0;i<3;++i){
      auto* b=button(root,tabs[i],47+i*89,76,86,32,10+i);
      int tabWidth=S(86);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
      constexpr int margin=16,gap=8;
      tabWidth=(lv_disp_get_hor_res(nullptr)-2*margin-2*gap)/3;
      lv_obj_set_pos(b,margin+i*(tabWidth+gap),pageY(root,72));lv_obj_set_size(b,tabWidth,44);
#endif
      const int padding=S(5);
      lv_obj_set_style_pad_hor(b,padding,0);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
      auto* tabLabel=lv_obj_get_child(b,0);lv_obj_set_style_text_font(tabLabel,uiFont(F12),0);lv_obj_center(tabLabel);
#endif
      auto* caption=lv_obj_get_child(b,0);
      const auto* font=uiFont(F14);
      if(lv_txt_get_width(tabs[i],strlen(tabs[i]),font,0,LV_TEXT_FLAG_NONE)>tabWidth-2*padding-2)font=uiFont(F12);
      lv_obj_set_style_text_font(caption,font,0);
      lv_obj_set_width(caption,lv_pct(100));lv_label_set_long_mode(caption,LV_LABEL_LONG_CLIP);lv_obj_center(caption);
      if(menuTab==i)lv_obj_set_style_bg_color(b,color(uiColors().raised),0);
    }
    #ifndef BOARD_RADAR_LITE
    if(menuTab==0){
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
#ifdef BOARD_WAVESHARE_185B
      if(menuWardriveAvailable)button(root,"START WARDRIVE",57,114,246,36,7109);
#elif defined(BOARD_GPS_UART)
      button(root,gpsExternalConfig().enabled?"START WARDRIVE":"GPS SETUP",57,114,246,36,7109);
#else
      button(root,"START WARDRIVE",57,114,246,36,7109);
#endif
#ifdef BOARD_WAVESHARE_185B
      const int first=menuWardriveAvailable?156:115,step=menuWardriveAvailable?38:47,height=menuWardriveAvailable?32:40;
#else
      const int first=156,step=38,height=32;
#endif
      button(root,"Modes",57,first,119,height,7100);button(root,"Attacks",184,first,119,height,7103);
      button(root,"Wi-Fi",57,first+step,119,height,20);button(root,"Bluetooth",184,first+step,119,height,21);
      button(root,"History",57,first+2*step,119,height,60);button(root,"Hunt",184,first+2*step,119,height,57);
      button(root,"Radio tools",57,first+3*step,119,height,7102);button(root,"BLE Lab",184,first+3*step,119,height,7000);
#elif defined(BOARD_WAVESHARE_P4_KNOB)
      button(root,"Modes",57,109,119,35,int(p4ui::Action::Modes));button(root,"BLE Lab",184,109,119,35,int(p4ui::Action::BleLab));
      button(root,"Wi-Fi",57,151,119,35,20);button(root,"Bluetooth",184,151,119,35,int(p4ui::Action::BleContacts));
      button(root,"History",57,193,119,35,60);button(root,"Hunt",184,193,119,35,57);
      button(root,"Alerts",57,235,119,35,22);button(root,"Notebook",184,235,119,35,153);
#elif defined(BOARD_ESP_MOSAICO)
      button(root,"Modes",57,115,119,40,7100);button(root,"Radio tools",184,115,119,40,7102);
      button(root,"Wi-Fi",57,162,119,40,20);button(root,"Bluetooth",184,162,119,40,21);
      button(root,"History",57,209,119,40,60);button(root,"Hunt",184,209,119,40,57);
#else
      button(root,"Modes",57,115,119,40,7100);button(root,"Attacks",184,115,119,40,7103);button(root,"Wi-Fi",57,162,119,40,20);button(root,"Bluetooth",184,162,119,40,21);button(root,"History",57,209,119,40,60);button(root,"Hunt",184,209,119,40,57);button(root,"Radio tools",57,257,119,39,7102);button(root,"BLE Lab",184,257,119,39,7000);
#endif
    }
#else
    if(menuTab==0){button(root,"Wi-Fi",57,119,119,49,20);button(root,"Bluetooth",184,119,119,49,21);button(root,"History",57,176,119,49,60);button(root,"Hunt",184,176,119,49,57);button(root,"Detectors",57,233,119,45,61);button(root,"Activity",184,233,119,45,116);}
    #endif
    if(menuTab==1){button(root,dmac()?"Locksport\ncounter":locksport()?"Locksport\ntimer":"Stopwatch",57,119,119,49,130);button(root,"Clock",184,119,119,49,133);button(root,"My badge",57,176,119,49,50);
#if BOARD_HAS_NAND
    button(root,"Files",184,176,119,49,32);
#elif BOARD_HAS_STORAGE
    button(root,"SD files",184,176,119,49,32);
#else
    button(root,"Saved files",184,176,119,49,7104);
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
    button(root,"Activity",57,233,119,49,int(p4ui::Action::ActivityHub));
    button(root,"USB Drive",184,233,119,49,7120);}
#elif BOARD_HAS_MIC || defined(DRAGON_USB_DRIVE)
    // Voice Recorder, USB Drive and Activity (opens the saved
    // History) share one row, kept clear of the HOME button at the bottom.
#if BOARD_HAS_MIC
    button(root,"Voice\nRecorder",57,233,78,49,190);
#endif
#ifdef DRAGON_USB_DRIVE
    button(root,"USB\nDrive",141,233,78,49,7120);
#endif
    button(root,"Activity",225,233,78,49,60);}
#else
    if(badusbSupported()){button(root,"Activity",57,242,119,43,116);button(root,"BadUSB",184,242,119,43,7200);}
    else button(root,"Activity",79,242,202,43,116);}
#endif

    if(menuTab==2){
#ifdef BOARD_WATCHER
      button(root,"Settings",60,115,240,38,40);button(root,"Recon notebook",60,160,240,38,153);
      button(root,"Radio health",70,205,220,38,99);button(root,"Sleep",60,250,116,38,181);button(root,"Power off",184,250,116,38,180);
#elif defined(BOARD_WAVESHARE_185B)
      build185bSystem();
#elif defined(BOARD_WAVESHARE_P4_KNOB)
      {char resources[48];snprintf(resources,sizeof(resources),"SD resources: %s",ui185bResourceState());
      button(root,"Settings",60,115,240,32,40);button(root,resources,60,151,240,32,7111);
      button(root,"Recon notebook",60,187,240,32,153);button(root,"Radio health",70,223,220,32,99);
      button(root,"Sleep",60,259,116,32,181);button(root,"Power off",184,259,116,32,180);}
#elif defined(BOARD_AMOLED_175)
      button(root,"Settings",60,115,240,38,40);button(root,"GPS setup",60,160,240,38,7110);
      button(root,"Recon notebook",60,205,240,38,153);button(root,"Radio health",70,250,220,38,99);
#else
      button(root,"Settings",60,126,240,48,40);button(root,"Recon notebook",60,184,240,48,153);button(root,"Radio health",79,243,202,44,99);
#endif
    }
  }else if(page==BleViews){
    title("BLE VIEWS","Uses the current scan mode");body=scrollBody(88,178);
    row(body,"Bluetooth contacts","Signal/name sort / select for controls or Hunt",0,21);
    row(body,"Find My monitor","Live family counts / recent or retained contacts",1,7301);
    row(body,"iBeacon contacts","Recent filter / received identity details",2,7302);
    row(body,"BLE analyzer","Observed reports/sec / latest 60 samples",3,7303);
#ifndef BOARD_RADAR_LITE
    row(body,"Advertisement inspector","Complete received payloads retained in RAM",4,155);
#ifdef BOARD_WAVESHARE_P4_KNOB
    row(body,"Choose scan mode","Available passive survey modes",5,int(p4ui::Action::Modes));
#elif defined(BOARD_ESP_MOSAICO)
    row(body,"Choose scan mode","Available passive survey modes",5,7100);
#else
    row(body,"Choose scan mode","Modes includes passive and active surveys",5,7100);
#endif
#endif
    button(root,"Back to contacts",91,272,178,32,21);
  }else if(page==BleMonitor){
    title("FIND MY MONITOR","Read-only family observations");body=scrollBody(88,169);
    bleMonitorLabel=label(body,"Listening...",8,0,240,F12);updateBleMonitor();
    button(root,"Contacts",60,263,116,37,7304);button(root,"Back",184,263,116,37,7300);
  }else if(page==BleAnalyzer){
    title("BLE ANALYZER","Observed reports/sec");bleRateHistory.clear();bleRateHistory.sample(millis(),observedBleReports());
    bleRateLabel=label(root,"Waiting for one sample...",60,90,240,F12);
    bleRateGraph=lv_obj_create(root);lv_obj_remove_style_all(bleRateGraph);
    lv_obj_set_pos(bleRateGraph,S(60),pageY(root,130));lv_obj_set_size(bleRateGraph,S(240),pageY(root,212)-pageY(root,130));
    lv_obj_clear_flag(bleRateGraph,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(bleRateGraph,bleRateDraw,LV_EVENT_DRAW_MAIN,nullptr);
    label(root,"Last 60 samples (~1 s each).\nScan pauses/gaps lower counts.\nNot a measure of RF throughput.",60,222,240,F12,uiColors().muted);
#ifdef BOARD_WAVESHARE_206
    // The landscape Home control has a fixed pixel inset from the short edge.
    button(root,"Back to BLE views",91,274,178,26,7300);
#else
    button(root,"Back to BLE views",91,278,178,26,7300);
#endif
  }else if(page==Devices){
    int order[MAX_CONTACTS];deviceTotal=0;uint32_t now=millis();dragon::TargetPages groups;
    for(size_t i=0;i<MAX_CONTACTS;++i){auto& c=contacts[i];if(bleContactView()){if(!bleContactVisible(c,bleContactCategory(),bleRecentOnly,now))continue;}else if(!c.used || !c.packets || (filter==0&&!radarVisible(c,now)) || (filter==1&&c.ble)||(filter!=0&&now-c.seen>=60000))continue;order[deviceTotal++]=i;groups.add(visibleFamily(c,now,detector.families));}
    std::sort(order,order+deviceTotal,[now](int a,int b){if(bleContactView())return bleContactBefore(contacts[a],contacts[b],bleContactSort);if(filter==0){auto ga=dragon::targetGroup(visibleFamily(contacts[a],now,detector.families)),gb=dragon::targetGroup(visibleFamily(contacts[b],now,detector.families));if(ga!=gb)return ga<gb;}return preferContact(contacts[a],contacts[b],now);});
    devicePages=std::max(1,filter==0?int(groups.pages()):(deviceTotal+9)/10);devicePage=constrain(devicePage,0,devicePages-1);deviceRows=0;
    auto slice=groups.slice(devicePage);int first=filter==0?slice.offset:devicePage*10;int limit=filter==0?first+slice.count:std::min(first+10,deviceTotal);
    const char* contactHeading=filter==0?"RADAR TARGETS":filter==1?"WI-FI CONTACTS":"BLE CONTACTS";
    if(filter==FindMyContacts)contactHeading="FIND MY / DULT";
    if(filter==IBeaconContacts)contactHeading="IBEACON CONTACTS";
#ifdef BOARD_WAVESHARE_P4_KNOB
    if(filter==P4RecentContacts)contactHeading="NEARBY CONTACTS";
#endif
    title(contactHeading,filter==0?dragon::targetGroupName(slice.group):bleContactView()?(filter==2||bleRecentOnly?"Recent: <60s / refresh for changes":"All retained RAM / refresh for changes"):nullptr);
    if(bleContactView()){
      if(filter==2){button(root,bleContactSort==BleContactSort::Signal?"Sort: signal":"Sort: name",60,88,116,31,7305);button(root,"BLE views",184,88,116,31,7300);}
      else {button(root,bleContactSort==BleContactSort::Signal?"Signal":"Name",60,88,74,31,7305);button(root,bleRecentOnly?"Recent":"All RAM",143,88,74,31,7306);button(root,"Views",226,88,74,31,7300);}
      body=scrollBody(126,142);
    }else
#ifdef BOARD_WAVESHARE_P4_KNOB
    if(filter==1){
      button(root,"Channel visualizer",76,87,208,33,int(p4ui::Action::Channels));
      body=scrollBody(126,142);
    }else
#endif
      body=scrollBody(88,180);
    for(int k=first;k<limit&&deviceRows<10;++k){auto& c=contacts[order[k]];deviceKeys[deviceRows]=contactKey(c);
      char mac[18],sub[96];displayMac(c.mac,mac);auto flags=deviceRules(contactKey(c));
      snprintf(sub,sizeof(sub),"%d dBm / %lus / %s%s",c.rssi,(unsigned long)((now-c.seen)/1000),flags&RuleWatch?"WATCH / ":flags&RuleIgnore?"IGNORED / ":"",dragon::familyName(visibleFamily(c,now,detector.families)));
      row(body,contactPageTitle(order[k],mac).c_str(),sub,deviceRows,6000+deviceRows,familyColor(visibleFamily(c,now,detector.families)));++deviceRows;
    }
    if(!deviceRows){
#ifdef BOARD_WAVESHARE_P4_KNOB
      label(body,p4RadarStatus(),10,30,230);
#else
      label(body,"Listening...\nNo recent targets",10,30,230);
#endif
    }
    button(root,"<",68,274,40,31,114);char pages[30];snprintf(pages,sizeof(pages),"%d/%d",devicePage+1,devicePages);label(root,pages,118,280,60,F12);
    button(root,">",180,274,40,31,115);button(root,LV_SYMBOL_REFRESH,230,274,50,31,25);
  }else if(page==Details){
    title("DEVICE DETAILS");body=scrollBody(88,169);if(selectionValid()){auto& c=contacts[selected];char mac[18];displayMac(c.mac,mac);
#ifdef BOARD_WAVESHARE_P4_KNOB
      const char* countLabel=c.ble?"Adverts heard: ":"AP sightings: ";
#else
      const char* countLabel="Frames: ";
#endif
      String s=contactPageTitle(selected,mac)+"\n"+mac+"\n\n"+dragon::familyName(c.match.family)+"\n"+dragon::confidenceName(c.match.confidence)+"\n"+(detector.privacy?"Evidence hidden by privacy mode":c.match.evidence)+"\n\n"+String(c.rssi)+" dBm  |  "+(c.ble?"BLE":String("CH ")+c.channel)+"\n"+c.signal.quality()+" / "+c.signal.direction()+"\nLast seen "+String((millis()-c.seen)/1000)+"s ago\n"+countLabel+String(c.packets);
      if(trafficFresh(c,millis()))s+="\n\nTraffic: "+String(dragon::familyName(c.trafficFamily))+"\n"+(detector.privacy?String("Evidence hidden"):String(c.trafficEvidence))+"\nHunt follows this observed address, not a proven attacker.";
#ifndef BOARD_RADAR_LITE
      if(c.ble&&notebookAdverts)for(unsigned i=0;i<dragon::notebook::Capacity;++i){const auto& a=notebookAdverts[i];if(a.used&&a.type==c.addressType&&!memcmp(a.mac,c.mac,6)){appendIBeaconDetails(s,a);break;}}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
      if(!c.ble)s+="\nAdvertised Wi-Fi security: "+String(p4_ap_security_name(c.apSecurity));
#endif
      if(c.drone.valid && !detector.privacy){if(c.drone.hasId)s+="\nRemote ID: "+String(c.drone.id);if(c.drone.hasLocation){s+="\nAircraft: "+String(c.drone.latitude,6)+", "+String(c.drone.longitude,6)+"\nPosition age: "+String((millis()-c.drone.locationAt)/1000)+"s";if(c.drone.altitude>-1000)s+="\nAltitude WGS84: "+String(c.drone.altitude,1)+" m";if(c.drone.speed<255)s+="\nSpeed: "+String(c.drone.speed,1)+" m/s";}if(c.drone.hasOperator)s+="\nOperator location: "+String(c.drone.operatorLatitude,6)+", "+String(c.drone.operatorLongitude,6)+"\nOperator position age: "+String((millis()-c.drone.operatorAt)/1000)+"s";s+="\nBroadcast data; not authenticated.";}
      s+="\n\nIdentity and activity unverified. Signal strength is not distance.";
      if(const char* vendor=dragon::registeredVendor(c.mac,c.ble,c.addressType))s+="\n\nIEEE address registrant:\n"+String(vendor)+"\nRegistry ownership is not product identification.";
      int evidenceY=0;
#ifdef BOARD_WAVESHARE_P4_KNOB
      if(c.ble){button(body,"Inspect advertisement",8,0,240,36,p4InspectContact);evidenceY=46;}
#elif !defined(BOARD_RADAR_LITE)
#ifndef BOARD_ESP_MOSAICO
      if(c.ble){button(body,"BLE TOOLKIT",8,0,240,36,7001);button(body,"GATT CLONE TOOLS",8,44,240,36,7002);evidenceY=92;}
#endif
#endif
      label(body,s.c_str(),8,evidenceY,240);
      button(root,"Controls",52,263,124,37,56);
      button(root,"Hunt signal",184,263,124,37,52);
    }else label(body,"Contact expired. Return to the radar and select again.",8,0,240);
  }else if(page==Hunt){
#ifdef BOARD_WAVESHARE_P4_KNOB
    title("DRAGON HUNT","Wi-Fi and Bluetooth signal strength");
#else
    title("DRAGON HUNT",reconRadio()?"Selected survey mode owns this radio":"Target priority / both radios scanning");
#endif
    if(trackedContact<0){label(root,"Choose a target, then HUNT.\nWalk and compare the signal.\nStronger readings move inward.",65,125,234,F14);button(root,"Nearby contacts",75,230,210,44,
#ifdef BOARD_WAVESHARE_P4_KNOB
      96
#else
      21
#endif
    );}
    else {
      auto& c=contacts[trackedContact];char mac[18];displayMac(c.mac,mac);auto* name=label(root,contactPageTitle(trackedContact,mac).c_str(),65,92,230,F14,uiColors().accent);lv_obj_set_style_text_align(name,LV_TEXT_ALIGN_CENTER,0);
      huntValue=label(root,"LISTENING",70,119,220,F20,uiColors().accent);lv_obj_set_style_text_align(huntValue,LV_TEXT_ALIGN_CENTER,0);
      huntGauge=lv_bar_create(root);lv_obj_set_pos(huntGauge,S(70),S(151));lv_obj_set_size(huntGauge,S(220),S(14));lv_bar_set_range(huntGauge,-105,-25);lv_obj_set_style_bg_color(huntGauge,color(uiColors().raised),0);lv_obj_set_style_bg_color(huntGauge,color(uiColors().accent),LV_PART_INDICATOR);
      huntMeta=label(root,"Waiting for target",62,172,240,F12,uiColors().muted);lv_obj_set_style_text_align(huntMeta,LV_TEXT_ALIGN_CENTER,0);
      huntGraph=lv_obj_create(root);lv_obj_remove_style_all(huntGraph);lv_obj_set_pos(huntGraph,S(60),S(219));lv_obj_set_size(huntGraph,S(240),S(43));lv_obj_add_event_cb(huntGraph,huntDraw,LV_EVENT_DRAW_MAIN,nullptr);
      button(root,"Mark",62,272,76,31,58);button(root,"Target",144,272,76,31,59);button(root,"Stop",226,272,72,31,54);
    }
  }else if(page==Notebook){
    title("RECON NOTEBOOK","Scanning stays active");body=scrollBody();auto& t=notebookCounters;
    row(body,"BLE advertisement inspector","Payload / company / services / changes",0,155);
#ifdef BOARD_WAVESHARE_P4_KNOB
    row(body,"Wi-Fi channels","Access points and peak signal by channel",1,int(p4ui::Action::Channels));
    row(body,"Beacon summary","Received iBeacon and Eddystone reports",2,int(p4ui::Action::Beacons));
    row(body,"Recon sessions","Record Wi-Fi or BLE observations to your SD card",3,p4SessionsOpen);
#else
    row(body,"Probe-request inventory","Requested Wi-Fi names / raw SSID export",1,154);
    row(body,"Refresh snapshot","USB flasher downloads both CSV tables",2,153);
    String s=String("Wi-Fi frames: ")+t.frames+"\nBeacons: "+t.beacons+"\nProbes: "+t.probes+"\nDisconnect: "+t.disconnect+"\nEAPOL: "+t.eapol+"\nM1 / M2 / M3 / M4: "+t.keyMessages[1]+" / "+t.keyMessages[2]+" / "+t.keyMessages[3]+" / "+t.keyMessages[4]+"\nPMKID observations: "+t.pmkid+"\nSAE commit: "+t.sae+"\nRetries: "+t.retries+"\n\nIEEE vendor prefixes: "+dragon::vendorRegistryCount()+"\nUncached BLE frames: "+notebookRejected+"\n\nCounts are observations, not proof of a valid handshake. Tables retain up to 96 entries each in RAM.";
    label(body,s.c_str(),7,190,240,F12);
#endif
  }else if(page==NotebookProbes||page==NotebookBle
#ifdef BOARD_WAVESHARE_P4_KNOB
           ||page==P4GattPicker
#endif
  ){
    bool ble=page!=NotebookProbes;
#ifdef BOARD_WAVESHARE_P4_KNOB
    if(page==P4GattPicker)title("GATT SERVICES","Choose a nearby device");
    else
#endif
    title(ble?"BLE INSPECTOR":"PROBE INVENTORY","Refresh updates this snapshot");
    body=scrollBody(88,178);
    unsigned order[dragon::notebook::Capacity],count=0;for(unsigned i=0;i<dragon::notebook::Capacity;++i)if(ble?(notebookAdverts&&notebookAdverts[i].used):(notebookProbes&&notebookProbes[i].used))order[count++]=i;
    auto seen=[&](unsigned i){return ble?notebookAdverts[i].seen:notebookProbes[i].seen;};uint32_t now=millis();std::sort(order,order+count,[&](unsigned a,unsigned b){return uint32_t(now-seen(a))<uint32_t(now-seen(b));});
    notebookPage=std::min<unsigned>(notebookPage,count?(count-1)/10:0);notebookRows=0;
    for(unsigned j=notebookPage*10;j<count&&notebookRows<10;++j){unsigned i=order[j];char mac[18],sub[128];
      if(ble){
        auto& a=notebookAdverts[i];displayMac(a.mac,mac);
        auto d=dragon::lab::inspectAdvertisement(a.data,a.length,a.boundary);
        snprintf(sub,sizeof(sub),"%d dBm / %lus / %lu changes",a.rssi,(now-a.seen)/1000,a.changes);
        auto& key=notebookKeys[notebookRows];memcpy(key.mac,a.mac,6);key.radio=1;key.addressType=a.type;
        String top=String(mac)+" / "+d.protocol;
#ifdef BOARD_WAVESHARE_P4_KNOB
        const int index=findContact(key);
        if(index>=0 && contacts[index].name[0])top=contactPageTitle(index,mac)+" / "+d.protocol;
        if(page==P4GattPicker){
          if(const char* reason=p4GattUnavailable(a.mac,a.type))snprintf(sub,sizeof(sub),"%s",reason);
          else snprintf(sub,sizeof(sub),"Connectable / %d dBm",a.rssi);
        }
#endif
        row(body,top.c_str(),sub,notebookRows,8000+notebookRows);
      }
      else {auto& a=notebookProbes[i];displayMac(a.mac,mac);char name[33];dragon::safeText(name,sizeof(name),a.ssid,a.length);snprintf(sub,sizeof(sub),"%s / CH%u / %d dBm / %lu frames",mac,a.channel,a.rssi,a.count);row(body,a.length?displayName(name).c_str():"Wildcard probe",sub,notebookRows,0);}
      ++notebookRows;
    }
    if(!count)label(body,"Listening...\nNo observations yet.",8,20,238);
    button(root,"<",65,274,40,31,156);String p=String(notebookPage+1)+"/"+std::max(1u,(count+9)/10);label(root,p.c_str(),114,280,60,F12);button(root,">",180,274,40,31,157);button(root,LV_SYMBOL_REFRESH,232,274,48,31,158);
  }else if(page==NotebookDetail){
    title("ADVERTISEMENT","Latest complete received payload");body=scrollBody();auto& a=notebookSelection;auto d=dragon::lab::inspectAdvertisement(a.data,a.length,a.boundary);char mac[18];displayMac(a.mac,mac);
    String s=String(mac)+"\nAddress type: "+a.type+"\n"+a.rssi+" dBm / "+a.count+" observations\nAdvert changes: "+a.changes+"\n\n"+d.protocol+"\nService: "+(d.service?d.service:"Unresolved / not advertised")+"\nCompany: "+(d.company==0xffff?String("Not advertised"):String(dragon::lab::companyName(d.company))+" ("+String(d.company,HEX)+")")+"\nAppearance: "+d.appearance;
    if(d.hasPower)s+="\nAdvertised TX power: "+String(d.power)+" dBm";
    appendIBeaconDetails(s,a);
#ifdef BOARD_WAVESHARE_P4_KNOB
    if(!detector.privacy)p4ListAdvertisedServices(s,a);
#endif
    if(const char* v=dragon::registeredVendor(a.mac,true,a.type))s+="\nAddress registrant: "+String(v);
    s+="\n\n"+String(a.length)+" bytes / "+a.boundary+" advertisement bytes\n";
    if(detector.privacy)s+="Payload hidden by privacy mode";else for(unsigned i=0;i<a.length;++i){char b[4];snprintf(b,4,"%02x ",a.data[i]);s+=b;if(i%8==7)s+='\n';}
#ifdef BOARD_WAVESHARE_P4_KNOB
    button(body,"Compare advertisements",5,0,240,36,p4ChangesOpen);
    button(body,"GATT services",5,42,240,36,p4GattOpen);
    label(body,s.c_str(),8,88,240,F12);
#else
    label(body,s.c_str(),8,0,240,F12);
#endif
  }else if(page==Activity){
#ifdef BOARD_WAVESHARE_P4_KNOB
    title("RADIO ACTIVITY","Passive radio discovery");
#else
    title("RADIO ACTIVITY","Observed traffic / possible attacks");
#endif
    body=scrollBody(88,178);activityLabel=label(body,"Listening...",5,0,246,F12);
    button(root,"Events",63,272,105,32,22);
#ifdef BOARD_WAVESHARE_P4_KNOB
    button(root,"Channels",184,272,113,32,int(p4ui::Action::Channels));
#else
    button(root,"Channels",184,272,113,32,23);
#endif
  }else if(page==Detectors){
    title("DETECTION FILTERS","Priority devices alert; trackers stay as dots");body=scrollBody();
    row(body,detector.minimum==Confidence::Low?"Other alerts: all matches":detector.minimum==Confidence::Medium?"Other alerts: medium +":"Other alerts: strong only","Axon / cameras / glasses / drones / Flipper bypass",0,62);
    row(body,axonPriority?"Axon priority: ON":"Axon priority: OFF","First hit; every AXEOFF / Axon match",1,151);
    for(unsigned i=2;i<unsigned(Family::Count);++i){auto f=Family(i);if(f==Family::Adult)continue;String text=String(detector.enabled(f)?"ON  ":"OFF  ")+dragon::familyName(f);row(body,text.c_str(),"Tap to enable or disable this family",i,4000+i);}
  }else if(page==Controls){
    title("TARGET CONTROLS");body=scrollBody();char mac[18];displayMac(controlKey.mac,mac);uint8_t flags=deviceRules(controlKey);
    row(body,mac,"Rules match this radio/address only",0,0);
    row(body,flags&RuleWatch?"Watch: ON":"Watch: OFF","Priority alert when this address is observed",1,65);
    row(body,flags&RuleIgnore?"Ignore: ON":"Ignore: OFF","Mute alerts and hide from radar",2,66);
    row(body,flags&RuleSnooze?"Snoozed until restart":"Snooze until restart","Tap to toggle temporary silence",3,67);
    row(body,"Hunt this address","Random-address rotation can lose the target",4,68);
  }else if(page==Rules){
    title("WATCH / IGNORE LIST","Tap an entry to manage its rules");body=scrollBody();int n=0;
    for(size_t i=0;i<RULE_LIMIT;++i){uint8_t flags;dragon::DeviceKey key;if(!ruleAt(i,key,flags))continue;ruleKeys[n]=key;char mac[18];displayMac(key.mac,mac);String s=String(flags&RuleWatch?"WATCH ":"")+(flags&RuleIgnore?"IGNORED ":"")+(flags&RuleSnooze?"SNOOZED":"");row(body,mac,s.c_str(),n,5000+n);++n;}
    if(!n)label(body,"No saved rules.\nOpen any target's Controls\nto watch, ignore, or snooze it.",6,28,244);
  }else if(page==History){
    title("DETECTION HISTORY",historyReady?"Stored locally / most recent first":"Flash history unavailable");body=scrollBody(88,180);
    int order[HISTORY_LIMIT];for(size_t i=0;i<historyCount;++i)order[i]=i;
    std::sort(order,order+historyCount,[](int a,int b){return int32_t(historyRecords[a].sequence-historyRecords[b].sequence)>0;});
    historyPage=constrain(historyPage,0,int(historyCount?((historyCount-1)/10):0));historyRows=0;
    for(size_t k=historyPage*10;k<historyCount&&historyRows<10;++k){auto& r=historyRecords[order[k]];historyKeys[historyRows]=r.key;historyFamilies[historyRows]=r.family;char mac[18],sub[90];displayMac(r.key.mac,mac);snprintf(sub,sizeof(sub),"%s / peak %d dBm / %lu visits",dragon::familyName(Family(r.family)),r.peak,(unsigned long)r.encounters);row(body,*r.name?displayName(r.name).c_str():mac,sub,historyRows,3000+historyRows,familyColor(Family(r.family)));++historyRows;}
    if(!historyCount)label(body,detector.history?"No observations saved yet.\nFirst matches are recorded.":"Persistent history is disabled.\nEnable it in Settings.",6,28,244);
    button(root,"<",70,274,40,31,110);button(root,"Events",116,274,84,31,22);button(root,">",206,274,40,31,111);button(root,"Clear",252,274,55,31,112);
  }else if(page==HistoryDetail){
    title("SAVED EVIDENCE");body=scrollBody(88,169);auto& r=historySelection;char mac[18];displayMac(r.key.mac,mac);
    String s=displayName(r.name)+"\n"+mac+"\n\n"+dragon::familyName(Family(r.family))+"\n"+dragon::confidenceName(Confidence(r.confidence))+"\n"+(detector.privacy?"Evidence hidden":r.evidence)+"\nPeak "+String(r.peak)+" dBm / last "+String(r.rssi)+" dBm\nEncounters: "+String(r.encounters);
    if(r.lastEpoch){time_t epoch=r.lastEpoch;struct tm tm;gmtime_r(&epoch,&tm);char date[40];strftime(date,sizeof(date),"\nLast seen: %Y-%m-%d\n%H:%M:%S UTC",&tm);s+=date;}else s+="\nLast seen: "+String(r.lastUptime/1000)+"s into recorded boot\nClock was not synchronized.";
    label(body,s.c_str(),8,0,240);button(root,"Controls",52,263,124,37,69);button(root,"Hunt signal",184,263,124,37,70);
  }else if(page==Alerts){
    title("OBSERVATIONS","Pattern evidence, not proof of intent");body=scrollBody();uint32_t count=std::min<uint32_t>(alertTotal,MAX_ALERTS);
    if(!count)label(body,"No alerts observed.\nScan gaps and silent devices\ncan hide activity.",6,25,246);
    for(uint32_t i=0;i<count;++i){auto& a=alerts[(alertTotal-1-i)%MAX_ALERTS];String s=String(a.at/1000)+"s  "+a.title+(a.count>1?String("  x")+a.count+", last "+(millis()-a.last)/1000+"s ago":String())+"\n"+(detector.privacy?"Details hidden by privacy mode":a.detail);auto* l=label(body,s.c_str(),4,i*110,244,F12);lv_obj_set_height(l,S(104));}
  }else if(page==Channels){
    title("CHANNEL ACTIVITY","Frames / second of observed dwell time");body=scrollBody();for(int ch=1;ch<=11;++ch){char s[96];float rate=channelDwellMs[ch]?channelFrames[ch]*1000.0/channelDwellMs[ch]:0;snprintf(s,sizeof(s),"CH %02d     %.1f f/s     %lus",ch,rate,(unsigned long)(channelDwellMs[ch]/1000));row(body,s,channelLock==ch?"Priority channel; full sweeps continue":"Tap to prioritize this channel",ch-1,200+ch);}
    button(root,"Auto",215,307,52,31,200);

#if BOARD_HAS_STORAGE
  }else if(page==Files){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    title(directory.startsWith("/music")?"MUSIC":BOARD_HAS_NAND?"FILES":"SD CARD",directory.c_str());
#else
    title("SD CARD",directory.c_str());
#endif
    loadFiles();body=scrollBody();
    if(!sdReady)label(body,BOARD_HAS_NAND?"Device storage unavailable.\nCheck storage diagnostics.":"SD card unavailable.\nInsert FAT32 card and restart.",5,20,244);
    else{row(body,".. / Parent",fileCount?
#if BOARD_HAS_MIC
      "Tap a folder, text or WAV file"
#else
      "Tap a folder or text file"
#endif
      :"This folder is empty",0,39);for(int i=0;i<fileCount;++i){String name=files[i].path.substring(files[i].path.lastIndexOf('/')+1);String sub=files[i].dir?"Folder":String(files[i].size/1024)+" KB";row(body,name.c_str(),sub.c_str(),i+1,2000+i);}if(filesTruncated)label(body,"First 96 entries shown",5,(fileCount+1)*59,235);}

#endif
#if BOARD_HAS_MIC
  }else if(page==Recorder){
    buildRecorder();
  }else if(page==Player){
    buildPlayer();
#endif
  }else if(page==Audio){
    title("AUDIO / HUNT",audioReady()?"Device melodies & signal feedback":"Speaker unavailable");body=scrollBody();int n=0;
    if(!audioReady()){label(body,"No speaker on this board.\nRadar, visual alerts and\nRSSI hunting remain available.",6,12,244);}
    else {
    String sound=String("Sound level: ")+dragon::audioLevelLabel(audioLevel());row(body,sound.c_str(),"Tap: Silent / Medium / High",n++,85);
    row(body,huntSound?"Hunt feedback: ON":"Hunt feedback: OFF","Pitch & cadence follow signal strength",n++,86);
    String focus=audioFocus<0?"Audio focus: OFF":String("Focus: ")+dragon::familyName(Family(audioFocus));row(body,focus.c_str(),"Off / Axon / ALPR + Flock + Raven / Glasses",n++,87);
    row(body,"Preview Axon alert",audioLevel()==dragon::AudioLevel::Silent?"Choose Medium or High first":"Plays once at the selected sound level",n++,88);
    row(body,"Preview glasses alert",audioLevel()==dragon::AudioLevel::Silent?"Choose Medium or High first":"Short, simple chime",n++,94);
    row(body,"Customize with USB web UI","RTTTL editor beside Badge Studio",n++,95);
    row(body,"Stop current sound","Quiet mode mutes automatic feedback",n++,34);
    }
#ifdef BOARD_CHAIN_CAPTAIN
  }else if(page==ChainModules){
    title("CHAIN MODULES");body=scrollBody();int n=0;
    row(body,"Connection status",chainSummary().c_str(),n++,8101);
    String light=String("Current: ")+chainBrightness()+"% / OK to change";
    row(body,"Matrix brightness",light.c_str(),n++,8102);
    row(body,"Test body-camera alert","Alternating red / blue police lights",n++,8103);
    row(body,"Test tracker alert","Cyan marker and current alert sound",n++,8104);
    row(body,"Sound settings","Tests respect quiet mode and sound level",n++,31);
#endif
  }else if(page==Settings){
    title("SETTINGS");body=scrollBody();int n=0;
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
    lv_obj_set_y(lv_obj_get_child(root,0),10);
    lv_obj_set_y(lv_obj_get_child(root,1),SCREEN_HEIGHT-34);
    lv_obj_set_y(body,42);lv_obj_set_height(body,SCREEN_HEIGHT-84);
#endif
    row(body,"Time","Set hours, minutes and AM / PM",n++,160);
    row(body,"Date","Set month, day and year",n++,162);
    row(body,"Clock sync & time zone","USB sync / local UTC offset",n++,163);
#ifdef BOARD_WAVESHARE_185B
    row(body,"External GPS",gpsExternalConfig().enabled?"UART enabled / receiver status and baud":"Off / optional GPS on the UART connector",n++,7110);
#endif
    row(body,"Orientation","Choose a saved fixed angle",n++,135);
    row(body,"Display & timeouts","Brightness, dimming and screen off",n++,71);
    row(body,"Theme & radar labels",radarThemeNames[radarTheme],n++,117);
    if(audioReady()){String sound=String("Sound level: ")+dragon::audioLevelLabel(audioLevel());row(body,sound.c_str(),"Tap: Silent / Medium / High",n++,85);}
    row(body,"Audio & hunt tones","Sound level, target focus and RTTTL alerts",n++,31);
#ifdef BOARD_CHAIN_CAPTAIN
    row(body,"Chain modules","RGB matrix, buzzer and output tests",n++,8100);
#endif
    row(body,"Detection filters","Radar families / audible alert threshold",n++,61);
#ifndef BOARD_WAVESHARE_P4_KNOB
    row(body,activeBle?"BLE scan: ACTIVE":"BLE scan: PASSIVE",activeBle?"Requests scan-response names; transmits":"Listen only; tap for scan-response names",n++,98);
#endif
    row(body,"Radio health","Queue, memory and reception diagnostics",n++,99);
    row(body,"Recon notebook","Passive BLE / Wi-Fi details and USB export",n++,153);
    row(body,"Watch / ignore list","Manage saved and snoozed addresses",n++,64);
    row(body,detector.autoQuiet==0?"Alert again: after restart":detector.autoQuiet==10?"Alert again: 60 min away":"Alert again: 15 min away","One alert per device visit; repeats are counted",n++,72);
    row(body,detector.quiet?"Quiet mode: ON":"Quiet mode: OFF","Hide normal popups; continue history",n++,73);
    row(body,detector.history?"Flash history: ON":"Flash history: OFF","512 unique records / USB CSV export",n++,74);
    row(body,detector.privacy?"Display privacy: ON":"Display privacy: OFF","Mask addresses, names and coordinates",n++,75);
    row(body,candidatesOnly?"Radar: candidates":"Radar: all contacts","Show filtered candidates or nearby traffic",n++,53);
#ifdef BOARD_WAVESHARE_P4_KNOB
    row(body,"Passive radar",p4RadarStatus(),n++,99);
#else
    row(body,"Detection: always on","Hunt, badge and menus keep both radios scanning",n++,99);
#endif
    row(body,"Signal smoothing",detector.smoothingMs==600?"Fast / 0.6 s":detector.smoothingMs==1800?"Balanced / 1.8 s":"Steady / 4 s",n++,76);
#ifndef BOARD_WAVESHARE_P4_KNOB
    row(body,foxTransmit()?"Fox beacon: TRANSMITTING":"Fox beacon: OFF","Opt in to a public Dragon training beacon",n++,77);
#endif
#ifdef BOARD_STOPWATCH
    row(body,alertVibration?"Vibration: ON":"Vibration: OFF","Built-in StopWatch motor",n++,79);
#endif
#ifdef BOARD_ESP_MOSAICO
    row(body,alertVibration?"Vibration: ON":"Vibration: OFF","Detection alerts / quiet mode stays silent",n++,79);
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
    row(body,alertVibration?"Alert vibration: ON":"Alert vibration: OFF","Buzz on a new alert / quiet mode stays silent",n++,79);
    {extern const char* p4KnobClickName();String clicks=String("Knob clicks: ")+p4KnobClickName();row(body,clicks.c_str(),"Off / Light / Medium / Strong",n++,186);}
#endif
#if defined(BOARD_WAVESHARE_P4_KNOB)
    row(body,"Advertisement inspector","Company, services and last received payload",n++,155);
    row(body,"SD files","Browse sessions, event logs and media",n++,32);
#elif defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_185B) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))
    row(body,"Capture studio",sdReady?(BOARD_HAS_NAND?"Wi-Fi + BLE / device storage / Stop saves":"Wi-Fi + BLE / SD streaming / Stop saves"):"RAM capture / Stop then Save",n++,7105);
    row(body,"Saved captures",sdReady?(BOARD_HAS_NAND?"Device files / USB download":"SD files / USB download"):"Internal files / USB download",n++,7104);
#else
    row(body,"Capture studio","Record Wi-Fi / BLE to internal flash",n++,7105);
    row(body,"Saved captures","Internal flash files / USB download",n++,7104);
#endif
#if BOARD_HAS_STORAGE
    row(body,loggingEnabled&&sdReady?"Event logging: ON":"Event logging: OFF",sdReady?sessionPath.c_str():(BOARD_HAS_NAND?"Requires available device storage":"Requires a mounted SD card"),n++,43);
#if defined(BOARD_AMOLED_175)
    row(body,"Capture studio",sdReady?"Wi-Fi + BLE / SD streaming / Stop saves":"RAM capture / Stop then Save",n++,7105);
#elif !defined(BOARD_WATCHER) && !defined(BOARD_WAVESHARE_185B) && !defined(BOARD_WAVESHARE_P4_KNOB)
    row(body,captureEnabled?"PCAP: recording":"PCAP: stopped",sdReady?"Raw 802.11 / 16 MB per capture":(BOARD_HAS_NAND?"Requires available device storage":"Requires a mounted SD card"),n++,24);
#endif
#endif
    row(body,"Boot to radar","Clear the saved badge startup choice",n++,55);
    row(body,detector.enabled(Family::Adult)?"Adult Mode (18+): ON":"Adult Mode (18+): OFF","Opt-in passive BLE candidates / live only",n++,184);
  }else if(page==Stopwatch){
    dismissNotice();lv_obj_set_style_bg_color(root,color(locksport()?locksportBg():uiColors().bg),0);buildChronographFrame();
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    title(radarTheme==dragon::LockPickingDevTheme?"":locksport()?"LOCKSPORT TIMER":"CHRONOGRAPH",radarTheme==dragon::LockPickingDevTheme?nullptr:"Precision stopwatch");
#else
    if(locksport()){
      if(radarTheme!=dragon::PersonalThemeId&&!covert()&&!dmac()&&!lpl()&&!lpu()&&!sparrows()&&!vectorPotential()&&!argyle()&&!lawLockTools()&&!moki()&&!delta44()&&radarTheme!=dragon::VladTheme&&radarTheme!=dragon::LockPickingDevTheme){circleLogo(root,&radar_logo_toool,20);centered(label(root,"LOCKSPORT TIMER",48,74,264,F20,locksportAccent()));}
#ifdef BOARD_WAVESHARE_185B
      auto* home=button(root,LV_SYMBOL_HOME,130,305,100,35,1);lv_obj_set_ext_click_area(home,S(10));
#else
      button(root,LV_SYMBOL_HOME,149,307,62,lawLockTools()?23:33,1);
#endif
    }else if(radarTheme!=dragon::PersonalThemeId&&radarTheme!=CanCommanderTheme)title("CHRONOGRAPH","Precision stopwatch");
#endif
    timerState=label(root,"",50,lawLockTools()?112:locksport()?106:98,260,F12,locksport()?locksportAccent():uiColors().accent);centered(timerState);
    timerValue=label(root,"00:00.00",33,locksport()?136:130,294,FTIMER,locksport()?locksportInk():uiColors().ink);centered(timerValue);
    timerLap=label(root,"",50,184,260,F14,uiColors().muted);centered(timerLap);
    timerStartButton=button(root,"START",55,220,122,47,131);timerSecondary=button(root,"LAP",184,220,122,47,132);
    for(auto* b:{timerStartButton,timerSecondary}){lv_obj_set_style_bg_color(b,color(uiColors().surface),0);lv_obj_set_style_border_color(b,color(uiColors().border),0);}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    if(locksport())timerSplit=button(root,"SPLIT",65,278,72,28,168);
    auto* laps=button(root,locksport()?"LOG":"LAPS",locksport()?144:70,278,72,28,134);
    auto* tools=button(root,"TOOLS",223,278,72,28,2);
    const int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
    const int stateY=height/4-4;
    lv_obj_set_y(timerState,stateY);lv_obj_set_y(timerValue,stateY+34);lv_obj_set_y(timerLap,stateY+91);
    auto place=[&](lv_obj_t* b,int index,int columns,int y,int height){
      constexpr int margin=16,gap=10;
      const int w=(width-2*margin-gap*(columns-1))/columns;
      lv_obj_set_pos(b,margin+index*(w+gap),y);lv_obj_set_size(b,w,height);
      lv_obj_set_width(lv_obj_get_child(b,0),lv_pct(100));
    };
    place(timerStartButton,0,2,height-188,52);place(timerSecondary,1,2,height-188,52);
    const int columns=timerSplit?3:2;
    if(timerSplit)place(timerSplit,0,columns,height-126,50);
    place(laps,columns-2,columns,height-126,50);place(tools,columns-1,columns,height-126,50);
#else
    if(locksport()){timerSplit=button(root,"SPLIT",65,278,72,28,168);button(root,"LOG",144,278,72,28,134);}else button(root,"LAPS",70,278,70,28,134);button(root,"TOOLS",223,278,72,28,2);
#endif
    for(unsigned i=0;i<lv_obj_get_child_cnt(root);++i){auto* b=lv_obj_get_child(root,i);if(lv_obj_check_type(b,&lv_btn_class)){lv_obj_set_style_bg_color(b,color(locksport()?(uiColors().surface):uiColors().surface),0);lv_obj_set_style_border_color(b,color(uiColors().border),0);lv_obj_set_style_text_color(lv_obj_get_child(b,0),color(locksport()?locksportInk():uiColors().ink),0);}}
    if(locksport()){lv_obj_set_style_bg_color(timerSecondary,color(uiColors().accent),0);lv_obj_set_style_text_color(lv_obj_get_child(timerSecondary,0),color(uiColors().onAccent),0);}
    if(locksportDark())for(auto* b:{timerSecondary,timerSplit}){
      lv_obj_set_style_bg_color(b,color(uiColors().surface),LV_STATE_DISABLED);
      lv_obj_set_style_color_filter_opa(b,LV_OPA_TRANSP,LV_STATE_DISABLED);
      lv_obj_set_style_opa(b,LV_OPA_50,LV_STATE_DISABLED);
    }
    updateTimer();
  }else if(page==Laps){
    if(locksport()){lv_obj_set_style_bg_color(root,color(locksportBg()),0);buildChronographFrame();}
    title(locksport()?"PICKING SPLITS":"LAPS","Latest 50 retained / split + total");body=scrollBody(91,178);
    char top[80],sub[70],split[40],total[40];
    for(size_t i=0;i<stopwatch.retained();++i){auto* lap=stopwatch.newest(i);durationText(split,sizeof(split),lap->split);durationText(total,sizeof(total),lap->total);snprintf(top,sizeof(top),"%s %lu    %s",locksport()?"SPLIT":"LAP",lap->number,split);snprintf(sub,sizeof(sub),"Total %s",total);row(body,top,sub,i,130);}
    if(!stopwatch.retained())label(body,locksport()?"START begins your attempt.\nSPLIT records a milestone.\nOPEN records and stops.\nReset clears this attempt.":"Start the timer, then tap LAP.\nLaps exclude paused time.\nTimer and laps reset at reboot.",8,22,240);
    button(root,"Back to timer",91,272,178,32,130);
    if(locksport())locksportColors(root);
  }else if(page==Clock){
    buildWatch();
  }else if(page==ClockSettings){
    buildClockSync();
  }else if(page==ClockWheels){
    buildClockWheels();
  }else if(page==ClockEdit){
    buildClockZone();
  }else if(page==Orientation){
    title("ORIENTATION","Saved angle / touch follows the display");body=scrollBody();int n=0;
    for(int r=0;r<4;++r){char text[50];snprintf(text,sizeof(text),"%s%d degrees",((4-displayRotation)&3)==r?LV_SYMBOL_OK "  ":"",r*90);row(body,text,"Clockwise / retained after restart",n++,144+r);}
  }else if(page==FamilyColors){
    title("DEVICE COLORS","Type colors / individual device shades");body=scrollBody();
    for(unsigned i=0,n=0;i<unsigned(Family::Count);++i){if(Family(i)==Family::Adult&&!detector.enabled(Family::Adult))continue;row(body,dragon::familyName(Family(i)),"Each device gets its own shade",n++,0,dragon::familyColor(Family(i)));}
  }else if(page==RadarStyle){
    title("THEME & RADAR","Menus / utilities / radar");body=scrollBody();int n=0;
    for(unsigned i=0;i<RadarThemeCount;++i){if(!radarThemeAllowed(i))continue;String name=String(radarTheme==i?LV_SYMBOL_OK "  ":"")+radarThemeNames[i];row(body,name.c_str(),radarThemeDescriptions[i],n++,9000+i);}
    row(body,"Device color legend","Unique family colors in every theme",n++,150);
    row(body,radarLabels?"Device labels: ON":"Device labels: OFF",radarLabels?"Priority tags + tapped dot / all dots visible":"All dots together / tap for evidence",n++,121);
    row(body,radarRecent?"Recent signals: 2 minutes":"Recent signals: OFF","Stale dots show last-seen age, not live RSSI",n++,124);
    row(body,nearby.on?"BLE radios near: ON":"BLE radios near: OFF","Counts radio addresses, not people",n++,125);
    {char level[24];snprintf(level,sizeof(level),"Near level: %d dBm",int(nearby.enter));row(body,level,"-60 closer / -80 wider; not a distance",n++,126);}
  }else if(page==Display){
    title("DISPLAY");body=scrollBody();String b=String("Brightness: ")+brightness+"%";row(body,b.c_str(),"25 / 50 / 75 / 100%",0,44);
    String dim=detector.dimSeconds?String("Dim after ")+detector.dimSeconds+" seconds":"Auto dim: NEVER";row(body,dim.c_str(),"Never / 15 / 30 / 60 / 120 / 300 s",1,80);
    String level=String("Dim brightness: ")+detector.idleBrightness+"%";row(body,level.c_str(),"5 / 8 / 15 / 25%",2,81);
    String off=detector.offSeconds?String("Screen off after ")+detector.offSeconds+" seconds":"Screen off: NEVER";row(body,off.c_str(),"Never / 30 / 60 / 120 / 300 / 600 s",3,82);
    row(body,detector.wakeAlert?"Wake on alert: ON":"Wake on alert: OFF","Touch or button also wakes the display",4,83);
    row(body,"Restore always-on defaults","100% brightness; no dimming or timeout",5,84);
  }else if(page==Diagnostics){
#ifdef BOARD_WAVESHARE_P4_KNOB
    title("RADIO HEALTH","P4 wireless coprocessor");
    body=scrollBody(88,155);diagnosticsLabel=label(body,"Reading...",6,0,244,F14);
    p4RetryButton=button(root,"Retry scan",103,251,154,37,-22418);
    setHidden(p4RetryButton,true);
#else
    title("RADIO HEALTH","Live reception and resource counters");body=scrollBody();diagnosticsLabel=label(body,"Reading...",6,0,244,F12);
#endif
  }else if(page==About){
    title("SIGNATURES & LIMITS");body=scrollBody();
    label(body,"DRAGON DETECTOR " DRAGON_VERSION "\nDetection / hunt edition\n\nGreen radar / signal proximity.\nAngles are decorative.\nNo distance or direction.\n\nAll contacts on one radar.\nALPR / Axon / camera priority.\nCameras / glasses / drones alert.\nTrackers stay silent as dots.\nTap a dot for its summary.\nDouble-tap for details / BLE / Hunt\nwith both radios listening.\n\nAirTag / Find My is a family\nmatch, not model or owner ID.\nBiscuit Pro / Ultra cannot be\ndistinguished from adverts.\nNo proof of malicious intent.\n\nHold badge: tools.\nAlways on at 100% by default.\nDisplay timeouts in Settings.\nUSB Badge Studio on GitHub.\n\nBy Your Pal Kal / Valleytech\nOriginal code: MIT.\nFlock Noir / Colonel Panic\nOUI Spy / Unified Blue\nMarauder: Just Call Me Koko\nSquachWatch feature reference\nOpenDroneID: Apache-2.0\nFull notices in CREDITS.md",5,0,244,F14);
  }
  micBadge=label(root,"MIC REC",137,17,86,F12,0xff8585);lv_obj_set_style_text_align(micBadge,LV_TEXT_ALIGN_CENTER,0);legible(micBadge);lv_obj_add_flag(micBadge,LV_OBJ_FLAG_HIDDEN);
}
static void action(lv_event_t* e){
  runAction(int(intptr_t(lv_event_get_user_data(e))));
}
static void runAction(int id){
  ++inputActions;lastInputAction=id;
  lastInteraction=millis();
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(p4UnavailableAction(id))return;
  if(id==7104){directory="/";go(Files);return;}
  if(id==-22418){
    if(p4TransportNeedsRestart())p4RestartFailedTransport();
    else p4RadarRetry();
    return;
  }
  if(p4Action(id))return;
#endif
  if(id>=9000 && id<9000+int(RadarThemeCount)){selectRadarTheme(id-9000);go(RadarStyle);page=Boot;return;}
#if BOARD_HAS_STORAGE
  if(id>=2000 && id<2096){int i=id-2000;if(i>=fileCount)return;if(files[i].dir){directory=files[i].path;go(Files);page=Boot;}else{String ext=files[i].path;ext.toLowerCase();if(ext.endsWith(".mp3")||ext.endsWith(".wav")){
#if BOARD_HAS_MIC
      voiceOpen(files[i].path,Files);
#else
      audioPlay(files[i].path);go(Audio);
#endif
    }else{
      xSemaphoreTake(sdMutex,portMAX_DELAY);File f=CardFS.open(files[i].path);String text;while(f && f.available() && text.length()<2048){char ch=f.read();text+=(ch=='\n'||ch=='\t'||(ch>=32&&ch<127))?ch:'.';}f.close();xSemaphoreGive(sdMutex);
      lv_obj_t* box=uiMessageBox(root,"FILE PREVIEW",text.c_str(),nullptr,true);lv_obj_set_size(box,S(260),S(225));lv_obj_center(box);
    }}return;}
#endif
#if BOARD_HAS_MIC
  if(voiceAction(id))return;
#endif
  if(id>=6000 && id<6000+deviceRows){int i=findContact(deviceKeys[id-6000]);if(i>=0){selectContact(i);go(Details);}else{uiNotify("Target expired","Refresh the list or reopen it from History.",nullptr,false);}return;}
  if(id>=1000 && id<1000+(int)MAX_CONTACTS){selectContact(id-1000);go(Details);return;}
  if(id>=3000&&id<3000+historyRows){for(size_t i=0;i<historyCount;++i)if(historyRecords[i].key==historyKeys[id-3000]&&historyRecords[i].family==historyFamilies[id-3000]){historySelection=historyRecords[i];go(HistoryDetail);return;}go(History);page=Boot;return;}
  if(id>=4002&&id<4000+int(Family::Count)&&id!=4000+int(Family::Adult)){detector.families^=1u<<(id-4000);detectorSave();go(Detectors);page=Boot;return;}
  if(id>=5000&&id<5000+int(RULE_LIMIT)){controlKey=ruleKeys[id-5000];controlChannel=0;go(Controls);return;}
  if(id>=8000&&id<8010){
    unsigned row=id-8000;
    if(row<notebookRows&&notebookAdverts){
      const auto& k=notebookKeys[row];
      for(unsigned i=0;i<dragon::notebook::Capacity;++i){
        const auto& a=notebookAdverts[i];
        if(a.used&&a.type==k.addressType&&!memcmp(a.mac,k.mac,6)){
          notebookSelection=a;
#ifdef BOARD_WAVESHARE_P4_KNOB
          if(page==P4GattPicker){go(P4Gatt);return;}
#endif
          go(NotebookDetail);return;
        }
      }
    }
    pending=page;page=Boot;return;
  }
  if(id>=201 && id<=211){trackedContact=-1;channelLock=id-200;setRadio(true);go(Channels);page=Boot;return;}
#ifndef BOARD_RADAR_LITE
  if(id==7109){
#ifdef BOARD_WAVESHARE_185B
    if(!wardriveAvailable()){reconPage("gps-setup");go(Recon);return;}
#endif
#ifdef BOARD_GPS_UART
    if(!gpsExternalConfig().enabled){reconPage("gps-setup");go(Recon);return;}
#endif
    reconPage("wardrive");go(Recon);wardriveStart();return;}
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
  if(id==7110){reconPage("gps-setup");go(Recon);return;}
#endif
#ifdef SD_BLE_LABELS
  if(id==7111){show185bResources();return;}
#endif
#ifdef DRAGON_USB_DRIVE
  if(id==7120){char why[112];if(usbDriveStart(why,sizeof(why)))go(UsbDrive);else uiNotify("USB drive unavailable",why,nullptr,false);return;}
  if(id==7121){usbDriveDone();lastUpdate=0;return;}
#endif
  if(id==7104||id==7105){reconPage(id==7104?"files":"captures");go(Recon);return;}
  if(id==7100||id==7102){openRadioTools=id==7102;go(Recon);return;}
#ifndef BOARD_ESP_MOSAICO
  if(id==7103){reconPage("attacks");go(Recon);return;}
  if(id==7000){go(BleLab);return;}
  if(id==7001||id==7002){if(selectionValid()&&contacts[selected].ble){auto& c=contacts[selected];
    if(millis()-c.seen>=30000)uiNotify("Device is stale","Return to radar and select a fresh signal before connecting.",nullptr,false);
    else if(bleLabOpenDevice(c.mac,c.addressType,c.name,id==7002))go(BleLab);
    else uiNotify("Radio tools busy","Stop the current session and wait for saving.",nullptr,false);
  }else uiNotify("Device expired","Return to radar and select the device again.",nullptr,false);return;}
#endif
#endif
  switch(id){
    case 7200:if(badusbSupported())go(BadUsb);break;
    case 150:go(FamilyColors);break;
    case 161:editOffset=clockOffsetMinutes;go(ClockEdit);break;
    case 160:clockTab(0);break;
    case 162:clockTab(1);break;
    case 163:clockTab(2);break;
#ifdef BOARD_CHAIN_CAPTAIN
    case 8100:go(ChainModules);break;
    case 8101:chainCommand("chain rescan");uiNotify("CHAIN MODULES",chainSummary().c_str(),nullptr,false);break;
    case 8102:{auto b=chainBrightness();chainCommand(String("chain brightness ")+(b==0?10:b<=10?25:b<=25?50:0));go(ChainModules);page=Boot;break;}
    case 8103:chainCommand("chain test axon");break;
    case 8104:chainCommand("chain test tracker");break;
#endif
    case 164:go(Settings);break;
    case 171:configureClockOffset(editOffset);clockTab(2,true);break;
    case 130:go(Stopwatch);break;
    case 131:if(!resetBox){stopwatch.toggle(stopwatchNow());updateTimer();}break;
    case 132:if(!resetBox){if(stopwatch.running){if(locksport())stopwatch.finish(stopwatchNow());else stopwatch.lap(stopwatchNow());}else resetStopwatch();updateTimer();}break;
    case 168:if(!resetBox&&stopwatch.running){stopwatch.lap(stopwatchNow());updateTimer();}break;
    case 133:go(Clock);break;
    case 134:go(Laps);break;
    case 135:go(Orientation);break;
    case 136:clockTab(0,true);break;
    case 137:case 138:editOffset=constrain(editOffset+(id==138?15:-15),-720,840);updateClockZone();break;
    case 141:saveClockTab();break;
    case 144:case 145:case 146:case 147:configureOrientation((id-144)*90);go(Orientation);page=Boot;break;
    case 1:go(Radar);break;case 2:go(Menu);break;
    case 10:case 11:case 12:menuTab=id-10;go(Menu);page=Boot;break;
    case 20:filter=1;devicePage=0;go(Devices);break;case 21:filter=2;devicePage=0;go(Devices);break;case 22:go(Alerts);break;case 23:go(Channels);break;
    case 25:page=Boot;go(Devices);break;
    case 7300:go(BleViews);break;
    case 7301:go(BleMonitor);break;
    case 7302:filter=IBeaconContacts;devicePage=0;go(Devices);break;
    case 7303:go(BleAnalyzer);break;
    case 7304:filter=FindMyContacts;devicePage=0;go(Devices);break;
    case 7305:bleContactSort=bleContactSort==BleContactSort::Signal?BleContactSort::Name:BleContactSort::Signal;devicePage=0;pending=Devices;page=Boot;break;
    case 7306:bleRecentOnly=!bleRecentOnly;devicePage=0;pending=Devices;page=Boot;break;
#if BOARD_HAS_STORAGE
    case 24:setCapture(!captureEnabled);go(Settings);page=Boot;break;
#endif
    case 31:go(Audio);break;
#if BOARD_HAS_STORAGE
    case 30:directory="/music";go(Files);break;case 32:directory="/";go(Files);break;
#endif
    case 33:audioRecord();break;case 34:audioStop();break;case 35:audioVolume(audioStatus().volume-10);break;case 36:audioVolume(audioStatus().volume+10);break;
#if BOARD_HAS_STORAGE
    case 39:directory=directory.substring(0,directory.lastIndexOf('/'));if(directory.isEmpty())directory="/";go(Files);page=Boot;break;
#endif
    case 40:go(Settings);break;case 41:go(About);break;case 42:setRadio(true);pending=page;page=Boot;break;
#if BOARD_HAS_STORAGE
    case 43:loggingEnabled=!loggingEnabled;pending=page;page=Boot;break;
#endif
    case 44:brightness=brightness>=100?25:std::min(100,(brightness/25+1)*25);settings.putUChar("brightness",brightness);outputBrightness=-1;pending=page;page=Boot;break; // next quarter: `display set` may leave any 25..100
    case 45:if(selectionValid() && !contacts[selected].ble && contacts[selected].channel){trackedContact=-1;channelLock=contacts[selected].channel;setRadio(true);go(Channels);}break;
#if BOARD_HAS_STORAGE
    case 46:setCapture(!captureEnabled);pending=Details;page=Boot;break;
#endif
    case 50:go(Badge);break;
    case 52:if(selectionValid())trackContact(selected);go(Hunt);break;
    case 53:candidatesOnly=!candidatesOnly;settings.putBool("candidates",candidatesOnly);pending=page;page=Boot;break;
    case 54:trackContact(-1);go(Radar);break;
    case 184:setAdultMode(!detector.enabled(Family::Adult));go(Settings);page=Boot;break;
    case 55:badgeCommand("badge boot off");go(Radar);break;
    case 56:if(selectionValid()){controlKey=contactKey(contacts[selected]);controlChannel=contacts[selected].channel;go(Controls);}break;
    case 57:go(Hunt);break;
    case 58:if(trackedContact>=0&&millis()-contacts[trackedContact].seen<10000)contacts[trackedContact].trace.mark=contacts[trackedContact].rssi;break;
    case 59:if(trackedContact>=0){selectContact(trackedContact);go(Details);}break;
    case 60:historyPage=0;go(History);break;
    case 61:go(Detectors);break;
    case 151:axonPriority=!axonPriority;detectorSave();go(Detectors);page=Boot;break;
    case 62:detector.minimum=detector.minimum==Confidence::Strong?Confidence::Low:Confidence(unsigned(detector.minimum)+1);detectorSave();go(Detectors);page=Boot;break;
    case 64:go(Rules);break;
    case 65:case 66:case 67:if(!toggleRule(controlKey,id==65?RuleWatch:id==66?RuleIgnore:RuleSnooze)){uiNotify("Rule not saved","Rule list is full or storage failed. Remove an existing rule and retry.",nullptr,false);}go(Controls);page=Boot;break;
    case 68:huntDevice(controlKey,controlChannel);go(Hunt);break;
    case 69:controlKey=historySelection.key;controlChannel=historySelection.channel;go(Controls);break;
    case 70:huntDevice(historySelection.key,historySelection.channel);go(Hunt);break;
    case 71:go(Display);break;
    case 72:detector.autoQuiet=detector.autoQuiet==0?5:detector.autoQuiet==5?10:0;detectorSave();go(Settings);page=Boot;break;
    case 73:detector.quiet=!detector.quiet;detectorSave();go(Settings);page=Boot;break;
    case 74:detector.history=!detector.history;detectorSave();go(Settings);page=Boot;break;
    case 75:detector.privacy=!detector.privacy;detectorSave();go(Settings);page=Boot;break;
    case 76:detector.smoothingMs=detector.smoothingMs==600?1800:detector.smoothingMs==1800?4000:600;detectorSave();go(Settings);page=Boot;break;
    case 77:setFoxTransmit(!foxTransmit());go(Settings);page=Boot;break;
    case 78:case 85:audioSetLevel(dragon::nextAudioLevel(audioLevel()));go(page==Settings?Settings:Audio);page=Boot;break;
    case 86:huntSound=!huntSound;audioSave();go(Audio);page=Boot;break;
    case 87:audioFocus=audioFocus<0?int(Family::Axon):audioFocus==int(Family::Axon)?int(Family::Flock):audioFocus==int(Family::Flock)?int(Family::Meta):-1;audioSave();go(Audio);page=Boot;break;
    case 88:audioCommand("tone play 3");break;
    case 94:audioCommand("tone play 4");break;
    case 95:uiNotify("USB TONE EDITOR","Open Detector tools on the Dragon Detector web flasher.",nullptr,false);break;
    case 79:alertVibration=!alertVibration;detectorSave();go(Settings);page=Boot;
#ifdef BOARD_WAVESHARE_P4_KNOB
      if(alertVibration){extern void p4KnobBuzz();p4KnobBuzz();}
#endif
      break;
#ifdef BOARD_WAVESHARE_P4_KNOB
    case 186:{extern uint8_t p4KnobClickLevel();extern void p4KnobSetClickLevel(uint8_t);p4KnobSetClickLevel((p4KnobClickLevel()+1)%4);go(Settings);page=Boot;break;}
#endif
    case 80:{const uint16_t choices[]={0,15,30,60,120,300};size_t i=0;while(i<5&&choices[i]!=detector.dimSeconds)++i;detector.dimSeconds=choices[(i+1)%6];detectorSave();go(Display);page=Boot;break;}
    case 81:detector.idleBrightness=detector.idleBrightness==5?8:detector.idleBrightness==8?15:detector.idleBrightness==15?25:5;detectorSave();go(Display);page=Boot;break;
    case 82:{const uint16_t choices[]={0,30,60,120,300,600};size_t i=0;while(i<5&&choices[i]!=detector.offSeconds)++i;detector.offSeconds=choices[(i+1)%6];detectorSave();go(Display);page=Boot;break;}
    case 83:detector.wakeAlert=!detector.wakeAlert;detectorSave();go(Display);page=Boot;break;
    case 84:brightness=100;settings.putUChar("brightness",brightness);detector.dimSeconds=detector.offSeconds=0;detectorSave();outputBrightness=-1;go(Display);page=Boot;break;
    case 89:if(noticeHasKey)noticeQueue.drop(noticeKey);dismissNotice();break;
    case 90:if(noticeHasKey){auto key=noticeKey;dismissNotice();huntDevice(key);go(Hunt);}break;
    case 91:if(noticeHasKey){if(!(deviceRules(noticeKey)&RuleSnooze))toggleRule(noticeKey,RuleSnooze);dismissNotice();}break;
    case 96:filter=0;
#ifdef BOARD_WAVESHARE_P4_KNOB
      if(page==Hunt)filter=P4RecentContacts;
#endif
      devicePage=0;go(Devices);break;
    case 97:detector.quiet=!detector.quiet;detectorSave();audioStop();go(Radar);page=Boot;break;
    case 98:setActiveBle(!activeBle);go(Settings);page=Boot;break;
    case 99:go(Diagnostics);break;
    case 153:go(Notebook);page=Boot;break;
    case 154:notebookPage=0;go(NotebookProbes);break;
    case 155:notebookPage=0;go(NotebookBle);break;
    case 156:if(notebookPage)--notebookPage;pending=page;page=Boot;break;
    case 157:++notebookPage;pending=page;page=Boot;break;
    case 158:pending=page;page=Boot;break;
    case 114:if(devicePage>0)--devicePage;go(Devices);page=Boot;break;
    case 115:if(devicePage+1<devicePages)++devicePage;go(Devices);page=Boot;break;
    case 116:go(Activity);break;
    case 117:go(RadarStyle);break;
    case 159:if(radarHasSelection){int index=findContact(radarSelectedKey);if(index>=0){selectContact(index);go(Details);}}break;
    case 152:if(radarPrimary>=0&&contacts[radarPrimary].used){selectContact(radarPrimary);go(Details);}else if(trackedContact>=0)go(Hunt);break;
    case 121:radarLabels=!radarLabels;settings.putBool("radar-labels",radarLabels);go(RadarStyle);page=Boot;break;
    case 124:radarRecent=!radarRecent;settings.putBool("radar-recent",radarRecent);go(RadarStyle);page=Boot;break;
    case 125:nearbySet(!nearby.on,nearby.enter);go(RadarStyle);page=Boot;break;
    case 126:nearbySet(nearby.on,nearby.enter>-65?-70:nearby.enter>-75?-80:-60);go(RadarStyle);page=Boot;break; // -60, -70, -80
    case 110:if(historyPage>0)--historyPage;go(History);page=Boot;break;
    case 111:if(size_t((historyPage+1)*10)<historyCount)++historyPage;go(History);page=Boot;break;
#if defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB)
    case 181:{
      static const char* choices[]={"Cancel","Sleep",""};
#ifdef BOARD_WAVESHARE_P4_KNOB
      auto* box=uiMessageBox(root,"SLEEP?","Stops scanning and turns the screen off. Press PWR to wake. The clock keeps time.",choices,true);
#else
      auto* box=uiMessageBox(root,"SLEEP?","Stops scanning. Press the wheel to wake. Keeps the system power latch on for the clock.",choices,true);
#endif
      lv_obj_set_width(box,S(260));lv_obj_center(box);
      lv_obj_add_event_cb(box,[](lv_event_t* event){
        auto* b=lv_event_get_current_target(event);bool yes=lv_msgbox_get_active_btn(b)==1;lv_msgbox_close(b);if(!yes)return;
#ifdef BOARD_WAVESHARE_P4_KNOB
        extern bool p4KnobSleep(unsigned);recipeStop();reconStop();bleLabStop();
        if(!p4KnobSleep(0)){
#else
        extern bool watcherSleep(unsigned);
        if(!watcherSleep(0)){
#endif
          auto* info=uiMessageBox(root,"SLEEP UNAVAILABLE","Stop recording and wait for saving to finish, then try again.",nullptr,true);lv_obj_set_width(info,S(260));lv_obj_center(info);}
      },LV_EVENT_VALUE_CHANGED,nullptr);break;
    }
#endif
#if defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_ESP_MOSAICO)
    case 180:{
      static const char* choices[]={"Cancel","Power off",""};
#ifdef BOARD_WAVESHARE_P4_KNOB
      auto* box=uiMessageBox(root,"POWER OFF?","Turns the knob off. Press PWR to turn it on again. Unplug USB first.",choices,true);
#elif defined(BOARD_ESP_MOSAICO)
      auto* box=uiMessageBox(root,"POWER OFF?","Unplug USB first. The clock needs USB or Wi-Fi synchronization after full power loss.",choices,true);
#else
      auto* box=uiMessageBox(root,"POWER OFF?","Full power off can lose clock time. Use Sleep to retain it. Unplug USB first.",choices,true);
#endif
      lv_obj_set_width(box,S(260));lv_obj_center(box);
      lv_obj_add_event_cb(box,[](lv_event_t* event){
        auto* b=lv_event_get_current_target(event);bool yes=lv_msgbox_get_active_btn(b)==1;
        lv_msgbox_close(b);if(!yes)return;
        if(reconRecording()||reconStorageBusy()||wardriveBusy()){
          auto* info=uiMessageBox(root,"STILL SAVING","Stop recording and wait for saving to finish before powering off.",nullptr,true);
          lv_obj_set_width(info,S(260));lv_obj_center(info);return;
        }
#ifdef BOARD_WAVESHARE_P4_KNOB
        extern bool p4KnobPowerOff();
        if(!p4KnobPowerOff()){
#elif defined(BOARD_ESP_MOSAICO)
        extern bool mosaicoPowerOff();
        if(!mosaicoPowerOff()){
#else
        extern bool watcherPowerOff();
        if(!watcherPowerOff()){
#endif
          auto* info=uiMessageBox(root,"POWER STILL ON","Could not power off. Unplug USB and try again.",nullptr,true);
          lv_obj_set_width(info,S(260));lv_obj_center(info);
        }
      },LV_EVENT_VALUE_CHANGED,nullptr);break;
    }
#endif
    case 112:{static const char* buttons[]={"Cancel","Clear",""};auto* box=uiMessageBox(root,"CLEAR HISTORY?","Erase stored detections on this device? Active scanning can create new records.",buttons,true);lv_obj_set_width(box,S(260));lv_obj_center(box);lv_obj_add_event_cb(box,[](lv_event_t* event){auto* b=lv_event_get_current_target(event);if(lv_msgbox_get_active_btn(b)==1)historyClear();lv_msgbox_close(b);go(History);page=Boot;},LV_EVENT_VALUE_CHANGED,nullptr);break;}
    case 200:trackContact(-1);pending=page;page=Boot;break;
  }
}
#ifdef BOARD_ESP_MOSAICO
void uiMosaicoCancelTouch(){watchHomeSwipe={};watchHomePending=false;}
#endif
bool uiTouch(bool pressed,int x,int y){
  (void)x;(void)y;
  static bool consumeWake=false;
  if(pressed && outputBrightness==0)consumeWake=true;
  if(pressed)lastInteraction=millis();
  if(consumeWake){if(!pressed)consumeWake=false;return false;}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  int px=x,py=y;
  switch(displayRotation&3){case 1:px=SCREEN_HEIGHT-1-y;py=x;break;case 2:px=SCREEN_WIDTH-1-x;py=SCREEN_HEIGHT-1-y;break;case 3:px=y;py=SCREEN_WIDTH-1-x;break;default:break;}
  const bool allowed=page==pending&&page!=Clock&&page!=Menu&&page!=Boot&&page!=Startup&&
    !nodeBusy()&&!wardriveBusy()&&!wardriveUploadBusy()&&!voiceRecording()&&!usbDriveOn()&&
    !(page==BadUsb&&badusbStatus().running)&&!uiSideKeyModalOpen();
  if(watchHomeSwipe.update(pressed,px,py,lv_disp_get_hor_res(nullptr),lv_disp_get_ver_res(nullptr),allowed)){
    watchHomePending=true;if(auto* input=lv_indev_get_act())lv_indev_wait_release(input);
  }
  if(watchHomeSwipe.consumed)return false;
#endif
  return true;
}
#ifdef BOARD_WAVESHARE_P4_KNOB
bool uiP4ClockOwnsDial(){
  return page==Clock && pending==Clock && !uiSideKeyModalOpen();
}
bool uiP4TurnClock(int steps){
  if(!steps || !uiP4ClockOwnsDial())return false;
  chooseWatch(steps);
  return true;
}
bool uiP4DialInput(int steps,bool click){
  if(page!=pending||uiSideKeyModalOpen())return false;
  if(page==Menu){if(click)p4Launcher.activate();else p4Launcher.turn(steps);return true;}
  if(page==Player){
    if(click)voiceAction(193);
    else if(steps){audioVolume(int(audioStatus().volume)+(steps>0?2:-2));voicePlayerTick();}
    return true;
  }
  return false;
}
void uiP4ReadPointer(lv_indev_data_t* data,p4ui::PointerFrame (*readPhysical)()){
  static p4ui::PointerReader reader(SCREEN_RES);
  static uint8_t rotation=displayRotation;
  if(rotation!=displayRotation){reader=p4ui::PointerReader(SCREEN_RES);rotation=displayRotation;}
  reader.read(data,[&](){
    auto raw=readPhysical();
    raw.at=p4ui::rotatePoint(raw.at,SCREEN_RES,rotation);
    if(!uiTouch(raw.pressed,raw.at.x,raw.at.y))raw.pressed=false;
    return raw;
  },[](p4ui::Gesture gesture){p4QueuedGesture=gesture;},millis(),p4GesturesAllowed());
  // LVGL rotates pointer samples after this callback; gestures use display coordinates.
  const auto raw=p4ui::rotatePoint({data->point.x,data->point.y},SCREEN_RES,4-rotation);
  data->point.x=raw.x;data->point.y=raw.y;
}
#endif
#if defined(BOARD_CROWPANEL_21) || defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_CHAIN_CAPTAIN)
#ifdef BOARD_CHAIN_CAPTAIN
bool uiCaptainInput(int steps,bool click,bool back){
  if(page!=pending || resetBox || clockPrompt || notice)return false;
  if(back){go(page==Radar?Menu:Radar);return true;}
  if(page==Clock){if(steps)chooseWatch(steps);if(click)go(Menu);return true;}
  if(page==Badge){if(click)go(Menu);return true;}
  return false;
}
#endif
lv_obj_t* uiRotaryScope(){return resetBox?resetBox:clockPrompt?clockPrompt:notice?notice:root;}
#ifdef ROTARY_TOUCH_UI
bool uiRotaryOpenMenu(){if(nodeKey("rotary"))return true;if(resetBox||clockPrompt||notice)return false;
#ifdef BOARD_WAVESHARE_P4_KNOB
  go(page==Menu?Radar:Menu);
#else
  go(Menu);
#endif
  return true;}
#endif
bool uiRotaryWake(){bool wasOff=outputBrightness==0;lastInteraction=millis();return wasOff;}
bool uiRotaryNode(bool click,bool back){
  if(!nodeBusy())return false;
  if(back)nodeKey("knob_hold",true);else if(click)nodeKey("knob_click");
  return true;   // turning the knob does nothing while a node runs
}
#endif
void uiShow(const String& name){
  if(name=="ble-views"){go(BleViews);return;}
  if(name=="ble-analyzer"){go(BleAnalyzer);return;}
  if(name=="findmy-monitor"){go(BleMonitor);return;}
  if(name=="ibeacon-contacts"){filter=IBeaconContacts;devicePage=0;go(Devices);return;}
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(name=="node"){go(nodeBusy()?Node:Menu);return;}
  if(name=="modes"){go(P4Modes);return;}
  if(name=="lab"){go(P4BleLab);return;}
  if(name=="missions"){go(P4Sessions);return;}
  if(name=="channels"){p4ChannelBank=0;go(P4Channels);return;}
  if(name=="beacons"){go(P4Beacons);return;}
  if(name=="inspect" || name=="ble-inspector"){notebookPage=0;go(NotebookBle);return;}
  if(name=="evil" || name=="capabilities"){menuTab=0;go(Menu);return;}
  if(name=="wardrive" || name=="ble-attacks" ||
     name=="ibeacon" || name=="attacks" || name=="recipes" || name=="network" ||
     name=="csi" || name=="portal" || name=="analysis" || name=="probes" || name=="filters" ||
     name=="captures" || name=="findmy-beeper"){Serial.println("SCREEN_UNAVAILABLE");return;}
  if(name=="tools"){menuTab=0;go(Menu);return;}
#else
  if(name=="node"){if(nodeBusy())go(Node);else{openRadioTools=false;go(Recon);}return;}
#endif
  // A running node keeps its screen. The boards whose key opens the menu
  // (1.75, LILYGO, XIAO) ask it to stop; nothing else may move the page.
  if(nodeBusy()){if(name=="menu")nodeKey("menu_key");return;}
  if(name=="startup"){go(Startup);if(page==pending)page=Boot;return;}if(name=="radar")recipeStop(); // replays when already up
#ifndef BOARD_RADAR_LITE
  if(name=="modes"||name=="tools"){openRadioTools=name=="tools";go(Recon);return;}
#ifdef BOARD_ESP_MOSAICO
  if(name=="lab"){filter=2;devicePage=0;go(Devices);return;}
  if(name=="findmy-beeper"||name=="ble-attacks"||name=="ibeacon"||name=="attacks"||name=="recipes"||name=="portal"){
    Serial.println("SCREEN_UNAVAILABLE");
    return;
  }
#else
  if(name=="findmy-beeper"){bleLabBeeperPage();go(BleLab);return;}
  if(name=="lab"){go(BleLab);return;}
#endif
  if(
#if defined(BOARD_AMOLED_175) || defined(BOARD_WAVESHARE_185B)
     name=="wardrive-upload"||name=="gps-setup"||
#endif
#if BOARD_HAS_GPS
     name=="wardrive"||name=="bluejay"||
#endif
     name=="ble-attacks"||name=="ibeacon"||name=="attacks"||name=="missions"||name=="recipes"||name=="network"||name=="csi"||name=="portal"||name=="analysis"||name=="probes"||name=="filters"||name=="captures"){reconPage(name);go(Recon);return;}
#endif
  if(name=="files"){
#if BOARD_HAS_STORAGE
    go(Files);
#else
    reconPage("files");go(Recon);
#endif
    return;
  }
  if(name=="badusb"&&badusbSupported()){go(BadUsb);return;}
  if(name=="utilities"){menuTab=1;go(Menu);return;}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(name=="music"){directory="/music";go(Files);return;}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(name=="activity"){go(P4ActivityHub);return;}
  if(name=="music"){go(P4Library);return;}
#endif
#if BOARD_HAS_MIC
  if(name=="recorder"){go(Recorder);return;}
  if(name=="player"){go(Player);return;}
#endif
  if(name=="notebook"){go(Notebook);return;}if(name=="notebook-ble"){notebookPage=0;go(NotebookBle);return;}if(name=="notebook-probes"){notebookPage=0;go(NotebookProbes);return;}
  if(name=="device-colors"){go(FamilyColors);return;}
  if(name=="clock-settings"||name=="clock-edit"||name=="time-settings"){clockTab(0,true);return;}
  if(name=="date-settings"){clockTab(1,true);return;}if(name=="clock-sync"){clockTab(2,true);return;}
  if(name=="stopwatch"){go(Stopwatch);return;}if(name=="clock"){go(Clock);return;}if(name=="orientation"){go(Orientation);return;}if(name=="laps"){go(Laps);return;}
  if(name=="radar-style"){go(RadarStyle);return;}
  lastInteraction=millis();
  if(name=="activity"){go(Activity);return;}
  if(name=="badge")go(Badge);else if(name=="radar")go(Radar);else if(name=="menu")go(Menu);else if(name=="wifi"){filter=1;go(Devices);}else if(name=="ble"){filter=2;go(Devices);}else if(name=="audio")go(Audio);else if(name=="alerts")go(Alerts);else if(name=="channels")go(Channels);else if(name=="about")go(About);else if(name=="settings")go(Settings);else if(name=="hunt")go(Hunt);else if(name=="detectors")go(Detectors);else if(name=="history")go(History);else if(name=="display")go(Display);else if(name=="health")go(Diagnostics);else if(name=="targets"){filter=0;devicePage=0;go(Devices);}
}
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
void uiRefreshLayout(){
  if(clockPrompt){lv_obj_del(clockPrompt);clockPrompt=nullptr;}
  if(resetBox){lv_obj_del(resetBox);resetBox=nullptr;}
  dismissNotice();if(page!=Boot)pending=page;page=Boot;
}
#endif
// After go(), page=Boot only rebuilds a page that is not being left: build() must still
// see a page being left (the P4 Player stop, the P4 GATT cancel).
void uiPersonalThemeChanged(){selectRadarTheme(dragon::PersonalThemeId);go(Clock);if(page==pending)page=Boot;}
void uiPersonalThemeRemoved(){if(radarTheme==dragon::PersonalThemeId)selectRadarTheme(DefaultRadarTheme);if(watchFace==dragon::PersonalWatchId){watchFace=0;settings.putUChar("watch-face",watchFace);}go(Radar);if(page==pending)page=Boot;}
void uiBegin(){
  if(!prepareThemeLogos())Serial.println("THEME_LOGOS PSRAM allocation failed / fallback logos");
  settings.begin("dd-ui",false);
  watchFace=settings.getUChar("watch-face",0);if(!watchFaceAllowed(watchFace)){watchFace=0;settings.putUChar("watch-face",watchFace);}
  if(!settings.getBool("panel-v04",false)){settings.putUChar("brightness",100);settings.putBool("panel-v04",true);}
  brightness=settings.getUChar("brightness",100);if(brightness<25||brightness>100)brightness=100;
  candidatesOnly=settings.getBool("candidates",true);
  if(!settings.getBool("radar-v07",false)){settings.putBool("radar-labels",true);settings.putUChar("radar-theme",DefaultRadarTheme);settings.putBool("radar-v07",true);}
  radarLabels=settings.getBool("radar-labels",true);radarRecent=settings.getBool("radar-recent",true);radarTheme=settings.getUChar("radar-theme",DefaultRadarTheme);if(!radarThemeAllowed(radarTheme)){radarTheme=DefaultRadarTheme;settings.putUChar("radar-theme",radarTheme);}
  scr_lvgl_init();uiApplyTheme(radarTheme);set_brightness(brightness);lastInteraction=millis();root=lv_scr_act();lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_bg_color(root,color(uiColors().bg),0);
#ifndef BOARD_RADAR_LITE
  pinMode(BTN_PIN,INPUT_PULLUP);
#endif
  drawStartup();
  pageAt=millis();
}
void uiLoop(){
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  // A tap can change pages before the radar starts another paint.
  ++radarPass;lv_timer_handler();
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(watchHomePending){watchHomePending=false;go(Menu);}
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
  if(page==pending)p4RefreshRadioPage(false);
  if(p4QueuedGesture!=p4ui::Gesture::None)p4RunGesture(p4GesturesAllowed());
#endif
  // The node screen asked to go: rebuild it for a changed kind, else Tools > Modes.
#ifdef BOARD_WAVESHARE_P4_KNOB
  constexpr Page afterNode=Menu;
#else
  constexpr Page afterNode=Recon;
#endif
  if(nodeLeft){nodeLeft=false;if(page==Node){nodeScreenClose();if(nodeBusy())page=Boot;else{openRadioTools=false;go(afterNode);}}}
  // A running node owns the display as well as the radios: nothing opens over
  // its screen and nothing replaces it (this also wins over the startup splash).
  if(nodeBusy()){dismissNotice();if(clockPrompt){lv_obj_del(clockPrompt);clockPrompt=nullptr;}pending=Node;}
  else if(pending==Node){openRadioTools=false;pending=afterNode;if(page==afterNode)page=Boot;}
#ifdef DRAGON_USB_DRIVE
  // USB drive mode owns the display like a node; afterwards Utilities comes back.
  if(usbDriveOn()){dismissNotice();if(clockPrompt){lv_obj_del(clockPrompt);clockPrompt=nullptr;}if(pending!=UsbDrive)go(UsbDrive);}
  else if(pending==UsbDrive){menuTab=1;pending=Menu;if(page==Menu)page=Boot;}
#endif
  if(wardriveUploadBusy()){
    dismissNotice();if(clockPrompt){lv_obj_del(clockPrompt);clockPrompt=nullptr;}
    if(page!=Recon&&pending!=Recon){reconPage("wardrive-upload");pending=Recon;}
  }
  if(wardriveBusy()){
    dismissNotice();
    if(clockPrompt){lv_obj_del(clockPrompt);clockPrompt=nullptr;}
    if(page!=Recon&&pending!=Recon){reconPage("wardrive");pending=Recon;}
  }

  if(page==BadUsb&&badusbStatus().running)lastInteraction=millis();
#ifdef BOARD_WAVESHARE_185B
  // Process the tap on the visible page before updating or painting that page.
  if(page==pending)waveshare185bServicePointer();
#endif
  uint32_t idle=millis()-lastInteraction;
  int level=detector.offSeconds&&idle>=uint32_t(detector.offSeconds)*1000?0:detector.dimSeconds&&idle>=uint32_t(detector.dimSeconds)*1000?detector.idleBrightness:brightness;
  if(level!=outputBrightness){outputBrightness=level;set_brightness(level);}
#ifdef BOARD_WAVESHARE_P4_KNOB
  p4Launcher.awake(page==Menu&&level>0);
#endif
  if(notice&&!noticeWatch&&millis()-noticeAt>=6000)dismissNotice();
  if(!dragon::detectionPopupAllowed(page==Radar,pending==Radar)){if(noticeHasKey)dismissNotice();noticeQueue.count=0;}
  // A system notice (card full, rule not saved) is not a detection: leaving the radar,
  // quiet mode and the detector filters never discard it. Oldest first, on any page
  // that takes notices, however long a clock page or another card kept it waiting. A node,
  // a wardrive or the USB drive owns the screen (uiNotify refuses then): it waits for them too.
  if(systemQueue.count&&!notice&&page==pending&&!noticeDeferred()&&!wardriveBusy()&&!wardriveUploadBusy()&&!nodeBusy()&&!usbDriveOn()){auto next=systemQueue.entries[0];--systemQueue.count;std::copy(systemQueue.entries+1,systemQueue.entries+1+systemQueue.count,systemQueue.entries);uiNotify(next.title,next.detail,nullptr,next.watched);}
  if(!clockPrompt&&!notice&&dragon::detectionPopupAllowed(page==Radar,pending==Radar)){dragon::DetectionNotice next;if(noticeQueue.take(millis(),next)&&detector.enabled(next.family)&&(!detector.quiet||next.watched)&&(!next.hasKey||!(deviceRules(next.key)&(RuleIgnore|RuleSnooze))))uiNotify(next.title,next.detail,next.hasKey?&next.key:nullptr,next.watched);}
  if(((page==Boot&&pending==Boot)||(page==Startup&&pending==Startup)) && millis()-pageAt>2200)
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    pending=Clock;
#else
    pending=Radar;
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  watchLauncher.awake(page==Menu&&level>0);
#endif
#ifdef BOARD_WAVESHARE_185B
  if(page==Menu&&pending==Menu&&!clockPrompt&&!notice&&!resetBox&&menuWardriveAvailable!=wardriveAvailable()&&gpsMenuInputReleased())build();
#endif
  if(page!=pending)build();
  if(!wardriveBusy()&&!wardriveUploadBusy()&&!nodeBusy()&&!usbDriveOn()&&page!=BadUsb)clockSetupPrompt();
  if(page==BadUsb)badusbViewLoop();
  if(page==Node)nodeScreenLoop();
#ifndef BOARD_RADAR_LITE
  if(page==BleLab)bleLabViewLoop();
  if(page==Recon)reconViewLoop();
#endif
  const uint32_t updateInterval=
#ifdef BOARD_WAVESHARE_185B
    waveshare185b::uiRefreshIntervalMs(page==Stopwatch,page==Radar,dragon::toolkit::status.recording);
#else
    page==Stopwatch?50:page==Radar?radarStats.interval:100;
#endif
#ifdef BOARD_WAVESHARE_185B
  if(page==Radar)radarStats.interval=updateInterval; // what `radar paint` reports
#endif
  if(millis()-lastUpdate>updateInterval){lastUpdate=millis();if(micBadge){if(audioStatus().mode==AudioMode::Recording)lv_obj_clear_flag(micBadge,LV_OBJ_FLAG_HIDDEN);else lv_obj_add_flag(micBadge,LV_OBJ_FLAG_HIDDEN);}
    if(page==Stopwatch)updateTimer();
#if BOARD_HAS_MIC
    if(page==Recorder)voiceRecorderTick();
    if(page==Player)voicePlayerTick();
#endif
#ifdef DRAGON_USB_DRIVE
    if(page==UsbDrive)usbDriveUpdate();
#endif
    if(page==Clock)watchTick();
    if(page==ClockSettings)updateClockStatus();
    if(page==Radar && radar){
      radarFrameAt=millis();
      updateRadarSummary();
      bool deauth=detector.enabled(Family::Deauth)&&trafficStatus.disconnectActive(millis()),spam=detector.enabled(Family::BleSpam)&&trafficStatus.bleActive(millis());
      // Warnings own the line. Otherwise it is the quiet near count: long form,
      // compact when that is too wide, and nothing at all at zero.
      char near[48]="";
      if(!deauth&&!spam){auto fits=[&]{return lv_txt_get_width(near,strlen(near),lv_obj_get_style_text_font(radarActivity,0),lv_obj_get_style_text_letter_space(radarActivity,0),LV_TEXT_FLAG_NONE)<=lv_obj_get_content_width(radarActivity);};
        if(dragon::nearbyText(near,sizeof(near),nearby,radarFrameAt)&&!fits())dragon::nearbyText(near,sizeof(near),nearby,radarFrameAt,true);
        size_t n=strlen(near);if(n&&n+4<=sizeof(near)){strcpy(near+n,"  >");if(!fits())near[n]=0;}}
      const bool cue=*near;if(cue!=radarActivityCue){radarActivityCue=cue;lv_obj_set_style_text_color(radarActivity,color(cue?radarCueText():0xffbc76),0);lv_obj_set_style_bg_color(radarActivity,color(cue?radarCuePlate():radarSleek()?radarPlate():uiColors().surface),0);} // the status row's colours
      setText(radarActivity,deauth&&spam?"DEAUTH + BLE BURST  >":deauth?"DEAUTH ACTIVITY  >":spam?"BLE SPAM CANDIDATE  >":near);
      setHidden(radarActivity,!(deauth||spam||cue));
      if(trackedContact>=0 && trackingLabel){auto& t=contacts[trackedContact];uint32_t age=millis()-t.seen;String line=age>10000?"SIGNAL LOST / HUNT":String("HUNT / ")+t.signal.direction();setText(trackingLabel,line.c_str());}
      else if(trackingLabel){char primary[88];if(radarPrimary>=0){auto& c=contacts[radarPrimary];
#ifdef BOARD_WAVESHARE_P4_KNOB
        char titleText[64],tail[20];
        snprintf(tail,sizeof(tail)," / %d dBm",c.rssi);
        const auto* font=uiFont(F12);
        p4FittedContactTitle(titleText,radarPrimary,font,S(220)-4-lv_txt_get_width(tail,strlen(tail),font,0,LV_TEXT_FLAG_NONE));
#else
        const char* titleText=radarFamilyName(c.match.family);
#endif
        snprintf(primary,sizeof(primary),"%s / %d dBm",titleText,c.rssi);setTextColor(trackingLabel,familyColor(c.match.family));}else{strlcpy(primary,reconMode()==dragon::ReconMode::Radar?"":dragon::reconModes[unsigned(reconMode())].name,sizeof(primary));setTextColor(trackingLabel,radarPalette(radarTheme).text);}setText(trackingLabel,primary);}
      if(locksport()&&trackingLabel){if(trackedContact>=0)setTextColor(trackingLabel,familyColor(contacts[trackedContact].match.family));setBgColor(trackingLabel,(radarPrimary>=0||trackedContact>=0)?dragon::RadarLabelBackground:locksportBg());if(lv_obj_get_style_bg_opa(trackingLabel,0)!=LV_OPA_COVER){lv_obj_set_style_bg_opa(trackingLabel,LV_OPA_COVER,0);lv_obj_set_style_radius(trackingLabel,S(5),0);}}
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
      if(trackingLabel)setHidden(trackingLabel,!*lv_label_get_text(trackingLabel));
#endif
      // Live: heard within RadarLiveMs. Recent: every other plotted contact.
      int live=0,recent=0;for(auto& c:contacts)if(radarVisible(c,radarFrameAt))++(uint32_t(radarFrameAt-c.seen)<dragon::RadarLiveMs?live:recent);char s[96];
      // The row is one line: when the full text is wider than the label, "+N" stands for "N recent".
#ifdef BOARD_WAVESHARE_P4_KNOB
      const char* phase=p4RadarStatus();
      const bool receiving=p4CoprocReady() && radioEnabled && !radioStandby() && !p4CoprocBusy();
      if(receiving && (live || recent) && !strstr(phase,"error")){
        const char* shortPhase=p4RadarBleListening()?"BLE RX":(!strcmp(phase,"Listening for Wi-Fi")?"Wi-Fi RX":"Radar");
        snprintf(s,sizeof(s),"%s / %d live",shortPhase,live);
        if(recent)snprintf(s+strlen(s),sizeof(s)-strlen(s)," +%d",recent);
      }else strlcpy(s,phase,sizeof(s));
      const int battery=batteryPercent();
      if(battery>=0){
        char withBattery[112];
        snprintf(withBattery,sizeof(withBattery),"%s / %d%%",s,battery);
        if(lv_txt_get_width(withBattery,strlen(withBattery),lv_obj_get_style_text_font(statusLabel,0),lv_obj_get_style_text_letter_space(statusLabel,0),LV_TEXT_FLAG_NONE)<=lv_obj_get_content_width(statusLabel))
          strlcpy(s,withBattery,sizeof(s));
      }
#else
      for(bool compact:{false,true}){int n=snprintf(s,sizeof(s),"%s %s / %d live",radioEnabled?(blePhase?"BLE":"WI-FI"):"PAUSED",captureEnabled?"PCAP":"RX",live);
      if(recent)n+=snprintf(s+n,sizeof(s)-n,compact?" +%d":" %d recent",recent);
      int battery=batteryPercent();if(battery>=0)snprintf(s+n,sizeof(s)-n,"%s%s%d%%",recent?" / ":"  /  ",batteryCharging()?LV_SYMBOL_CHARGE " ":"",battery);
#ifdef BOARD_XIAO_ROUND
      else snprintf(s+n,sizeof(s)-n," / %d%%",brightness);
#endif
      if(lv_txt_get_width(s,strlen(s),lv_obj_get_style_text_font(statusLabel,0),lv_obj_get_style_text_letter_space(statusLabel,0),LV_TEXT_FLAG_NONE)<=lv_obj_get_content_width(statusLabel))break;}
#endif
      setText(statusLabel,s);
      // Repaint only what changed, then draw it now so the frame shown is the
      // frame just measured.
      const uint32_t paintStart=micros();
      const bool full=radarInvalidate(radar,radarFrameAt);
      radarPaintPixels=0;radarRefreshNow();
      radarRecordPaint(full,micros()-paintStart,radarPaintPixels);}
    if(page==Diagnostics&&diagnosticsLabel){
#ifdef BOARD_WAVESHARE_P4_KNOB
      const char* phase=p4RadarStatus();
      bool scanError=!strcmp(phase,"Wi-Fi scan error");
      const bool restart=p4TransportNeedsRestart();
      const char* blocked=restart?p4TransportRestartBlock():nullptr;
      const char* guidance=restart?(blocked?blocked:"Restart the knob to reconnect the radio."):
                           scanError?"Tap Retry scan to listen again.":"";
      char text[224];
      snprintf(text,sizeof(text),"Radio: %s\nBluetooth: %s\n\nFree heap: %u KB\nFree PSRAM: %u KB\n\n%s",
               phase,p4RadarBluetoothStatus(),
               ESP.getFreeHeap()/1024,ESP.getFreePsram()/1024,guidance);
      if (candidatesOnly)
        strlcat(text,"\n\nCandidates filter on. Choose All contacts in Settings to see ordinary devices.",sizeof(text));
      setText(diagnosticsLabel,text);
      setText(lv_obj_get_child(p4RetryButton,0),restart?"Restart knob":"Retry scan");
      setHidden(p4RetryButton,!(scanError||restart)||blocked);
#else
      char text[360];snprintf(text,sizeof(text),"Wi-Fi frames: %lu\nBLE adverts: %lu\nQueue drops: %lu / peak %u\nMax processing: %lu us\nMax queue age: %lu ms\nContact slots: %u\nEvictions: %lu\nCache hits/misses: %lu/%lu\nFree heap: %u KB\nFree PSRAM: %u KB\nBLE: %s\n\nCounters restart at boot.\nHigher queue age means delayed\nRSSI and scan results.",wifiFrames,bleFrames,queueDrops,radioQueueHigh,radioMaxBatchUs,radioMaxLagMs,unsigned(MAX_CONTACTS),contactEvictions,contactCacheHits,contactCacheMisses,ESP.getFreeHeap()/1024,ESP.getFreePsram()/1024,dragon::modeUsesActiveBle(reconMode(),activeBle)?"Active / requests names":"Passive / listen only");lv_label_set_text(diagnosticsLabel,text);
#endif
    }
    if(page==BleMonitor&&bleMonitorLabel)updateBleMonitor();
    if(page==BleAnalyzer&&bleRateLabel&&bleRateGraph&&bleRateHistory.sample(millis(),observedBleReports())){
      char text[104];snprintf(text,sizeof(text),"Now %lu / Peak %lu\n%u samples / window %lu ms",(unsigned long)bleRateHistory.latest(),(unsigned long)bleRateHistory.peak(),unsigned(bleRateHistory.count()),(unsigned long)bleRateHistory.lastWindowMs());
      setText(bleRateLabel,text);lv_obj_invalidate(bleRateGraph);
    }
    if(page==Activity&&activityLabel){
#ifdef BOARD_WAVESHARE_P4_KNOB
      char summary[360];
      int used=snprintf(summary,sizeof(summary),"%s\n\nWi-Fi scans: %lu\nAccess points in last scan: %u\nOpen/protected SSID conflicts: %lu\n\nBluetooth windows: %lu\nAdverts heard: %lu\nBLE addresses near: %u%s (%s)\nPossible advertising bursts: %lu",
               p4RadarStatus(),(unsigned long)p4RadarCompletedScans(),unsigned(p4RadarLastApCount()),
               (unsigned long)trafficStatus.ssidConflicts,(unsigned long)p4RadarBleWindows(),
               (unsigned long)p4RadarBleReports(),unsigned(nearby.near),nearby.capped()?"+":"",
               nearby.state(millis()),(unsigned long)trafficStatus.bleAlerts);
      if(trafficStatus.bleAlerts && used>0 && size_t(used)<sizeof(summary))
        snprintf(summary+used,sizeof(summary)-used,"\nLast: %s / %u addresses, %u payloads",
                 dragon::bleBurstName(trafficStatus.bleGroup),trafficStatus.bleAddresses,trafficStatus.bleVariants);
      setText(activityLabel,summary);
#else
      char text[900],wifiMeta[100],bleMeta[120];auto& t=trafficStatus;unsigned recent=recentDisconnects();
      if(t.disconnectAlerts){snprintf(wifiMeta,sizeof(wifiMeta),"Last: CH %u / %s\nReason: %s",t.channel,t.disconnectActive(millis())?"RECENT":"older burst",t.protectedFrame?"protected / unavailable":"");if(!t.protectedFrame)snprintf(wifiMeta+strlen(wifiMeta),sizeof(wifiMeta)-strlen(wifiMeta),"%u",t.reason);}else strcpy(wifiMeta,"No bursts observed.");
      if(t.bleAlerts)snprintf(bleMeta,sizeof(bleMeta),"%s / %s\n%u addresses / %u variants",dragon::bleBurstName(t.bleGroup),t.bleActive(millis())?"RECENT":"older burst",t.bleAddresses,t.bleVariants);else strcpy(bleMeta,"No bursts observed.");
      int used=snprintf(text,sizeof(text),"WI-FI DEAUTH / DISASSOC\n%lu frames / %lu burst alerts\n%u%s frames in last 3s\n%s\n\nBLE SPAM CANDIDATES\n%lu burst alerts\n%s\n\nThresholds: 6 disconnects / 3s;\n12 BLE addresses / 5s, or\n24 pairing variants / 5s.\nRetries/identical adverts filtered.\nScan gaps can hide activity.\nCrowding or normal disconnects\ncan resemble attacks.\nEvents retain the evidence.",t.disconnectFrames,t.disconnectAlerts,recent,recent==64?"+":"",wifiMeta,t.bleAlerts,bleMeta);
      if(used>0&&size_t(used)<sizeof(text))snprintf(text+used,sizeof(text)-used,"\n\nBLE RADIOS NEAR\n%u%s near / %u steady  (%s)\nLevel %d dBm or stronger\n\nCounts radio addresses, not\npeople. One person may carry\nseveral radios or none. Phones\nchange address about every\n15 minutes. Wi-Fi is not counted.\nSteady: near for minutes (about\n5 in normal scanning), usually\nyour own devices. A hidden line\ndoes not mean nobody is near.\nNot a distance. No alert or log.",unsigned(nearby.near),nearby.capped()?"+":"",unsigned(nearby.steady),nearby.state(millis()),int(nearby.enter));
      lv_label_set_text(activityLabel,text);
#endif
    }
    if(page==Hunt&&trackedContact>=0&&huntValue){auto& c=contacts[trackedContact];uint32_t age=millis()-(c.signal.count?c.signal.last:c.seen);bool stale=age>=10000||!c.signal.count;
      char value[52],meta[128];if(stale)snprintf(value,sizeof(value),"%s",c.packets?"SIGNAL LOST":"SEARCHING");else snprintf(value,sizeof(value),"%d dBm  %s",c.rssi,c.signal.trend>0?LV_SYMBOL_UP:c.signal.trend<0?LV_SYMBOL_DOWN:"-");lv_label_set_text(huntValue,value);lv_bar_set_value(huntGauge,stale?-105:c.rssi,LV_ANIM_OFF);
#if BOARD_RADIO_AP_SURVEY_ONLY
      if(stale)snprintf(meta,sizeof(meta),"Last heard %lus ago\n%s",(unsigned long)(age/1000),p4RadarStatus());
#else
      if(stale)snprintf(meta,sizeof(meta),"Last heard %lus ago\n%s",(unsigned long)(age/1000),c.ble?"Listening for BLE target":huntSweep(c,millis())?"Searching Wi-Fi channels 1-11":"Listening on saved channel");
#endif
      else if(c.trace.mark>-127)snprintf(meta,sizeof(meta),"%s / peak %d dBm\n%+d dB from mark / %s",c.signal.direction(),c.trace.peak,c.rssi-c.trace.mark,c.signal.quality());
      else snprintf(meta,sizeof(meta),"%s / peak %d dBm\n%s / MARK to compare",c.signal.direction(),c.trace.peak,c.signal.quality());
      if(!stale){size_t n=strlen(meta);snprintf(meta+n,sizeof(meta)-n,"\nRaw %d dBm / last %lus",c.signal.raw,(unsigned long)(age/1000));}
      lv_label_set_text(huntMeta,meta);lv_obj_invalidate(huntGraph);
    }
    if(page==Audio && audioLabel){auto s=audioStatus();String text=String(s.mode==AudioMode::Recording?"RECORDING":s.mode==AudioMode::Playing?"PLAYING":s.mode==AudioMode::Error?"ERROR":"READY")+"  "+s.seconds+"s  Vol "+s.volume+"%\n"+s.message;lv_label_set_text(audioLabel,text.c_str());lv_bar_set_value(audioMeter,s.peak,LV_ANIM_OFF);}
  }
#if defined(BOARD_CROWPANEL_21) || defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_CHAIN_CAPTAIN)
  rotaryUiLoop();
#endif
#ifdef BOARD_WAVESHARE_185B
  // A tap arriving during the page update should not wait through its paint.
  if(page==pending&&waveshare185bServicePointer()&&page!=pending)build();
#endif
#if !defined(BOARD_WAVESHARE_C5_169) && !defined(BOARD_CHAIN_CAPTAIN)
  ++radarPass;lv_timer_handler();
#endif
}

void uiKey(bool home){if(nodeKey(home?"home_key":"menu_key"))return;lastInteraction=millis();
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  go(home?Clock:Menu);
#else
  go(home?Radar:page==Menu?Badge:Menu);
#endif
}
bool uiStopwatchKey(bool start,uint64_t at){
  if(page!=Stopwatch||pending!=Stopwatch)return false;lastInteraction=millis();
  if(resetBox)return true;
  if(!at)at=stopwatchNow();if(start)stopwatch.toggle(at);else if(stopwatch.running){if(locksport())stopwatch.finish(at);else stopwatch.lap(at);}else resetStopwatch();
  updateTimer();return true;
}
#if defined(BOARD_WAVESHARE_185B) || defined(BOARD_WAVESHARE_143C) || defined(BOARD_AMOLED_175C) || defined(BOARD_WAVESHARE_P4_KNOB) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))
static bool uiSideKeyHasMessageBox(lv_obj_t* object){
  if(!object||lv_obj_has_flag(object,LV_OBJ_FLAG_HIDDEN))return false;
  if(lv_obj_check_type(object,&lv_msgbox_class))return true;
  for(unsigned i=0;i<lv_obj_get_child_cnt(object);++i)if(uiSideKeyHasMessageBox(lv_obj_get_child(object,i)))return true;
  return false;
}
static bool uiSideKeyModalOpen(){return resetBox||clockPrompt||notice||uiSideKeyHasMessageBox(root)||uiSideKeyHasMessageBox(lv_layer_top());}
#endif
#if defined(BOARD_AMOLED_175C) || defined(BOARD_WAVESHARE_P4_KNOB)
void uiAmoled175cSleep(unsigned seconds){
  if(nodeKey("boot_hold",true))return; // the hold is an exit request; sleep would end the node unasked
  lastInteraction=millis();
  if(uiSideKeyModalOpen()||page!=pending)return;
#ifdef DRAGON_USB_DRIVE
  if(usbDriveOn()){auto* box=uiMessageBox(root,"USB DRIVE ON","Eject the card on the PC or tap Done before sleep.",nullptr,true);lv_obj_set_width(box,S(280));lv_obj_center(box);return;}
#endif
  const char* title="SLEEP UNAVAILABLE";
  const char* message="Release both buttons and try again.";
  if(stopwatch.running||reconRecording()||reconStorageBusy()||reconOwnsRadio()||bleLabOwnsRadio()||missionActive()||wardriveBusy()||wardriveUploadBusy()||audioStatus().mode==AudioMode::Recording){
    title="STILL ACTIVE";message="Pause the timer, stop recording and radio sessions, and wait for saving before sleep.";
  }else{
    bool wasRadio=radioEnabled;
    badusbStop();recipeStop();reconStop();bleLabStop();audioStop();setRadio(false);
#ifdef BOARD_WAVESHARE_P4_KNOB
    extern bool p4KnobSleep(unsigned);
    if(p4KnobSleep(seconds))return;
#else
    extern bool amoled175cSleep(unsigned);
    if(amoled175cSleep(seconds))return;
#endif
    setRadio(wasRadio);
  }
  auto* box=uiMessageBox(root,title,message,nullptr,true);
  lv_obj_set_width(box,S(280));lv_obj_center(box);
}
void uiAmoled175cKey(bool primary){
  if(nodeKey(primary?"pwr_key":"boot_key"))return;
  lastInteraction=millis();
  if(uiSideKeyModalOpen()||page!=pending)return;
  if(uiStopwatchKey(primary))return;
  // PWR follows the visible screen; BOOT opens Tools from other pages.
  Page next=Menu;
  if(primary){
    switch(page){
      case Menu:next=Badge;break;
      case Badge:next=Clock;break;
      case Clock:next=Radar;break;
      default:break;
    }
  }
  if(next==Menu)menuTab=0;
  go(next);
  if(next==Menu&&page==Menu&&pending==Menu)page=Boot;
}
#endif
// One programmable BOOT key beside a hardware-only PWR key: 1.85B and 1.43C.
#if defined(BOARD_WAVESHARE_185B) || defined(BOARD_WAVESHARE_143C)
static bool ui185bModalOpen(){return uiSideKeyModalOpen();}
bool ui185bTimerVisible(){return page==Stopwatch&&pending==Stopwatch&&!ui185bModalOpen();}
#ifdef BOARD_WAVESHARE_143C
// The 1.43C has no clock chip, so SET YOUR CLOCK opens after every power-on
// that has no time source. BOOT answers "Later" there instead of being ignored,
// once the prompt has been up long enough to have been seen. A press before
// that was meant for the screen under it and is spent like one on any dialog.
static bool ui143cClockPromptLater(){
  if(!clockPrompt)return false;
  lastInteraction=millis();
  if(waveshare143c::clockPromptAnswers(clockPromptOpenedAt,millis())){lv_msgbox_close(clockPrompt);clockPrompt=nullptr;}
  return true;
}
#endif
void ui185bHome(){
  if(nodeKey("boot_hold",true))return; // BOOT held 0.7 s
#ifdef BOARD_WAVESHARE_143C
  if(ui143cClockPromptLater())return;
#endif
  lastInteraction=millis();if(ui185bModalOpen())return;
  menuTab=0;go(Menu);
  // Changing a tab stays on Menu, so explicitly rebuild its visible controls.
  if(page==Menu&&pending==Menu)page=Boot;
}
void ui185bCycle(){
  if(nodeKey("cycle_key"))return;
#ifdef BOARD_WAVESHARE_143C
  if(ui143cClockPromptLater())return;
#endif
  lastInteraction=millis();if(ui185bModalOpen()||page!=pending)return;
  if(uiStopwatchKey(true))return;
  // Use the visible page and tab so touchscreen navigation resets the cycle.
  switch(page){
    case Radar:ui185bHome();break;
    case Menu:
      if(menuTab==0){menuTab=1;go(Menu);if(pending==Menu)page=Boot;}
      else if(menuTab==1)go(Badge);
      else ui185bHome();
      break;
    case Badge:go(Clock);break;
    case Clock:go(Radar);break;
    default:ui185bHome();break;
  }
}
#endif
bool uiCommand(const String& cmd){
  if(cmd=="clock pig"){
    if(watchFace!=27||page!=Clock){Serial.println("CLOCK_PIG_ERROR select the Pig watch");return true;}
    dragon::Calendar d;clockLocal(d);Serial.printf("CLOCK_PIG x=%d target=%d look=%d reacting=%u time=%02d:%02d:%02d valid=%u\n",int(std::lround(pigX)),pigTarget,pigLook,pigReacting,d.hour,d.minute,d.second,wallTime()!=0);return true;
  }
  if(cmd=="clock pig left"||cmd=="clock pig right"){
    if(watchFace!=27||page!=Clock){Serial.println("CLOCK_PIG_ERROR select the Pig watch");return true;}
    pigReact(cmd.endsWith("left")?144:216);Serial.println("CLOCK_PIG_OK");return true;
  }
  if(cmd=="clock face"){Serial.printf("CLOCK_FACE index=%u name=%s\n",watchFace,watches[watchFace].name);return true;}
  if(cmd.startsWith("clock face ")){String value=cmd.substring(11);unsigned number=0;bool valid=value.length()>0&&value.length()<=2;for(unsigned i=0;i<value.length();++i){if(value[i]<'0'||value[i]>'9'){valid=false;break;}number=number*10+unsigned(value[i]-'0');}if(valid&&watchFaceAllowed(number)){watchFace=number;settings.putUChar("watch-face",watchFace);go(Clock);if(page==Clock)page=Boot;Serial.println("CLOCK_FACE_OK");}else Serial.println("CLOCK_FACE_ERROR");return true;}

  if(cmd=="ui layout"){lv_obj_update_layout(root);Serial.printf("UI_LAYOUT count=%lu page=%u\n",lv_obj_get_child_cnt(root),unsigned(page));for(unsigned i=0;i<lv_obj_get_child_cnt(root);++i){auto* o=lv_obj_get_child(root,i);lv_area_t a;lv_obj_get_coords(o,&a);Serial.printf("UI_WIDGET %u x=%d y=%d w=%d h=%d hidden=%u opa=%u children=%lu type=%s\n",i,a.x1,a.y1,a.x2-a.x1+1,a.y2-a.y1+1,lv_obj_has_flag(o,LV_OBJ_FLAG_HIDDEN),lv_obj_get_style_opa(o,0),lv_obj_get_child_cnt(o),lv_obj_check_type(o,&lv_label_class)?"label":lv_obj_check_type(o,&lv_btn_class)?"button":"object");}Serial.println("UI_LAYOUT_END");return true;}

  if(cmd=="ui test notification"){dragon::DeviceKey key{};uiNotify("Input test","Test detection notification",&key,false);Serial.println("UI_TEST_OK");return true;}
  if(cmd=="ui test watch-notification"){dragon::DeviceKey key{};uiNotify("Input test","Test watch-list notification",&key,true);Serial.println("UI_TEST_OK");return true;}
  if(cmd=="ui status"){Serial.printf("UI_STATUS page=%u actions=%lu last_action=%d notice=%u queued=%u system=%u\n",unsigned(page),inputActions,lastInputAction,notice!=nullptr,noticeQueue.count,systemQueue.count);return true;}
  if(cmd=="radar status"){
    Serial.printf("RADAR_SETTINGS theme=%u labels=%u recent=%u pages=1 plotted=%u primary=%d touches=%lu hits=%lu selected=%u",radarTheme,radarLabels,radarRecent,dotCount,radarPrimary,radarTouches,radarHits,radarHasSelection);
#ifdef BOARD_WAVESHARE_P4_KNOB
    unsigned classified=0;
    for(int i=0;i<dotCount;++i){
      const auto& c=contacts[dots[i].index];
      if(keyOf(c)==dots[i].key && dragon::p4::signatureFamily(c))++classified;
    }
    Serial.printf(" scope=%s classified=%u privacy=%u",candidatesOnly?"candidates":"all",classified,detector.privacy);
#endif
    Serial.println();
    return true;
  }
  if(cmd=="radar paint"){radarPrintStats();return true;}
  if(cmd=="radar paint reset"){radarStats=RadarPaintStats{};Serial.println("RADAR_PAINT_RESET");return true;}
  if(cmd=="radar dots"){for(int i=0;i<dotCount;++i)Serial.printf("RADAR_DOT %d x=%d y=%d color=%06lx selected=%u\n",i,dots[i].x,dots[i].y,contactColor(contacts[dots[i].index]),radarHasSelection&&dots[i].key==radarSelectedKey);Serial.println("RADAR_DOTS_END");return true;}
  if(cmd=="radar scope all"||cmd=="radar scope candidates"){candidatesOnly=cmd.endsWith("candidates");settings.putBool("candidates",candidatesOnly);radarPrepared=0;Serial.printf("RADAR_SCOPE %s\n",candidatesOnly?"candidates":"all");return true;}
  if(cmd=="radar labels on"||cmd=="radar labels off"){radarLabels=cmd.endsWith("on");settings.putBool("radar-labels",radarLabels);Serial.printf("RADAR_LABELS %u\n",radarLabels);return true;}
  if(cmd=="radar recent on"||cmd=="radar recent off"){radarRecent=cmd.endsWith("on");settings.putBool("radar-recent",radarRecent);Serial.printf("RADAR_RECENT %u\n",radarRecent);return true;}
  if(cmd=="radar next"||cmd=="radar previous"){Serial.println("RADAR_ALL_CONTACTS no pages");return true;}
  if(cmd.startsWith("radar theme ")){for(unsigned i=0;i<RadarThemeCount;++i)if(radarThemeActive(i)&&cmd.substring(12)==radarThemeCommands[i]){if(i==dragon::PersonalThemeId&&!personalThemeReady()){Serial.println("RADAR_THEME_ERROR upload a personal theme first");return true;}selectRadarTheme(i);go(Radar);if(page==pending)page=Boot;Serial.printf("RADAR_THEME %u\n",radarTheme);return true;}Serial.println("RADAR_THEME_ERROR unknown theme");return true;}
  if(cmd=="display status"){Serial.printf("DISPLAY_SETTINGS brightness=%d output=%d dim=%u off=%u dim_level=%u wake=%u\n",brightness,outputBrightness,detector.dimSeconds,detector.offSeconds,detector.idleBrightness,detector.wakeAlert);return true;}
  if(cmd.startsWith("display set ")){
    unsigned b=0,dim=0,off=0,level=0;char extra;
    if(sscanf(cmd.c_str(),"display set %u %u %u %u %c",&b,&dim,&off,&level,&extra)!=4||b<25||b>100||dim>600||off>600||level>25){Serial.println("DISPLAY_ERROR");return true;}
    brightness=b;detector.dimSeconds=dim;detector.offSeconds=off;detector.idleBrightness=level;settings.putUChar("brightness",brightness);detectorSave();lastInteraction=millis();outputBrightness=-1;
    if(page==Display){pending=Display;page=Boot;}Serial.println("DISPLAY_OK");return true;
  }
  return false;
}
