#ifdef BOARD_CHAIN_CAPTAIN
#include "app.h"
#include "chain_alerts.h"
#include "chain_alert_policy.h"
#include <M5Unified.h>
#include <M5Chain.h>
#include <Preferences.h>
#include <atomic>
#include <cstring>

namespace {
Chain bus;
HardwareSerial chainSerial(1);
Preferences prefs;
dragon::ChainAlertPolicy policy;
portMUX_TYPE stateLock=portMUX_INITIALIZER_UNLOCKED;
struct Output {
  uint16_t pixels[64]{};
  uint16_t hz=0,ms=0;
  uint8_t volume=0,brightness=25;
  uint32_t frame=1,tone=1,toneAt=0;
} output;
std::atomic<unsigned> rgbCount{0},buzzerCount{0},errors{0};
std::atomic<unsigned> nodeCount{0},probes{0};
std::atomic<int> probeStatus{CHAIN_TIMEOUT};
std::atomic<bool> rescan{false};
bool powered=false,workerReady=false,speakerReady=false;
uint32_t previewUntil=0;
constexpr unsigned MaxNodes=16;
constexpr uint32_t Timeout=45;

bool accepted(chain_status_t status,const uint8_t& operation){
  if(status==CHAIN_OK&&operation==1)return true;
  ++errors;rescan=true;return false;
}
void worker(void*){
  uint8_t rgb[MaxNodes]{},buzz[MaxNodes]{};unsigned nr=0,nb=0;
  uint32_t probe=0,frame=0,tone=0;
  bus.begin(&chainSerial,115200,CHAIN_RX,CHAIN_TX);
  for(;;){
    uint32_t now=millis();
    if(!probe||uint32_t(now-probe)>=5000||(rescan.load()&&uint32_t(now-probe)>=1000)){
      const bool requested=rescan.exchange(false);
      probe=now;
      const bool changed=bus.getEnumPleaseNum()!=0;
      uint16_t count=0;
      // Enumeration also assigns addresses; do not require a heartbeat first.
      const chain_status_t status=bus.getDeviceNum(&count,Timeout);
      probeStatus=status;++probes;
      count=status==CHAIN_OK?std::min<uint16_t>(count,MaxNodes):0;
      const bool topologyChanged=count!=nodeCount.exchange(count);
      if(!count){nr=nb=0;rgbCount=0;buzzerCount=0;}
      if(count&&(requested||changed||topologyChanged||(!nr&&!nb))){
      nr=nb=0;rgbCount=0;buzzerCount=0;
        // No allocation based on module-reported counts; leave unknown nodes untouched.
        for(uint16_t id=1;id<=count;++id){
          chain_device_type_t kind=CHAIN_UNKNOWN_TYPE_CODE;
          if(bus.getDeviceType(id,&kind,Timeout)!=CHAIN_OK){++errors;continue;}
          uint8_t op=0;
          if(kind==CHAIN_RGB_TYPE_CODE){
            if(accepted(bus.setRGBMode(id,RGB_PIXEL_MODE,&op,Timeout),op))rgb[nr++]=id;
          }else if(kind==CHAIN_BUZZER_TYPE_CODE){
            if(accepted(bus.setBuzzerMode(id,BUZZER_MODE_AUTO_PLAY,&op,Timeout),op)){
              buzz[nb++]=id;op=0;accepted(bus.setBuzzerStatus(id,BUZZER_STATUS_OFF,&op,Timeout),op);
              uint8_t dark[3]{};op=0;accepted(bus.setRGBValue(id,0,1,dark,3,&op,Timeout),op);
            }
          }
        }
      rgbCount=nr;buzzerCount=nb;frame=0;
      // Never replay an old note just because a module has reconnected.
      portENTER_CRITICAL(&stateLock);tone=output.tone;portEXIT_CRITICAL(&stateLock);
      }
    }
    Output next;portENTER_CRITICAL(&stateLock);next=output;portEXIT_CRITICAL(&stateLock);
    if(next.frame!=frame){
      for(unsigned i=0;i<nr;++i){
        uint8_t op=0;
        accepted(bus.setRGBBrightness(rgb[i],next.brightness,&op,CHAIN_SAVE_FLASH_DISABLE,Timeout),op);
        op=0;accepted(bus.setRGBBufferRefresh(rgb[i],next.pixels,&op,Timeout),op);
      }
      frame=next.frame;
    }
    if(next.tone!=tone){
      const uint32_t age=uint32_t(millis()-next.toneAt);
      for(unsigned i=0;i<nb;++i){
        uint8_t op=0;
        if(next.hz&&next.volume&&age<next.ms)
          accepted(bus.setBuzzerAutoPlay(buzz[i],constrain(next.hz,100,10000),std::min<unsigned>(50,(unsigned(next.volume)+1)/2),next.ms-age,&op,Timeout),op);
        else accepted(bus.setBuzzerStatus(buzz[i],BUZZER_STATUS_OFF,&op,Timeout),op);
      }
      tone=next.tone;
    }
    vTaskDelay(pdMS_TO_TICKS(10));
  }
}
void publishFrame(){
  uint16_t pixels[64];policy.frame(pixels,millis());
  portENTER_CRITICAL(&stateLock);
  if(memcmp(pixels,output.pixels,sizeof(pixels))){memcpy(output.pixels,pixels,sizeof(pixels));++output.frame;}
  portEXIT_CRITICAL(&stateLock);
}
}
void chainBegin(){
  prefs.begin("dd-chain",false);output.brightness=std::min<uint8_t>(50,prefs.getUChar("brightness",25));
  // Captain routes the PM1 boost through IOE1 G4, then PM1 G3 to Chain.
  powered=M5.Power.M5pm1.setExtOutput(true)&&M5.Power.setExtOutput(true,m5::ext_PB1);
  if(powered)workerReady=xTaskCreatePinnedToCore(worker,"dd-chain",6144,nullptr,1,nullptr,0)==pdPASS;
  Serial.printf("CHAIN_READY power=%u worker=%u brightness=%u\n",powered,workerReady,output.brightness);
}
bool captainAudioBegin(){speakerReady=M5.Speaker.begin();return speakerReady||workerReady;}
void captainTone(uint16_t hz,uint16_t ms,uint8_t volume){
  if(detector.quiet||!alertSound){hz=ms=volume=0;}
  portENTER_CRITICAL(&stateLock);output.hz=hz;output.ms=ms;output.volume=volume;output.toneAt=millis();++output.tone;portEXIT_CRITICAL(&stateLock);
  if(speakerReady){
    if(buzzerCount||!hz||!ms||!volume)M5.Speaker.stop();
    else {M5.Speaker.setVolume(unsigned(volume)*255/100);M5.Speaker.tone(hz,ms);}
  }
}
void chainDetection(dragon::Family family){
  policy.offer(family,millis(),radioEnabled&&!detector.quiet);publishFrame();
}
void chainLoop(){
  const uint32_t now=millis();
  if(previewUntil&&int32_t(now-previewUntil)>=0)previewUntil=0;
  policy.tick(now,(radioEnabled||previewUntil)&&!detector.quiet);publishFrame();
  bool stop=false;
  portENTER_CRITICAL(&stateLock);
  stop=(detector.quiet||!alertSound)&&output.hz;
  portEXIT_CRITICAL(&stateLock);
  if(stop)captainTone(0,0,0);
}
bool chainCommand(const String& c){
  if(c=="chain status"){
    uint8_t brightness;uint32_t frame;portENTER_CRITICAL(&stateLock);brightness=output.brightness;frame=output.frame;portEXIT_CRITICAL(&stateLock);
    Serial.printf("CHAIN_STATUS power=%u worker=%u rgb=%u buzzer=%u errors=%u brightness=%u quiet=%u nodes=%u probes=%u probe_status=%d pattern=%s frame=%lu key_drops=%lu\n",powered,workerReady,rgbCount.load(),buzzerCount.load(),errors.load(),brightness,detector.quiet,nodeCount.load(),probes.load(),probeStatus.load(),policy.active==dragon::Family::Count?"off":dragon::chainPattern(policy.active).key,(unsigned long)frame,(unsigned long)captainInputDrops());return true;
  }
  if(c=="chain rescan"){rescan=true;Serial.println("CHAIN_OK rescan requested");return true;}
  if(c.startsWith("chain brightness ")){
    unsigned value;char extra;
    if(sscanf(c.c_str(),"chain brightness %u %c",&value,&extra)!=1||value>50){Serial.println("CHAIN_ERROR brightness 0..50");return true;}
    portENTER_CRITICAL(&stateLock);output.brightness=value;++output.frame;portEXIT_CRITICAL(&stateLock);
    prefs.putUChar("brightness",value);Serial.println("CHAIN_OK");return true;
  }
  if(c.startsWith("chain test ")){
    dragon::Family family=dragon::Family::Count;
    for(unsigned i=0;i<unsigned(dragon::Family::Count);++i){
      const auto& pattern=dragon::chainPattern(dragon::Family(i));
      if(pattern.priority&&!strcmp(c.c_str()+11,pattern.key)){family=dragon::Family(i);break;}
    }
    if(c=="chain test alert")family=dragon::Family::Skimmer;
    if(family==dragon::Family::Count){Serial.println("CHAIN_ERROR unknown detection pattern");return true;}
    if(detector.quiet){Serial.println("CHAIN_ERROR quiet mode");return true;}
    previewUntil=millis()+dragon::ChainAlertPolicy::Duration;
    policy.clear();policy.offer(family,millis(),true,true);publishFrame();audioBeep();
    Serial.printf("CHAIN_TEST pattern=%s / %s; verify attached outputs\n",dragon::chainPattern(family).key,dragon::chainPattern(family).label);return true;
  }
  return false;
}
uint8_t chainBrightness(){uint8_t v;portENTER_CRITICAL(&stateLock);v=output.brightness;portEXIT_CRITICAL(&stateLock);return v;}
String chainSummary(){
  if(!powered)return "Chain power unavailable";
  if(!workerReady)return "Chain driver unavailable";
  char text[80];snprintf(text,sizeof(text),"RGB: %u / Buzzer: %u / Light: %u%%",rgbCount.load(),buzzerCount.load(),chainBrightness());return text;
}
#endif
