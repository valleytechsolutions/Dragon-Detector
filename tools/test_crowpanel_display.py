"""Run the actual CrowPanel 2.1 frame wait, touch sampling and redraw recovery.

A frame dropped after a frame-wait timeout must be drawn again. LVGL reads
touch once per UI pass, which renders the whole frame first, so a 10 ms task
samples the touch controller, and whatever happened between two LVGL reads
must still reach LVGL in order. The task and the loop share the I2C bus.
"""
from pathlib import Path
import argparse, subprocess, sys
root=Path(__file__).resolve().parents[1];work=root/'.work/crowpanel-display';work.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--cxx');args=p.parse_args()
compiler=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
board=(root/'firmware/src/board_crowpanel_21.cpp').read_text()
def function(signature):
 start=board.index(signature);opening=board.index('{',start);depth=1;i=opening+1
 while depth:
  depth+=(board[i]=='{')-(board[i]=='}');i+=1
 return board[start:i]
# The sampling task starts with LVGL, only for a controller that answered, and
# the bus is locked before Wire is first used.
assert 'if(touchReady)touchTaskReady=xTaskCreatePinnedToCore(touchTask,' in function('void scr_lvgl_init()')
begin=function('void boardBegin()');assert begin.index('busMutex=xSemaphoreCreateMutex()')<begin.index('Wire.begin(')
assert 'touchPoll();' in function('void touchTask(void*)')
source=r'''
#include "touch_latch.h"
#include "rotary_input.h"
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <deque>
#include <vector>
#define constrain(v,lo,hi) ((v)<(lo)?(lo):(v)>(hi)?(hi):(v))
constexpr unsigned pdMS_TO_TICKS(unsigned n){return n;}
constexpr int pdTRUE=1,CROW_EXPANDER_ADDR=0x21;
uint32_t nowMs=1000;uint32_t millis(){return nowMs;}
// Panel: each wait for the frame-finish semaphore takes 15 ms; a boundary arrives only when scripted.
int panelHandle=0;int* panel=&panelHandle;volatile uint32_t frameBoundaries=0;
uint32_t submittedAt=0,frameWaitTimeouts=0;bool framePending=false,redrawOwed=false;int boundaryAfter=-1;unsigned restarts=0;
void esp_lcd_rgb_panel_restart(int* p){assert(p==panel);++restarts;}
// The I2C bus mutex: held by the touch task or the loop; busBusy makes a take time out.
int frameSem=0,busSem=0;int* frameFinished=&frameSem;int* busMutex=&busSem;bool busHeld=false,busBusy=false;
int xSemaphoreTake(int* s,unsigned ticks){
 if(s==frameFinished){nowMs+=ticks;if(boundaryAfter>0&&!--boundaryAfter)frameBoundaries+=2;return pdTRUE;}
 assert(s==busMutex&&!busHeld);if(busBusy)return 0;busHeld=true;return pdTRUE;}
void xSemaphoreGive(int* s){assert(s==busMutex&&busHeld);busHeld=false;}
// CST826 contact reports, one per read; the last one repeats. ok=false: the read fails.
uint32_t touchPresses=0,touchSamples=0,clicks=0,holds=0,i2cErrors=0;
struct Contact {bool down;int x,y;bool ok=true;};std::deque<Contact> contacts;unsigned touchPolls=0;bool touchReady=true,touchTaskReady=true;
bool readTouchRegs(uint8_t reg,uint8_t* b,size_t n){assert(busHeld&&reg==2&&n==5);++touchPolls;Contact c=contacts.empty()?Contact{false,0,0}:contacts.front();if(contacts.size()>1)contacts.pop_front();
 if(!c.ok){++i2cErrors;return false;}b[0]=c.down;b[1]=uint8_t(c.x>>8);b[2]=uint8_t(c.x);b[3]=uint8_t(c.y>>8);b[4]=uint8_t(c.y);return true;}
dragon::TouchLatch touchLatch;
int lastX=0,lastY=0,position=0,detents=0,encoderMux=0,touchMux=0,critical=0;bool injected=false,injectedPress=false;int injectedX=0,injectedY=0;
#define portENTER_CRITICAL(x) (assert(!critical),critical=1)
#define portEXIT_CRITICAL(x) (assert(critical),critical=0)
struct lv_obj_t {};lv_obj_t screen;unsigned invalidations=0;lv_obj_t* lv_scr_act(){return &screen;}void lv_obj_invalidate(lv_obj_t* o){assert(o==&screen);++invalidations;}
struct lv_indev_drv_t {};enum {LV_INDEV_STATE_REL,LV_INDEV_STATE_PR};struct lv_indev_data_t {struct {int x,y;} point;int state;bool continue_reading;};
bool uiTouch(bool,int,int){return true;}
// PCF8574: P5 is the active-low ring press.
int expanderPins=0xff;unsigned expanderReads=0;
struct {size_t requestFrom(uint8_t a,size_t n){assert(busHeld&&a==CROW_EXPANDER_ADDR&&n==1);++expanderReads;return 1;}int read(){assert(busHeld);return expanderPins;}} Wire;
dragon::RotaryButton push;int uiSteps=0;bool uiClick=false;void rotaryUiInput(int s,bool c,bool){uiSteps+=s;uiClick|=c;}
'''+'\n'.join(function(s) for s in ['bool drawingBufferAvailable()','void touchPoll(){','void readTouch(lv_indev_drv_t*,lv_indev_data_t* data)','void boardLoop()'])+r'''
struct Read {bool down,more;int x,y;};
std::vector<Read> lvglRead(){std::vector<Read> out;lv_indev_drv_t drv;lv_indev_data_t d;
 do{d={};readTouch(&drv,&d);out.push_back({d.state==LV_INDEV_STATE_PR,d.continue_reading,d.point.x,d.point.y});}while(d.continue_reading);return out;}
// The touch task's passes while the loop renders a frame, 10 ms apart.
void task(std::vector<Contact> seen){for(auto c:seen){contacts={c};nowMs+=10;touchPoll();assert(!busHeld&&!critical);}}
int main(){
 // The panel delivers boundaries: the buffer is free and nothing is owed.
 framePending=true;submittedAt=frameBoundaries;boundaryAfter=2;assert(drawingBufferAvailable()&&!framePending&&!redrawOwed);
 // No boundary within 150 ms: the panel restarts, the frame is dropped and drawn again
 // from the next loop pass, outside rendering, once.
 framePending=true;submittedAt=frameBoundaries;boundaryAfter=-1;assert(!drawingBufferAvailable()&&restarts==1&&frameWaitTimeouts==1&&redrawOwed);
 boardLoop();assert(invalidations==1&&!redrawOwed&&!busHeld);nowMs+=10;boardLoop();assert(invalidations==1);
 // LVGL's read does not touch the bus while the task samples it.
 unsigned polls=touchPolls;assert(lvglRead().size()==1&&touchPolls==polls);
 // A quick tap made while a long pass renders reaches LVGL as a press where it
 // began, the point where it lifted, and a release.
 task({{true,120,340},{true,121,341},{false,0,0}});
 auto r=lvglRead();assert(r.size()==3&&r[0].down&&r[0].more&&r[0].x==120&&r[0].y==340&&r[1].down&&r[1].x==121&&r[1].y==341&&!r[2].down&&!r[2].more&&touchPresses==1);
 // LVGL holds a press; before its next read the finger lifts and taps
 // elsewhere. LVGL gets the release where it held first, then the new tap.
 task({{true,50,60}});r=lvglRead();assert(r.size()==1&&r[0].down&&r[0].x==50);
 task({{false,0,0},{true,300,310},{false,0,0}});r=lvglRead();
 assert(r.size()==3&&!r[0].down&&r[0].x==50&&r[0].y==60&&r[1].down&&r[1].x==300&&r[1].y==310&&!r[2].down&&!r[2].more&&touchPresses==3);
 // A held contact survives failed reads for less than 60 ms; then it ends.
 task({{true,200,200}});r=lvglRead();assert(r.size()==1&&r[0].down);
 const Contact failed{false,0,0,false};task({failed,failed,failed,failed,failed});r=lvglRead();assert(r.size()==1&&r[0].down&&r[0].x==200);
 task({failed});r=lvglRead();assert(r.size()==1&&!r[0].down&&i2cErrors==6);
 // While the loop holds the bus, the task skips that pass instead of waiting.
 busBusy=true;polls=touchPolls;contacts={{true,10,20}};nowMs+=10;touchPoll();assert(touchPolls==polls&&lvglRead()[0].down==false);busBusy=false;
 // The ring press is read under the bus lock too.
 nowMs+=10;expanderPins=0xff&~(1<<5);boardLoop();assert(!busHeld&&expanderReads==3);
 // Without the task, LVGL's own read samples the controller.
 touchTaskReady=false;contacts={{true,70,80}};r=lvglRead();assert(r.size()==1&&r[0].down&&r[0].x==70&&!busHeld);
 contacts={{false,0,0}};r=lvglRead();assert(r.size()==1&&!r[0].down);touchTaskReady=true;
 // An injected test touch bypasses the controller.
 injected=injectedPress=true;injectedX=7;injectedY=8;r=lvglRead();assert(r[0].down&&r[0].x==7&&r[0].y==8);
 injectedPress=false;r=lvglRead();assert(!r[0].down&&!injected);
 puts("PASS CrowPanel 2.1 frame-wait timeout redraw, 10 ms touch task taps, lifts and failed reads, shared I2C bus");
}
'''
cpp=work/'display.cpp';cpp.write_text(source);exe=work/'display.exe'
subprocess.run(compiler+['-std=c++17','-O1','-UNDEBUG','-I'+str(root/'firmware/include'),str(cpp),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
