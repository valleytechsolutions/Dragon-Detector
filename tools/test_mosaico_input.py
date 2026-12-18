"""Exercise the Mosaico production input and power routines with BSP fault scripts."""
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "firmware/src/board_esp_mosaico.cpp").read_text(encoding="utf-8")
storage = (root / "firmware/src/storage.cpp").read_text(encoding="utf-8")

def function(name, text=source):
    start = text.index(name)
    brace = text.index("{", start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (text[end] == "{") - (text[end] == "}")
        end += 1
    return text[start:end]

test = r'''
#include "mosaico_input.h"
#include <cassert>
#include <cstdint>
#include <vector>
#include <string>
#include <algorithm>
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_ERR_NOT_FINISHED=1,LV_INDEV_STATE_PR=1,LV_INDEV_STATE_REL=0,BSP_DISPLAY_ROTATE_0=0;
struct lv_indev_drv_t{};
struct lv_indev_t{};
struct lv_indev_data_t{struct {int x=0,y=0;}point;int state=0;};
struct esp_lcd_touch_point_data_t{uint16_t x=0,y=0;};
using esp_lcd_touch_handle_t=void*;
uint32_t clockMs=0;
uint32_t millis(){return clockMs;}
void delay(unsigned n);
std::vector<std::string> calls;
struct Logger{template<class...T>void printf(const char*,T...){}void println(const char*){}}Serial;
dragon::MosaicoPointer contact;
lv_indev_t pointerObject,*pointer=&pointerObject;
esp_lcd_touch_handle_t touch=nullptr;
uint32_t touchAttemptAt=0,touchAttempts=0,touchRecoveries=0,touchErrors=0;
bool touchAttempted=false;
int touchLastError=ESP_OK;
int initResult=-1,readResult=ESP_OK,getResult=ESP_OK,wakeResult=ESP_OK;
esp_lcd_touch_point_data_t physical{70,80};uint8_t physicalCount=1;
int bsp_touch_new(int,esp_lcd_touch_handle_t* out){calls.push_back("init");if(initResult==ESP_OK)*out=&physical;return initResult;}
int esp_lcd_touch_exit_sleep(esp_lcd_touch_handle_t){calls.push_back("recover");return wakeResult;}
int esp_lcd_touch_read_data(esp_lcd_touch_handle_t){return readResult;}
int esp_lcd_touch_get_data(esp_lcd_touch_handle_t,esp_lcd_touch_point_data_t* p,uint8_t* count,int){*p=physical;*count=physicalCount;return getResult;}
void uiMosaicoCancelTouch(){calls.push_back("cancel-gesture");}
void lv_indev_wait_release(lv_indev_t*){calls.push_back("cancel-pointer");}
bool uiTouch(bool down,int,int){calls.push_back(down?"ui-down":"ui-up");return true;}
bool sensorsAttempted=false,batteryReady=false,imuReady=false,magReady[2]{},rtcAvailable=true;
uint32_t sensorsAttemptAt=0;unsigned batteryInits=0,imuInits=0,magInits[2]{};
using bsp_magnetometer_t=int;
bool secondMagPresent=false;
int bsp_battery_init(){++batteryInits;return ESP_OK;}
void* bsp_imu_get_handle(){return imuReady?&physical:nullptr;}
int bsp_imu_init(){++imuInits;return ESP_OK;}
int bsp_magnetometer_init(int id){++magInits[id];return id==0||secondMagPresent?ESP_OK:-1;}

struct {bool running=false;}stopwatch;
unsigned busy=0;bool loggingEnabled=true,radioEnabled=true;uint32_t motorUntil=5;
bool reconRecording(){return busy&1;}bool reconStorageBusy(){return busy&2;}
bool reconOwnsRadio(){return busy&4;}bool wardriveBusy(){return busy&8;}
bool wardriveUploadBusy(){return busy&16;}bool nodeBusy(){return busy&32;}
bool voiceRecording(){return busy&64;}
bool voiceOk=true,closeOk=true,batteryCuts=false;int syncResult=0,shutdownResult=0,storageWakeResult=0;
bool voiceShutdown(unsigned n){assert(n==1000);calls.push_back("voice-close");return voiceOk;}
// Compile the actual storage close/open/append routines as well: shutdown
// fallback must keep writing events, not merely restore the enabled flag.
struct String{
  std::string value;
  String(const char* s):value(s){}String(std::string s):value(s){}
  String(unsigned n):value(std::to_string(n)){}
  friend String operator+(const String& a,const String& b){return a.value+b.value;}
};
std::vector<std::string> logPaths,logLines;
unsigned closes=0,flushes=0;
struct File{
  bool opened=false;
  explicit operator bool()const{return opened;}
  size_t size()const{return 0;}
  size_t println(const String& s){if(!opened)return 0;logLines.push_back(s.value);return s.value.size()+1;}
  void flush(){++flushes;}void close(){opened=false;++closes;}
}eventFile{true},pcapFile{true};
struct Card{File open(const String& path,int){logPaths.push_back(path.value);return File{true};}}CardFS;
constexpr int FILE_WRITE=1,pdTRUE=1;bool sdReady=true;int sdMutex=0;
unsigned segment=0,storageDrops=0,radioTransferDepth=0;String sessionPath("/dragon/session-test");
unsigned pdMS_TO_TICKS(unsigned n){return n;}
int xSemaphoreTake(int,unsigned n){if(n==1000){calls.push_back("storage-close");return closeOk;}return pdTRUE;}
void xSemaphoreGive(int){}
int bsp_nand_flash_enter_power_save(){calls.push_back("nand-sync");return syncResult;}
int bsp_nand_flash_exit_power_save(){calls.push_back("nand-wake");return storageWakeResult;}
void audioStop(){calls.push_back("audio-stop");}
void audioAmplifier(bool on){calls.push_back(on?"audio-on":"audio-mute");}
void bsp_motor_set(bool on){assert(!on);calls.push_back("motor-stop");}
void setRadio(bool on){radioEnabled=on;calls.push_back(on?"radio-on":"radio-off");}
struct PowerCut{};
int bsp_power_set_shutdown(bool on){calls.push_back(on?"shutdown-low":"shutdown-release");if(on&&batteryCuts)throw PowerCut{};return on?shutdownResult:ESP_OK;}
void delay(unsigned n){assert(n==500);calls.push_back("wait-power");}
'''
test += '\n'.join(function(name, storage) for name in (
    "static bool openLog(", "static void append(", "bool watcherCloseStorage("))
test += '\n'.join(function(name) for name in (
    "void tryTouch(", "void readTouch(", "void mosaicoResetPointer(", "void boardSensorsBegin(", "bool mosaicoPowerOff("))
test += r'''
int main(){
  using Sample=dragon::MosaicoPointer::Sample;
  dragon::MosaicoPointer model;
  assert(model.update(Sample::Report,true,10,20,0).down);
  assert(model.update(Sample::Idle,false,0,0,4000).down); // idle is not a manufactured release
  assert(model.update(Sample::Fault,false,0,0,4100).down);
  auto lost=model.update(Sample::Fault,false,0,0,4220);assert(lost.cancel&&!lost.down);
  assert(!model.update(Sample::Report,true,15,25,4250).down);
  assert(!model.update(Sample::Report,false,0,0,4260).down);
  assert(model.update(Sample::Report,true,12,25,4300).down);
  model.viewChanged();assert(!model.update(Sample::Report,true,12,25,4400).down);
  model.update(Sample::Report,false,0,0,4410);
  assert(model.update(Sample::Report,true,22,35,4500).down);
  model.update(Sample::Fault,false,0,0,0xfffffff0u);
  assert(model.update(Sample::Fault,false,0,0,120).cancel); // millis wrap

  calls.clear();tryTouch(0);assert(touch==nullptr&&touchAttempts==1);
  initResult=ESP_OK;tryTouch(1999);assert(touch==nullptr&&touchAttempts==1);
  tryTouch(2000);assert(touch&&touchAttempts==2&&touchRecoveries==1);
  lv_indev_data_t data;clockMs=2010;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_PR&&data.point.x==70);
  readResult=ESP_ERR_NOT_FINISHED;clockMs=2100;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_PR);
  readResult=-1;clockMs=2200;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_PR);
  calls.clear();clockMs=2320;readTouch(nullptr,&data);
  assert(data.state==LV_INDEV_STATE_REL);
  assert((calls==std::vector<std::string>{"cancel-gesture","cancel-pointer","ui-up"}));
  readResult=ESP_OK;clockMs=2330;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_REL);
  physicalCount=0;clockMs=2340;readTouch(nullptr,&data);
  physicalCount=1;clockMs=2350;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_PR);
  mosaicoResetPointer();clockMs=2360;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_REL);
  physicalCount=0;readTouch(nullptr,&data);physicalCount=1;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_PR);
  getResult=-1;clockMs=3000;readTouch(nullptr,&data);clockMs=3120;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_REL);
  calls.clear();tryTouch(3999);assert(calls.empty());tryTouch(4000);assert(calls==std::vector<std::string>{"recover"});
  getResult=ESP_OK;physicalCount=0;readTouch(nullptr,&data);physicalCount=1;physical.x=65535;
  clockMs=4100;readTouch(nullptr,&data);clockMs=4220;readTouch(nullptr,&data);assert(data.state==LV_INDEV_STATE_REL);

  clockMs=5000;boardSensorsBegin();
  assert(!rtcAvailable&&batteryReady&&imuReady&&magReady[0]&&!magReady[1]);
  assert(batteryInits==1&&imuInits==1&&magInits[0]==1&&magInits[1]==1);
  clockMs=14999;boardSensorsBegin();assert(magInits[1]==1);
  secondMagPresent=true;clockMs=15000;boardSensorsBegin();
  assert(magReady[1]&&magInits[1]==2&&batteryInits==1&&imuInits==1&&magInits[0]==1);

  calls.clear();stopwatch.running=true;assert(!mosaicoPowerOff()&&calls.empty());stopwatch.running=false;
  for(unsigned bit=1;bit<=64;bit<<=1){busy=bit;assert(!mosaicoPowerOff()&&calls.empty());}busy=0;
  voiceOk=false;assert(!mosaicoPowerOff());assert(calls==std::vector<std::string>{"voice-close"});voiceOk=true;
  calls.clear();closeOk=false;assert(!mosaicoPowerOff());assert((calls==std::vector<std::string>{"voice-close","storage-close"}));closeOk=true;
  calls.clear();syncResult=-1;assert(!mosaicoPowerOff()&&loggingEnabled&&radioEnabled);assert(calls.back()=="nand-sync");syncResult=0;
  assert(!eventFile&&!pcapFile&&closes==2&&flushes==2);
  append("after failed sync");
  assert(eventFile&&logPaths.back()=="/dragon/session-test/events-0.csv"&&logLines.back()=="after failed sync");
  calls.clear();assert(!mosaicoPowerOff()&&loggingEnabled&&radioEnabled&&motorUntil==0);
  assert((calls==std::vector<std::string>{"voice-close","storage-close","nand-sync","audio-stop","audio-mute","motor-stop","radio-off","shutdown-low","wait-power","shutdown-release","nand-wake","radio-on","audio-on"}));
  assert(!eventFile);append("after USB fallback");
  assert(eventFile&&logPaths.back()=="/dragon/session-test/events-1.csv"&&logLines.back()=="after USB fallback"&&storageDrops==0);
  calls.clear();shutdownResult=-1;assert(!mosaicoPowerOff());assert(std::find(calls.begin(),calls.end(),"wait-power")==calls.end());shutdownResult=0;
  storageWakeResult=-1;assert(!mosaicoPowerOff()&&!loggingEnabled);storageWakeResult=0;
  auto writes=logLines.size();append("must not write to sleeping storage");assert(logLines.size()==writes&&!eventFile);
  loggingEnabled=true;batteryCuts=true;calls.clear();
  try{mosaicoPowerOff();assert(false);}catch(const PowerCut&){}
  assert(calls.back()=="shutdown-low"&&!loggingEnabled&&!radioEnabled);
}
'''
with tempfile.TemporaryDirectory() as temporary:
    folder=Path(temporary)
    unit=folder/'mosaico.cpp';unit.write_text(test,encoding='utf-8')
    binary=folder/('mosaico.exe' if sys.platform=='win32' else 'mosaico')
    subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17',f'-I{root / "firmware/include"}',str(unit),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
print('PASS: production Mosaico touch recovery, cancellation/rearm, page boundaries, guarded power-off/USB fallback and event-log reopen.')
