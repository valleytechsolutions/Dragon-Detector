"""Run the production Chain worker against a deterministic UART/power fixture."""
from pathlib import Path
import subprocess
import sys

root=Path(__file__).resolve().parents[1]
work=root/'.work/chain-transport-tests';work.mkdir(parents=True,exist_ok=True)
for name in ('Arduino.h','M5Unified.h','M5Chain.h','Preferences.h','app.h'):
    (work/name).write_text('#pragma once\n',encoding='utf-8')
(work/'chain_alerts.cpp').write_text((root/'firmware/src/chain_alerts.cpp').read_text(encoding='utf-8'),encoding='utf-8')
source=r'''
#define BOARD_CHAIN_CAPTAIN
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <string>
#include <vector>
#include <functional>
#include <cstring>
using String=std::string;
// Only startsWith differs from the standard string operations used by the driver.
#define startsWith(x) starts_with(x)
unsigned fakeNow=100,stopAt=0;
std::function<void()> tick;
uint32_t millis(){return fakeNow;}
struct Stop{};
void vTaskDelay(unsigned ms){fakeNow+=ms;if(tick)tick();if(fakeNow>=stopAt)throw Stop{};}
using portMUX_TYPE=int;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(x) ((void)0)
#define portEXIT_CRITICAL(x) ((void)0)
#define pdMS_TO_TICKS(x) (x)
#define pdPASS 1
#define CHAIN_RX 17
#define CHAIN_TX 18
int xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void*,int){return 1;}
template<class T> T constrain(T n,int lo,int hi){return std::clamp(n,T(lo),T(hi));}
struct {template<class... T> void printf(const char*,T...){}void println(const char*){}} Serial;
struct Preferences{void begin(const char*,bool){}uint8_t getUChar(const char*,uint8_t n){return n;}void putUChar(const char*,uint8_t){}};
struct HardwareSerial{explicit HardwareSerial(int port){assert(port==1);}};
namespace m5{enum{ext_PB1=1};}
struct Power{bool boost=false,route=false;struct PM1{bool enabled=false;bool setExtOutput(bool n){enabled=n;return true;}}M5pm1;bool setExtOutput(bool n,int mask){assert(mask==m5::ext_PB1);route=n;return true;}};
struct Speaker{unsigned notes=0,stops=0;bool begin(){return true;}void stop(){++stops;}void setVolume(unsigned n){assert(n<=255);}void tone(unsigned,unsigned){++notes;}};
struct{Power Power;Speaker Speaker;}M5;
struct{bool quiet=false;}detector;
bool radioEnabled=true,alertSound=true;
void audioBeep();
enum chain_status_t{CHAIN_OK,CHAIN_TIMEOUT};
enum chain_device_type_t{CHAIN_UNKNOWN_TYPE_CODE,CHAIN_RGB_TYPE_CODE,CHAIN_BUZZER_TYPE_CODE};
enum{RGB_PIXEL_MODE,CHAIN_SAVE_FLASH_DISABLE,BUZZER_MODE_AUTO_PLAY,BUZZER_STATUS_OFF};
struct Frame{unsigned at,id,brightness;uint16_t pixels[64];};
struct Note{unsigned at,id,hz,duty,ms;};
struct Chain{
 bool online=true,fail=false;unsigned probes=0,enumerations=0,lights=0,stops=0,brightness=0;
 std::vector<Frame> frames;std::vector<Note> notes;
 void begin(HardwareSerial*,unsigned baud,int rx,int tx){assert(baud==115200&&rx==17&&tx==18);}
 // Some module chains answer enumeration but do not return a heartbeat.
 bool isDeviceConnected(unsigned,unsigned){return false;}
 unsigned getEnumPleaseNum(){return 0;}
 chain_status_t getDeviceNum(uint16_t* n,unsigned timeout){assert(timeout<=45);++probes;++enumerations;*n=online?3:0;return online?CHAIN_OK:CHAIN_TIMEOUT;}
 chain_status_t getDeviceType(unsigned id,chain_device_type_t* type,unsigned){*type=id==1?CHAIN_RGB_TYPE_CODE:id==2?CHAIN_BUZZER_TYPE_CODE:CHAIN_UNKNOWN_TYPE_CODE;return CHAIN_OK;}
 chain_status_t setRGBMode(unsigned id,int,uint8_t* op,unsigned){assert(id==1);*op=1;return CHAIN_OK;}
 chain_status_t setBuzzerMode(unsigned id,int,uint8_t* op,unsigned){assert(id==2);*op=1;return CHAIN_OK;}
 chain_status_t setBuzzerStatus(unsigned id,int,uint8_t* op,unsigned){assert(id==2);++stops;*op=1;return CHAIN_OK;}
 chain_status_t setRGBValue(unsigned id,int,int,uint8_t* p,int n,uint8_t* op,unsigned){assert(id==2&&n==3&&p[0]==0&&p[1]==0&&p[2]==0);++lights;*op=1;return CHAIN_OK;}
 chain_status_t setRGBBrightness(unsigned id,unsigned value,uint8_t* op,int save,unsigned){assert(id==1&&value<=50&&save==CHAIN_SAVE_FLASH_DISABLE);brightness=value;*op=fail?0:1;return CHAIN_OK;}
 chain_status_t setRGBBufferRefresh(unsigned id,uint16_t (&p)[64],uint8_t* op,unsigned){assert(id==1);Frame f{fakeNow,id,brightness,{}};memcpy(f.pixels,p,sizeof(p));frames.push_back(f);*op=fail?0:1;return CHAIN_OK;}
 chain_status_t setBuzzerAutoPlay(unsigned id,unsigned hz,unsigned duty,unsigned ms,uint8_t* op,unsigned){assert(id==2&&hz>=100&&hz<=10000&&duty<=50);notes.push_back({fakeNow,id,hz,duty,ms});*op=1;return CHAIN_OK;}
};
#include "chain_alerts.cpp"
void audioBeep(){captainTone(1000,100,40);}
uint32_t captainInputDrops(){return 0;} // the key queue is board_chain_captain.cpp's (test_chain_captain.py)
bool lit(){return std::any_of(bus.frames.back().pixels,bus.frames.back().pixels+64,[](uint16_t n){return n!=0;});}
int main(){
 chainBegin();assert(powered&&workerReady&&M5.Power.route&&M5.Power.M5pm1.enabled);assert(captainAudioBegin());
 assert(chainBrightness()==25);chainCommand("chain brightness 51");assert(chainBrightness()==25);
 chainCommand("chain brightness 10");assert(chainBrightness()==10);
 stopAt=9200;unsigned probesBeforeFailure=0,notesBeforeReconnect=0;
 tick=[&]{
  chainLoop();
  if(fakeNow==110){assert(rgbCount==1&&buzzerCount==1);chainDetection(dragon::Family::Axon);captainTone(1500,500,40);}
  if(fakeNow==150){assert(lit());assert(bus.frames.back().pixels[16]==0xf800&&bus.frames.back().pixels[23]==0x001f);assert(bus.notes.size()==1&&bus.notes[0].hz==1500&&bus.notes[0].ms<=500&&bus.notes[0].ms>0);assert(M5.Speaker.notes==0);}
  if(fakeNow==210){detector.quiet=true;chainLoop();}
  if(fakeNow==240){assert(!lit()&&bus.stops>=2);detector.quiet=false;radioEnabled=false;chainCommand("chain test tracker");}
  if(fakeNow==300){assert(lit()&&!radioEnabled);}
  if(fakeNow==5300){assert(!lit());bus.online=false;chainCommand("chain rescan");}
  if(fakeNow==6200){assert(rgbCount==0&&buzzerCount==0);captainTone(900,100,40);assert(M5.Speaker.notes==1);notesBeforeReconnect=bus.notes.size();bus.online=true;chainCommand("chain rescan");}
  if(fakeNow==7500){assert(rgbCount==1&&buzzerCount==1);assert(bus.notes.size()==notesBeforeReconnect);captainTone(1200,100,40);}
  if(fakeNow==7700){assert(bus.notes.size()==notesBeforeReconnect+1);bus.fail=true;chainCommand("chain brightness 25");probesBeforeFailure=bus.probes;}
 };
 try{worker(nullptr);}catch(const Stop&){}
 assert(errors>0&&bus.probes-probesBeforeFailure<=2);
 for(unsigned i=2;i<unsigned(dragon::Family::Count);++i){chainCommand(String("chain test ")+dragon::chainPattern(dragon::Family(i)).key);assert(policy.active==dragon::Family(i));}
 chainCommand("chain test unknown");assert(policy.active==dragon::Family::Adult);
 puts("PASS production Chain power/discovery, unknown-node isolation, RGB/buzzer output, quiet/standby, preview, hotplug, stale-tone rejection and bounded retry");
}
'''
(work/'transport.cpp').write_text(source,encoding='utf-8')
includes=['-I'+str(p) for p in (work,root/'firmware/include',root/'lib/opendroneid/src')]
subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++20','-UNDEBUG',*includes,str(work/'transport.cpp'),'-o',str(work/'transport.exe')],check=True)
subprocess.run([str(work/'transport.exe')],check=True)
