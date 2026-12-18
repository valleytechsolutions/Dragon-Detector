// MIT. DDB1 is an 8-byte header followed by big-endian RGB565 pixels.
#include "app.h"
#include "background_radio.h"
#include "flash_budget.h"
#include "board_pins.h"
#include <LittleFS.h>
#include <Preferences.h>
#include <lvgl.h>
extern const lv_img_dsc_t vts_logo;
extern bool badgeStockPixels(uint8_t*,size_t);
static bool ready=false;
static uint8_t* pixels=nullptr;
static lv_img_dsc_t image;
static lv_obj_t* picture=nullptr;
static Preferences prefs;
static bool validHeader(const uint8_t* h){return !memcmp(h,"DDB1",4) && (h[4]|h[5]<<8)==SCREEN_RES && (h[6]|h[7]<<8)==SCREEN_HEIGHT;}
static bool load(){
  File f;if(ready && LittleFS.exists("/badges/active.rgb565"))f=LittleFS.open("/badges/active.rgb565");uint8_t h[8];
  size_t size=SCREEN_WIDTH*SCREEN_HEIGHT*2;
  const bool headerRead=f && f.read(h,8)==8;
  bool saved=headerRead && f.size()==size+8 && validHeader(h);
#ifdef BOARD_WAVESHARE_C5_169
  // Keep an existing 0.14.9 square badge centered until its owner uploads a new one.
  const size_t legacyBytes=SCREEN_RES*SCREEN_RES*2;
  const bool legacy=headerRead && f.size()==legacyBytes+8 && !memcmp(h,"DDB1",4) &&
    (h[4]|h[5]<<8)==SCREEN_RES && (h[6]|h[7]<<8)==SCREEN_RES;
#endif
  uint8_t* next=(uint8_t*)ps_malloc(size);
  bool ok=false;
  if(next){
    if(saved)ok=f.read(next,size)==size;
#ifdef BOARD_WAVESHARE_C5_169
    else if(legacy){memset(next,0,size);ok=f.read(next+(SCREEN_HEIGHT-SCREEN_RES)/2*SCREEN_WIDTH*2,legacyBytes)==legacyBytes;}
#endif
    else {memset(next,0,size);const size_t stockBytes=SCREEN_RES*SCREEN_RES*2;ok=badgeStockPixels(next+(SCREEN_HEIGHT-SCREEN_RES)/2*SCREEN_WIDTH*2,stockBytes);}
  }f.close();if(!ok){free(next);return false;}
  lv_img_cache_invalidate_src(&image);if(pixels)free(pixels);pixels=next;image={};
  image.header.cf=LV_IMG_CF_TRUE_COLOR;image.header.w=SCREEN_RES;image.header.h=SCREEN_HEIGHT;image.data_size=size;image.data=pixels;
  if(picture)lv_img_set_src(picture,&image);return true;
}
void badgeInit(){
  prefs.begin("dd-badge",false);
  // Never format on a mount error: factory images initialize the filesystem.
  ready=LittleFS.begin(false,"/littlefs",8,"spiffs");
  if(ready){LittleFS.mkdir("/badges");
    if(!LittleFS.exists("/badges/active.rgb565") && LittleFS.exists("/badges/previous.rgb565"))LittleFS.rename("/badges/previous.rgb565","/badges/active.rgb565");
    LittleFS.remove("/badges/upload.part");
  }
  Serial.printf("BADGE storage=%s resolution=%d\n",ready?"OK":"MISSING",SCREEN_RES);
  if(prefs.getBool("boot",false))uiShow("badge");
}
void badgeUnload(){picture=nullptr;lv_img_cache_invalidate_src(&image);if(pixels){free(pixels);pixels=nullptr;}}
void badgeView(void* parent){
  picture=lv_img_create((lv_obj_t*)parent);lv_img_set_src(picture,&vts_logo);load();
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  const int scale=std::min(lv_disp_get_hor_res(nullptr)*256/SCREEN_WIDTH,lv_disp_get_ver_res(nullptr)*256/SCREEN_HEIGHT);lv_img_set_zoom(picture,scale);
#endif
  lv_obj_center(picture);
  lv_obj_add_flag(picture,LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(picture,[](lv_event_t*){uiShow("menu");},LV_EVENT_LONG_PRESSED,nullptr);
}
void badgeLoop(){
  // Small slow shift and idle dimming (in UI) reduce sustained AMOLED exposure.
  static uint32_t shifted=0;if(picture && millis()-shifted>60000){shifted=millis();int d=int((shifted/60000)%5)-2;lv_obj_align(picture,LV_ALIGN_CENTER,d,-d);}
}
bool badgeCommand(const String& c){
  if(c=="badge checksum"){File f=ready?LittleFS.open("/badges/active.rgb565"):File();uint32_t crc=0xffffffff;size_t size=f?f.size():0;uint8_t b[512];while(f&&f.available()){size_t n=f.read(b,sizeof(b));if(!n)break;crc=dragon::crc32(b,n,crc);}f.close();Serial.printf("BADGE_CHECKSUM bytes=%u crc=%08lx boot=%u\n",unsigned(size),crc^0xffffffff,prefs.getBool("boot",false));return true;}
  if(c=="badge info"){Serial.printf("BADGE_INFO " DRAGON_VERSION " %d %s %s\n",SCREEN_RES,ready?"READY":"NO_STORAGE",BOARD_NAME);return true;}
  if(c=="badge show"){uiShow("badge");return true;}
  if(c=="badge boot on" || c=="badge boot off"){prefs.putBool("boot",c.endsWith("on"));Serial.println("BADGE_OK");return true;}
  if(!c.startsWith("badge upload "))return false;
  unsigned long length=0,checksum=0;char extra;
  if(sscanf(c.c_str(),"badge upload %lu %lx %c",&length,&checksum,&extra)!=2 || length!=8+SCREEN_WIDTH*SCREEN_HEIGHT*2 || !ready || !dragon::storageFits(LittleFS.totalBytes(),LittleFS.usedBytes(),length+16384)){Serial.println("BADGE_ERROR size or storage reserve");return true;}
  if(LittleFS.exists("/badges/upload.part"))LittleFS.remove("/badges/upload.part");File f=LittleFS.open("/badges/upload.part",FILE_WRITE);
  if(!f){Serial.println("BADGE_ERROR open");return true;}
  RadioTransfer transfer;Serial.println("BADGE_READY");
  static uint8_t buffer[1024];uint8_t header[8]{};size_t received=0;uint32_t crc=0xffffffffu,last=millis(),lastAck=last;bool ok=true;
  while(received<length && millis()-last<5000){
    size_t available=Serial.available();if(!available){
      // A Windows native USB packet can stall even with short writes. Repeat
      // the cumulative ACK to release it; never ask the host to resend pixels.
      // Keep the original inactivity deadline so unplugged uploads still abort.
      if(millis()-lastAck>=250){
        if(received)Serial.printf("\nBADGE_ACK %u\n\n",unsigned(received));else Serial.println("\nBADGE_READY\n");
        lastAck=millis();
      }
      radioTransferTick();delay(1);continue;
    }
    size_t n=Serial.readBytes(buffer,std::min(sizeof(buffer),std::min(available,size_t(length-received))));
    if(received<8)memcpy(header+received,buffer,std::min(n,8-received));
    crc=dragon::crc32(buffer,n,crc);if(f.write(buffer,n)!=n){ok=false;break;}
    // Terminate ACK bursts with a short USB packet. Multiple 16-byte ACKs can
    // otherwise fill a native USB-JTAG packet and stall Windows at a boundary.
    received+=n;last=lastAck=millis();Serial.printf("BADGE_ACK %u\n\n",unsigned(received));radioTransferTick();delay(1);
  }
  f.flush();f.close();
  if(!ok||received!=length)Serial.printf("BADGE_TRANSFER received=%u expected=%lu write_ok=%u\n",unsigned(received),length,ok);
  ok=ok && received==length && (crc^0xffffffffu)==checksum && validHeader(header);
  if(ok){
    if(LittleFS.exists("/badges/previous.rgb565"))LittleFS.remove("/badges/previous.rgb565");
    bool had=LittleFS.exists("/badges/active.rgb565");
    if(had)ok=LittleFS.rename("/badges/active.rgb565","/badges/previous.rgb565");
    if(ok)ok=LittleFS.rename("/badges/upload.part","/badges/active.rgb565");
    if(!ok && had && !LittleFS.exists("/badges/active.rgb565"))LittleFS.rename("/badges/previous.rgb565","/badges/active.rgb565");
  }
  if(!ok)LittleFS.remove("/badges/upload.part");
  if(ok){prefs.putBool("boot",true);if(picture)load();uiShow("badge");}
  Serial.println(ok?"\nBADGE_OK\n":"\nBADGE_ERROR transfer or checksum\n");return true;
}
