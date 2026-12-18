#include "rectangular_launcher.h"
#include "rectangular_navigation.h"
static dragon::RectangularLauncher watchLauncher;
static dragon::WatchHomeSwipe watchHomeSwipe;
static bool watchHomePending=false;
static bool uiSideKeyModalOpen();
static const dragon::WatchApp watchApps[]={
  {"Dragon Radar","Live nearby signals",1,1,0},
  {"Radio modes","Choose a detector or wardriving node",7100,int(p4ui::Action::Modes),0},
  {"Biscuit Node","Connect to your Biscuit core",-22800,-22800,0},
  {"JCMK Node","Connect to your JCMK core",-22801,-22801,0},
#ifndef BOARD_ESP_MOSAICO
  {"Attacks","Wi-Fi and Bluetooth research tools",7103,7103,0},
  {"BLE Lab","Discovery, GATT and reverse engineering",7000,int(p4ui::Action::BleLab),0},
#endif
  {"Radio tools","Capture, analysis and network tools",7102,7102,0},
  {"Wi-Fi","Nearby access points",20,20,0},
  {"Bluetooth","Nearby Bluetooth devices",21,int(p4ui::Action::BleContacts),0},
  {"Hunt","Follow a selected signal",57,57,0},
#ifdef BOARD_ESP_MOSAICO
  {"Music","MP3 and WAV files in device storage",-22900,int(p4ui::Action::Library),1},
  {"Voice Recorder","Record and play back from device storage",190,190,1},
  {"Files","Browse device storage",32,32,1},
#else
  {"Music","MP3 and WAV files on your SD card",-22900,int(p4ui::Action::Library),1},
  {"Voice Recorder","Record and play back from the SD card",190,190,1},
  {"SD files","Browse your card",32,32,1},
  {"BadUSB","USB keyboard automation",7200,7200,1},
#endif
  {"Notebook","Review saved observations",153,153,1},
  {"History","Saved detections",60,60,1},
  {"Activity","Live detection activity",116,116,1},
  {"Clock","Swipe sideways to change the face",133,133,2},
  {"Stopwatch","Timing and locksport sessions",130,130,2},
  {"My badge","Your selected badge",50,50,2},
  {"Settings","Time, date, appearance and sound",40,40,3},
  {"Detectors","Detection preferences",61,61,3},
  {"Alerts","Detection notifications",22,22,3},
#ifdef BOARD_ESP_MOSAICO
  {"Power off","Save files and shut down",180,180,3},
#endif
  {"Radio health","Device and radio diagnostics",99,99,3}
};
static void watchOpenApp(int id){
  if(id==-22800||id==-22801){
    if(nodeStart(id==-22800?NodeKind::Biscuit:NodeKind::Jcmk))go(Node);
    else {auto* box=uiMessageBox(root,"NODE",nodeError(),nullptr,true);lv_obj_set_width(box,lv_disp_get_hor_res(nullptr)-48);lv_obj_center(box);}
    return;
  }
  if(id==-22900){directory="/music";go(Files);return;}
  runAction(id);
}
static void buildWatchLauncher(){
  watchLauncher.create(root,uiColors(),watchApps,sizeof(watchApps)/sizeof(*watchApps),watchOpenApp);
}
