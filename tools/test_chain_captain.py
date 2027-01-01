"""Host checks for Captain alerts, the production LVGL button navigation and the key path from press to UI."""
import subprocess
import sys
from pathlib import Path

root=Path(__file__).resolve().parents[1]
work=root/'.work/chain-tests';work.mkdir(parents=True,exist_ok=True)
zig=[sys.executable,'-m','ziglang']
subprocess.run(zig+['c++','-std=c++17','-UNDEBUG','-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),str(root/'tests/chain_alert_policy_test.cpp'),'-o',str(work/'policy.exe')],check=True)
subprocess.run([str(work/'policy.exe')],check=True)
native=root/'.work/node-render/native'
if not (native/'liblvgl.a').exists():
    subprocess.run([sys.executable,str(root/'tools/render_node_screen.py')],check=True)
# OK, PREV and NEXT are polled every 10 ms in their own task, as on the StopWatch, and
# reach the UI once LVGL has read the last: OK or hold alone, PREV and NEXT queued up to
# the next OK or hold as one count. OK on the stopwatch keys is timed from its press,
# not from LVGL's later click.
board=(root/'firmware/src/board_chain_captain.cpp').read_text(encoding='utf-8')
for marker in ['xTaskCreatePinnedToCore(inputTask,','period=pdMS_TO_TICKS(10)','if(M5.BtnA.wasPressed()){held=false;pressedAt=now;}',
               'if(M5.BtnA.wasReleased()&&!held)send({0,true,false,pressedAt});',
               'if(!rotaryUiBusy()&&xQueueReceive(keyEvents,&key,0)==pdTRUE){',
               'while(key.steps&&xQueuePeek(keyEvents,&next,0)==pdTRUE&&next.steps&&xQueueReceive(keyEvents,&next,0)==pdTRUE)steps+=next.steps;',
               'else if(!(key.click&&uiCaptainStopwatch(key.at)))rotaryUiInput(0,key.click,key.back);']:
    assert marker in board, marker
assert 'M5.update()' not in board[board.index('void boardLoop()'):], 'boardLoop must not poll the keys itself'
ui=(root/'firmware/src/ui.cpp').read_text(encoding='utf-8')
captain=ui[ui.index('bool uiCaptainStopwatch(uint64_t at){'):]
captain=captain[:captain.index('\n}\n')]
for marker in ['stopwatch.lap(at)','uiStopwatchKey(id==131,at)','outputBrightness==0','resetBox||clockPrompt||notice','lastInputAction=id']:
    assert marker in captain, marker
production=(root/'firmware/src/rotary_ui.cpp').read_text(encoding='utf-8').replace('#include "app.h"','#include "test_app.h"')
(work/'rotary_ui.cpp').write_text(production,encoding='utf-8')
(work/'test_app.h').write_text('''#pragma once
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <lvgl.h>
uint32_t now=0;
uint32_t millis(){return now;}
void uiKey(bool);
''',encoding='utf-8')
(work/'navigation.cpp').write_text(r'''
#define BOARD_CHAIN_CAPTAIN
#include <cassert>
#include "rotary_ui.cpp"
lv_obj_t* scope=nullptr;
bool node=false,wake=false,clockFace=false;
int clicked=0,backs=0,nodeClicks=0,nodeHolds=0,clockSteps=0;
const dragon::UiPalette& uiColors(){static dragon::UiPalette p{};return p;}
lv_obj_t* uiRotaryScope(){return scope;}
bool uiRotaryWake(){bool v=wake;wake=false;return v;}
bool uiRotaryNode(bool click,bool back){if(!node)return false;nodeClicks+=click;nodeHolds+=back;return true;}
bool uiCaptainInput(int steps,bool click,bool back){if(back){++backs;return true;}if(clockFace){clockSteps+=steps;return true;}return false;}
void uiKey(bool){++backs;}
void frame(int ms=200){now+=ms;lv_tick_inc(ms);rotaryUiLoop();lv_timer_handler();}
void click(){rotaryUiInput(0,true,false);assert(rotaryUiBusy());frame();assert(rotaryUiBusy());frame();assert(!rotaryUiBusy());}
lv_obj_t* button(int y){auto* b=lv_btn_create(scope);lv_obj_set_pos(b,10,y);lv_obj_set_size(b,190,35);lv_obj_add_event_cb(b,[](lv_event_t*){++clicked;},LV_EVENT_CLICKED,nullptr);return b;}
int main(){
 lv_init();static lv_color_t pixels[240*32];static lv_disp_draw_buf_t buf;
 lv_disp_draw_buf_init(&buf,pixels,nullptr,240*32);lv_disp_drv_t driver;lv_disp_drv_init(&driver);
 driver.hor_res=driver.ver_res=240;driver.draw_buf=&buf;driver.flush_cb=[](lv_disp_drv_t* d,const lv_area_t*,lv_color_t*){lv_disp_flush_ready(d);};lv_disp_drv_register(&driver);
 scope=lv_scr_act();auto* a=button(0);auto* b=button(50);auto* c=button(300);rotaryUiBegin();frame();
 auto* g=static_cast<lv_group_t*>(lv_obj_get_group(a));assert(g&&lv_group_get_focused(g)==a);
 // A key stays busy until LVGL has read it, so the board holds the next key back.
 rotaryUiInput(1,false,false);assert(rotaryUiBusy());frame();assert(lv_group_get_focused(g)==b&&!rotaryUiBusy());
 rotaryUiInput(1,false,false);frame();assert(lv_group_get_focused(g)==c);
 frame();assert(lv_obj_get_scroll_y(scope)>0);
 rotaryUiInput(-1,false,false);frame();assert(lv_group_get_focused(g)==b);
 // Presses handed over together move one item each at the same read.
 rotaryUiInput(-2,false,false);frame();assert(lv_group_get_focused(g)==c&&!rotaryUiBusy());
 rotaryUiInput(2,false,false);frame();assert(lv_group_get_focused(g)==b);
 click();assert(clicked==1);frame();assert(clicked==1);
 rotaryUiInput(0,false,true);frame();assert(backs==1&&clicked==1);
 wake=true;rotaryUiInput(0,true,false);frame();frame();assert(clicked==1);
 auto* slider=lv_slider_create(scope);lv_obj_set_pos(slider,10,100);lv_obj_set_size(slider,180,20);lv_slider_set_range(slider,0,100);lv_slider_set_value(slider,50,LV_ANIM_OFF);frame();
 lv_group_focus_obj(slider);click();assert(lv_group_get_editing(g));
 rotaryUiInput(1,false,false);frame();assert(lv_slider_get_value(slider)>50);click();assert(!lv_group_get_editing(g));
 auto* roller=lv_roller_create(scope);lv_roller_set_options(roller,"Jan\nFeb\nMar",LV_ROLLER_MODE_NORMAL);frame();lv_group_focus_obj(roller);click();assert(lv_group_get_editing(g));rotaryUiInput(1,false,false);frame();assert(lv_roller_get_selected(roller)==1);click();assert(!lv_group_get_editing(g));
 auto* textarea=lv_textarea_create(scope);auto* keyboard=lv_keyboard_create(scope);lv_keyboard_set_textarea(keyboard,textarea);frame();assert(lv_obj_get_group(keyboard)==g);
 lv_group_focus_obj(keyboard);click();assert(lv_group_get_editing(g));
 for(int i=0;i<5;++i){rotaryUiInput(1,false,false);frame();}click();assert(strlen(lv_textarea_get_text(textarea))>0);
 auto* modal=lv_msgbox_create(nullptr,"Confirm","Keep data",nullptr,true);frame();assert(lv_group_get_obj_count(g)==1);lv_msgbox_close(modal);frame();
 node=true;rotaryUiInput(1,false,false);rotaryUiInput(0,true,false);rotaryUiInput(0,false,true);frame();assert(nodeClicks==1&&nodeHolds==1&&clicked==1);node=false;
 // A key's move never expires: it holds the next key back until LVGL reads it, however late.
 auto* focus=lv_group_get_focused(g);rotaryUiInput(1,false,false);now+=1000;assert(rotaryUiBusy());frame();assert(lv_group_get_focused(g)!=focus&&!rotaryUiBusy());
 clockFace=true;rotaryUiInput(1,false,false);rotaryUiInput(-1,false,false);frame();assert(clockSteps==0&&clicked==1);
 puts("PASS Captain PREV/NEXT/OK navigation, one click, hold, wake, busy until read, no expiry, scrolling, sliders, date rollers, keyboard focus, modal scope, clock and node interception");
}
''',encoding='utf-8')
includes=['-I'+str(p) for p in (work,native,root/'hardware/spotpear/lib/lvgl',root/'firmware/include')]
subprocess.run(zig+['c++','-std=c++17','-UNDEBUG','-DLV_CONF_INCLUDE_SIMPLE',*includes,str(work/'navigation.cpp'),str(native/'liblvgl.a'),'-o',str(work/'navigation.exe')],check=True)
subprocess.run([str(work/'navigation.exe')],check=True)

# The board's real key path: pollKeys() fills the 8-entry queue from the 10 ms task, and
# boardLoop() hands the UI the next OK or hold, or every PREV and NEXT queued before it,
# once LVGL has read the last. Run against
# the production board, rotary and LVGL code, with M5Unified and FreeRTOS replaced by
# host stand-ins and the 10 ms task by pollKeys() calls in simulated time.
board=board.replace('#include "app.h"','#include "test_board.h"',1)
for header in ['#include "chain_alerts.h"\n','#include <M5Unified.h>\n']:
    assert header in board, header
    board=board.replace(header,'',1)
(work/'board_chain_captain.cpp').write_text(board,encoding='utf-8')
(work/'test_board.h').write_text('''#pragma once
#include "test_app.h"
#include "wearable.h"
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <deque>
#include <initializer_list>
#include <vector>
using TickType_t=uint32_t;using BaseType_t=int;
#define pdMS_TO_TICKS(ms) (ms)
#define pdPASS 1
#define pdTRUE 1
#define pdFALSE 0
#define ARDUINO_RUNNING_CORE 1
#define MALLOC_CAP_SPIRAM 1
#define MALLOC_CAP_8BIT 2
#define TFT_BLACK 0
// A FreeRTOS queue: a send to a full queue fails at once, as xQueueSend(...,0) does.
struct HostQueue{size_t capacity,size;std::deque<std::vector<uint8_t>> items;};
using QueueHandle_t=HostQueue*;
inline QueueHandle_t xQueueCreate(size_t length,size_t size){return new HostQueue{length,size,{}};}
inline BaseType_t xQueueSend(QueueHandle_t q,const void* item,TickType_t){
  if(q->items.size()>=q->capacity)return pdFALSE;
  auto* bytes=static_cast<const uint8_t*>(item);q->items.emplace_back(bytes,bytes+q->size);return pdTRUE;
}
inline BaseType_t xQueuePeek(QueueHandle_t q,void* item,TickType_t){
  if(q->items.empty())return pdFALSE;
  memcpy(item,q->items.front().data(),q->size);return pdTRUE;
}
inline BaseType_t xQueueReceive(QueueHandle_t q,void* item,TickType_t){
  if(q->items.empty())return pdFALSE;
  memcpy(item,q->items.front().data(),q->size);q->items.pop_front();return pdTRUE;
}
inline TickType_t xTaskGetTickCount(){return now;}
inline void vTaskDelayUntil(TickType_t*,TickType_t){}
// The task is "started"; the test calls pollKeys() every 10 ms of simulated time in its place.
inline BaseType_t xTaskCreatePinnedToCore(void(*)(void*),const char*,uint32_t,void*,unsigned,void*,int){return pdPASS;}
inline void* heap_caps_malloc(size_t size,unsigned){return malloc(size);}
inline void delay(uint32_t){}
struct HostSerial{void println(const char*){}template<class... T>void printf(const char*,T...){}};
inline HostSerial Serial;
inline uint64_t stopwatchNow(){return uint64_t(now)*1000;}
bool rtcAvailable=false;
inline void chainBegin(){}
inline void chainLoop(){}
namespace m5{enum class board_t{board_unknown,board_M5ChainCaptain};}
namespace lgfx{struct swap565_t{uint16_t raw;};}
// Edges queued by the test show for one M5.update(), as M5Unified's wasPressed() etc. do.
struct HostButton{
  unsigned queued=0,edges=0; // 1 pressed, 2 released, 4 held
  void setHoldThresh(unsigned){}
  bool wasPressed()const{return edges&1;}
  bool wasReleased()const{return edges&2;}
  bool wasHold()const{return edges&4;}
};
struct HostM5{
  struct Config{bool internal_spk,internal_mic,internal_imu,internal_rtc,external_rtc;m5::board_t fallback_board;};
  struct{int width()const{return 240;}int height()const{return 240;}void setBrightness(unsigned){}void fillScreen(unsigned){}
    void startWrite(){}void endWrite(){}void pushImage(int,int,int,int,const lgfx::swap565_t*){}}Display;
  struct{int getBatteryLevel(){return 100;}bool isCharging(){return false;}}Power;
  struct{bool readRegister(uint8_t,uint8_t,uint8_t*,size_t,uint32_t){return false;}
    bool writeRegister(uint8_t,uint8_t,const uint8_t*,size_t,uint32_t){return false;}}In_I2C;
  HostButton BtnA,BtnB,BtnC;
  Config config(){return {};}
  void begin(const Config&){}
  m5::board_t getBoard(){return m5::board_t::board_M5ChainCaptain;}
  void update(){for(auto* b:{&BtnA,&BtnB,&BtnC}){b->edges=b->queued;b->queued=0;}}
};
inline HostM5 M5;
''',encoding='utf-8')
(work/'keys.cpp').write_text(r'''
#define BOARD_CHAIN_CAPTAIN
#include <cassert>
#include "rotary_ui.cpp"
#include "board_chain_captain.cpp"
static_assert(sizeof(lv_color_t)==2,"scr_lvgl_init allocates 2 bytes a pixel");
const dragon::UiPalette& uiColors(){static dragon::UiPalette p{};return p;}
lv_obj_t* uiRotaryScope(){return lv_scr_act();}
bool uiRotaryWake(){return false;}
bool uiRotaryNode(bool,bool){return false;}
bool uiCaptainInput(int,bool,bool){return false;}
bool uiCaptainStopwatch(uint64_t){return false;}
void uiKey(bool){}
constexpr int Items=16;
lv_obj_t* items[Items];
struct Move{uint32_t at;int index;};
std::vector<Move> moves;std::vector<int> clicks;uint32_t start=0;
struct Tap{uint32_t at;char key;}; // N(EXT), P(REV) or O(K), held 60 ms
// main.cpp's loop() every `pass` ms: boardLoop() first, then `ui` ms of radio and detector
// work, then uiLoop(), which on the Captain runs lv_timer_handler() and then rotaryUiLoop().
// The key task polls every 10 ms beside it. While the loop is stalled (until `resume`),
// no pass runs and only the key task does.
void run(const std::vector<Tap>& taps,uint32_t pass,uint32_t ui,uint32_t phase,uint32_t length,uint32_t resume=0){
  lv_group_focus_obj(items[0]);lv_timer_handler();moves.clear();clicks.clear();start=now;
  for(uint32_t t=0;t<length;++t,++now,lv_tick_inc(1)){
    for(const auto& tap:taps){
      auto& button=tap.key=='N'?M5.BtnC:tap.key=='P'?M5.BtnB:M5.BtnA;
      if(tap.at==t)button.queued|=1;
      if(tap.at+60==t)button.queued|=2;
    }
    if(t%10==0)pollKeys();
    if(t&&t<resume)continue;
    const uint32_t slot=(t+phase)%pass;
    if(slot==0)boardLoop();
    if(slot==ui){lv_timer_handler();rotaryUiLoop();}
  }
  assert(!rotaryUiBusy());
}
bool steps(int count){
  if(int(moves.size())!=count)return false;
  for(int i=0;i<count;++i)if(moves[i].index!=i+1)return false;
  return true;
}
int main(){
  boardBegin();scr_lvgl_init();
  for(int i=0;i<Items;++i){
    auto* b=items[i]=lv_btn_create(lv_scr_act());lv_obj_set_pos(b,10,i*40);lv_obj_set_size(b,190,32);
    lv_obj_add_event_cb(b,[](lv_event_t* e){moves.push_back({now-start,int(intptr_t(lv_event_get_user_data(e)))});},LV_EVENT_FOCUSED,(void*)intptr_t(i));
    lv_obj_add_event_cb(b,[](lv_event_t* e){clicks.push_back(int(intptr_t(lv_event_get_user_data(e))));},LV_EVENT_CLICKED,(void*)intptr_t(i));
  }
  rotaryUiLoop();auto* g=static_cast<lv_group_t*>(lv_obj_get_group(items[0]));assert(g&&lv_group_get_obj_count(g)==Items);
  int runs=0,failed=0;uint32_t latest=0;
  // Ten NEXT taps 100 ms apart: ten moves, one item each, and none long after the last tap,
  // also when a loop pass is slower than the taps (at most two passes after it).
  std::vector<Tap> ten;for(uint32_t i=0;i<10;++i)ten.push_back({i*100,'N'});
  for(uint32_t pass:{5u,10u,20u,33u,50u,75u,100u,120u,150u,170u,190u})for(uint32_t ui:{0u,pass/2,pass-1})for(uint32_t phase:{0u,4u,7u,pass/3}){
    run(ten,pass,ui,phase,900+2000);++runs;
    const uint32_t limit=std::max(250u,2*pass+30);
    if(steps(10))latest=std::max(latest,moves.back().at-900);
    if(!steps(10)||moves.back().at>900+limit){
      if(!failed++)printf("first failure: pass=%u ui=%u phase=%u moves=%zu last at %u ms (last tap 900 ms)\n",pass,ui,phase,moves.size(),moves.empty()?0:moves.back().at);
    }
  }
  printf("%s ten NEXT taps 100 ms apart: %d of %d loop timings wrong; last move at most %u ms after the last tap\n",failed?"FAIL":"PASS",failed,runs,latest);
  int tenFailed=failed;runs=failed=0;
  // NEXT, NEXT inside 180 ms, then OK, at loop passes of about 170 ms: OK lands two items down.
  for(uint32_t pass:{150u,170u,190u})for(uint32_t ui=0;ui<pass;ui+=10)for(uint32_t phase=0;phase<pass;phase+=10)
  for(uint32_t gap:{40u,100u,170u})for(uint32_t ok:{60u,90u,150u}){
    run({{0,'N'},{gap,'N'},{gap+ok,'O'}},pass,ui,phase,gap+ok+1500);++runs;
    if(!steps(2)||clicks.size()!=1||clicks[0]!=2){
      if(!failed++)printf("first failure: pass=%u ui=%u phase=%u gap=%u ok=%u moves=%zu clicked=%d\n",pass,ui,phase,gap,ok,moves.size(),clicks.empty()?-1:clicks[0]);
    }
  }
  printf("%s NEXT, NEXT, OK: %d of %d loop timings clicked the wrong item\n",failed?"FAIL":"PASS",failed,runs);
  int okFailed=failed;
  // A 1.5 s stall: seven NEXTs and an OK fill the 8-entry queue, the next four NEXTs are
  // counted as drops, and the kept keys apply in order once the loop resumes.
  const uint32_t before=captainInputDrops();
  std::vector<Tap> burst;for(uint32_t i=1;i<=12;++i)burst.push_back({i*100,i==8?'O':'N'});
  run(burst,20,10,0,3000,1500);
  const uint32_t drops=captainInputDrops()-before;
  const bool kept=steps(7)&&clicks.size()==1&&clicks[0]==7&&drops==4;
  printf("%s full queue: %u drops counted (4 expected), %zu moves, OK on item %d\n",kept?"PASS":"FAIL",drops,moves.size(),clicks.empty()?-1:clicks[0]);
  fflush(stdout);assert(!tenFailed&&!okFailed&&kept);
  puts("PASS Captain keys: each press moves once and promptly, also on slow loop passes, in order; OK lands where the moves reached; full-queue drops counted");
}
''',encoding='utf-8')
subprocess.run(zig+['c++','-std=c++17','-UNDEBUG','-DLV_CONF_INCLUDE_SIMPLE',*includes,str(work/'keys.cpp'),str(native/'liblvgl.a'),'-o',str(work/'keys.exe')],check=True)
subprocess.run([str(work/'keys.exe')],check=True)
