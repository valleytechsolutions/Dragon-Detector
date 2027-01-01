#ifdef BOARD_CHAIN_CAPTAIN
#include "app.h"
#include "rotary_ui.h"
#include "chain_alerts.h"
#include <M5Unified.h>
#include <lvgl.h>
#include <time.h>
#include <atomic>

bool alertSound=true,alertVibration=false;
static lv_disp_draw_buf_t drawBuffer;
static lv_disp_drv_t displayDriver;
// OK, PREV and NEXT are read every 10 ms beside the UI, as on the StopWatch: a key
// pressed and released during a long UI or radio pass is kept, with its press time.
struct KeyEvent {int8_t steps;bool click,back;uint64_t at;};
static QueueHandle_t keyEvents=nullptr;
static bool inputTaskReady=false,held=false;
static uint64_t pressedAt=0;
// Presses lost to a full queue, as the StopWatch counts its inputDrops (chain status).
static std::atomic<uint32_t> inputDrops{0};
static void pollKeys(){
  M5.update();const uint64_t now=stopwatchNow();
  auto send=[](const KeyEvent& event){if(xQueueSend(keyEvents,&event,0)!=pdTRUE)++inputDrops;};
  if(M5.BtnA.wasPressed()){held=false;pressedAt=now;}
  if(M5.BtnA.wasHold()){held=true;send({0,false,true,pressedAt});}
  if(M5.BtnA.wasReleased()&&!held)send({0,true,false,pressedAt});
  if(M5.BtnB.wasPressed())send({-1,false,false,now});
  if(M5.BtnC.wasPressed())send({1,false,false,now});
}
static void inputTask(void*){TickType_t wake=xTaskGetTickCount(),period=pdMS_TO_TICKS(10);for(;;){pollKeys();vTaskDelayUntil(&wake,period);if(xTaskGetTickCount()-wake>period)wake=xTaskGetTickCount();}}
uint32_t captainInputDrops(){return inputDrops.load();}

void boardBegin(){
  auto cfg=M5.config();cfg.internal_spk=true;cfg.internal_mic=false;cfg.internal_imu=false;
  // Validate the oscillator flag before importing UTC, as on the StopWatch.
  cfg.internal_rtc=false;cfg.external_rtc=false;
  cfg.fallback_board=m5::board_t::board_M5ChainCaptain;M5.begin(cfg);
  if(M5.getBoard()!=m5::board_t::board_M5ChainCaptain||M5.Display.width()!=240||M5.Display.height()!=240){
    Serial.printf("FATAL Chain Captain display board=%d size=%dx%d\n",int(M5.getBoard()),M5.Display.width(),M5.Display.height());
    while(true)delay(100);
  }
  M5.Display.setBrightness(128);M5.Display.fillScreen(TFT_BLACK);M5.BtnA.setHoldThresh(800);
  chainBegin();
  keyEvents=xQueueCreate(8,sizeof(KeyEvent));if(!keyEvents){Serial.println("FATAL input queue");abort();}
  inputTaskReady=xTaskCreatePinnedToCore(inputTask,"dd-input",4096,nullptr,2,nullptr,ARDUINO_RUNNING_CORE)==pdPASS;
  Serial.println("BOARD Chain Captain C160 display=240x240 keys=OK,PREV,NEXT chain_rx=17 chain_tx=18");
}
void set_brightness(uint8_t b){M5.Display.setBrightness(unsigned(b)*255/100);}
void scr_lvgl_init(){
  lv_init();auto* pixels=static_cast<lv_color_t*>(heap_caps_malloc(240*240*2,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT));
  if(!pixels){Serial.println("FATAL display buffer");abort();}
  lv_disp_draw_buf_init(&drawBuffer,pixels,nullptr,240*240);lv_disp_drv_init(&displayDriver);
  displayDriver.hor_res=240;displayDriver.ver_res=240;displayDriver.draw_buf=&drawBuffer;
  displayDriver.flush_cb=[](lv_disp_drv_t* d,const lv_area_t* a,lv_color_t* p){
    M5.Display.startWrite();M5.Display.pushImage(a->x1,a->y1,a->x2-a->x1+1,a->y2-a->y1+1,reinterpret_cast<const lgfx::swap565_t*>(p));
    M5.Display.endWrite();lv_disp_flush_ready(d);
  };
  lv_disp_drv_register(&displayDriver);rotaryUiBegin();
}
void boardLoop(){
  if(!inputTaskReady)pollKeys();
  // Once LVGL has read the last input: OK or hold alone, or every PREV and NEXT queued up
  // to the next OK or hold as one count. OK never lands before a move made ahead of it.
  KeyEvent key,next;
  if(!rotaryUiBusy()&&xQueueReceive(keyEvents,&key,0)==pdTRUE){
    int steps=key.steps;
    while(key.steps&&xQueuePeek(keyEvents,&next,0)==pdTRUE&&next.steps&&xQueueReceive(keyEvents,&next,0)==pdTRUE)steps+=next.steps;
    if(key.steps){if(steps)rotaryUiInput(steps,false,false);}
    else if(!(key.click&&uiCaptainStopwatch(key.at)))rotaryUiInput(0,key.click,key.back);
  }
  chainLoop();
}
int batteryPercent(){static uint32_t at=0;static int value=-1;if(!at||millis()-at>=5000){at=millis();value=M5.Power.getBatteryLevel();}return value;}
bool batteryCharging(){return M5.Power.isCharging();}
static bool rtcRead(uint8_t reg,uint8_t* data,size_t count){return M5.In_I2C.readRegister(0x32,reg,data,count,400000);}
static bool rtcWrite(uint8_t reg,const uint8_t* data,size_t count){return M5.In_I2C.writeRegister(0x32,reg,data,count,400000);}
void boardSensorsBegin(){uint8_t flags=0;rtcAvailable=rtcRead(0x1d,&flags,1);}
static int bcdDecode(uint8_t v){return (v&15)<=9&&(v>>4)<=9?(v>>4)*10+(v&15):-1;}
bool boardReadRtc(uint32_t& epoch){
  uint8_t state[2]{},b[7]{};
  if(!rtcAvailable||!rtcRead(0x1d,state,2)||(state[0]&2)||(state[1]&0xc0)||!rtcRead(0x10,b,7))return false;
  if(!b[3]||(b[3]&0x80)||(b[3]&(b[3]-1)))return false;
  dragon::Calendar date{2000+bcdDecode(b[6]),bcdDecode(b[5]&31),bcdDecode(b[4]&63),bcdDecode(b[2]&63),bcdDecode(b[1]&127),bcdDecode(b[0]&127)};
  epoch=dragon::dateEpoch(date);return epoch!=0;
}
bool boardWriteRtc(uint32_t epoch){
  if(!rtcAvailable||!dragon::validEpoch(epoch))return false;
  time_t value=epoch;struct tm t{};gmtime_r(&value,&t);
  auto bcd=[](int v){return uint8_t((v/10)*16+v%10);};uint8_t control=0;
  if(!rtcRead(0x1e,&control,1))return false;
  control=(control&~0x80)|0x40;if(!rtcWrite(0x1e,&control,1))return false;
  uint8_t b[]={bcd(t.tm_sec),bcd(t.tm_min),bcd(t.tm_hour),uint8_t(1u<<t.tm_wday),bcd(t.tm_mday),bcd(t.tm_mon+1),bcd(t.tm_year%100)};
  bool written=rtcWrite(0x10,b,7);uint8_t flags=0x3d;
  bool cleared=written&&rtcWrite(0x1d,&flags,1);control&=~0x40;bool restarted=rtcWrite(0x1e,&control,1);
  uint32_t readback=0;return written&&cleared&&restarted&&boardReadRtc(readback)&&readback>=epoch&&readback-epoch<=1;
}
void boardRtcDiagnostics(){
  uint8_t s[3]{};bool ok=rtcRead(0x1d,s,3);
  Serial.printf("CLOCK_DIAGNOSTICS chip=RX8130 io=%u flags=%02x control=%02x backup=%02x rail=3V3_L0\n",ok,s[0],s[1],s[2]);
}
#endif
