"""Check AMOLED variants, production touch setup and RTC code with fake I/O."""
from pathlib import Path
import argparse
import configparser
import csv
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / '.work' / 'amoled175-tests'
WORK.mkdir(parents=True, exist_ok=True)
parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
flags = ['-std=c++17', '-UNDEBUG', '-I' + str(ROOT / 'firmware/include')]

profiles = {
    'BOARD_AMOLED_175': (39, 40, 42, 1, 466, 6),
    'BOARD_AMOLED_175C': (1, 2, 16, 0, 466, 6),
    'BOARD_AMOLED_216': (39, 40, 42, 1, 480, 0),
}
def defines(board):
    return ['-D' + board] + (['-DBOARD_AMOLED_175'] if board == 'BOARD_AMOLED_216' else [])

for board, expected in profiles.items():
    source = WORK / (board + '.cpp')
    lcd, touch, mclk, sd, resolution, gap = expected
    source.write_text(f'''#include "board_pins.h"
static_assert(SCREEN_RES == {resolution} && SCREEN_WIDTH == {resolution} && SCREEN_HEIGHT == {resolution});
static_assert(LCD_COL_OFFSET == {gap});
static_assert(LCD_RESET == {lcd} && TP_RESET == {touch});
static_assert(AUDIO_I2S_MCK_IO == {mclk} && BOARD_HAS_SD == {sd});
static_assert(IIC_SDA == 15 && IIC_SCL == 14 && TP_INT == 11);
static_assert(LCD_SDIO0 == 4 && LCD_SDIO1 == 5 && LCD_SDIO2 == 6 && LCD_SDIO3 == 7);
static_assert(LCD_SCLK == 38 && LCD_CS == 12 && TP_I2C_ADDR == 0x5a);
#ifdef BOARD_AMOLED_175
static_assert(BOARD_HAS_GPS == 1 && BOARD_GPS_UART == 1);
static_assert(SD_MMC_CMD_PIN == 1 && SD_MMC_CLK_PIN == 2 && SD_MMC_D0_PIN == 3);
static_assert(LCD_RESET != SD_MMC_CMD_PIN && TP_RESET != SD_MMC_CLK_PIN);
#endif
''', encoding='utf-8')
    subprocess.run(compiler + flags + defines(board) + ['-c', str(source), '-o', str(WORK / (board + '.o'))], check=True)

config = configparser.ConfigParser(interpolation=None)
config.read(ROOT / 'platformio.ini')
env = config['env:waveshare_175']
assert env['board_upload.flash_size'] == '16MB'
assert '-DBOARD_AMOLED_175 ' in env['build_flags'] and 'BOARD_AMOLED_175C' not in env['build_flags']
square = config['env:waveshare_216']
assert square['extends'] == 'env:waveshare_175'
assert square['build_flags'] == '${env:waveshare_175.build_flags} -DBOARD_AMOLED_216'
end = 0
rows = {}
for row in csv.reader((ROOT / env['board_build.partitions']).read_text().splitlines()):
    if not row or row[0].startswith('#'):
        continue
    offset, size = int(row[3], 0), int(row[4], 0)
    assert offset >= end and offset + size <= 0x1000000
    end = offset + size
    rows[row[0]] = (offset, size)
assert rows == {'nvs': (0x9000, 0x5000), 'otadata': (0xe000, 0x2000),
                'app0': (0x10000, 0x400000), 'app1': (0x410000, 0x400000),
                'spiffs': (0x810000, 0x7f0000)}

# Compile the actual board functions so the test cannot drift into a second RTC implementation.
driver = (ROOT / 'firmware/src/board_amoled175c.cpp').read_text(encoding='utf-8')
# Execute the real touch setup with a fake controller for each board. This
# catches accidental mirroring changes to existing panels as well as the 2.16.
setup_start = driver.index('#ifndef BOARD_WAVESHARE_206\n  touch.setPins(')
setup = driver[setup_start:driver.index('  auto* buffer=', setup_start)]
touch_source = r'''
#include "board_pins.h"
#include <cassert>
int Wire=0;
bool touchReady=false,interruptAttached=false;
constexpr int INPUT_PULLUP=1,FALLING=2;
void onTouch(){}
int digitalPinToInterrupt(int pin){assert(pin==TP_INT);return pin;}
void pinMode(int pin,int mode){assert(pin==TP_INT&&mode==INPUT_PULLUP);}
void attachInterrupt(int pin,void(*)(),int edge){assert(pin==TP_INT&&edge==FALLING);interruptAttached=true;}
struct {template<class... T>void printf(const char*,T...){}void println(const char*){}} Serial;
struct FakeTouch {
  bool present=true,mirrorX=false,mirrorY=false;int width=0,height=0;
  void setPins(int reset,int irq){assert(reset==TP_RESET&&irq==TP_INT);}
  bool begin(int&,int address,int sda,int scl){assert(address==TP_I2C_ADDR&&sda==15&&scl==14);return present;}
  void setMaxCoordinates(int w,int h){width=w;height=h;}
  void setMirrorXY(bool x,bool y){mirrorX=x;mirrorY=y;}
  const char* getModelName(){return "mock";}
} touch;
void configureTouch(){
''' + setup + r'''
}
int main(){
  configureTouch();assert(touchReady&&interruptAttached);
  assert(touch.width==SCREEN_WIDTH&&touch.height==SCREEN_HEIGHT);
#ifdef BOARD_AMOLED_216
  assert(!touch.mirrorX&&!touch.mirrorY);
#else
  assert(touch.mirrorX&&touch.mirrorY);
#endif
  touch={};touch.present=false;interruptAttached=false;
  configureTouch();assert(!touchReady&&!interruptAttached&&!touch.width&&!touch.height);
}
'''
for board in profiles:
    path = WORK / (board + '_touch.cpp')
    path.write_text(touch_source, encoding='utf-8')
    exe = path.with_suffix('.exe' if sys.platform == 'win32' else '')
    subprocess.run(compiler + flags + defines(board) + [str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)

rtc = driver[driver.index('static bool rtcRead('):]
source = r'''
#include "wearable.h"
#include <cassert>
#include <cstring>
#include <ctime>
#include <vector>
#ifdef _WIN32
static tm* gmtime_r(const time_t* value, tm* result){*result=*gmtime(value);return result;}
#endif
struct {template<class... T> void printf(const char*,T...) {}} Serial;
bool rtcAvailable=false;
void delay(unsigned){}
struct FakeWire {
  uint8_t registers[256]{};bool present=true,shortRead=false;
  int failWriteRegister=-1;uint8_t cursor=0;std::vector<uint8_t> tx;
  void beginTransmission(uint8_t address){assert(address==0x51);tx.clear();}
  size_t write(uint8_t value){tx.push_back(value);return 1;}
  size_t write(const uint8_t* data,size_t count){tx.insert(tx.end(),data,data+count);return count;}
  uint8_t endTransmission(bool=true){
    if(!present)return 2;
    if(!tx.empty()){
      cursor=tx[0];
      if(tx.size()>1){if(cursor==failWriteRegister)return 3;memcpy(registers+cursor,tx.data()+1,tx.size()-1);}
    }
    return 0;
  }
  size_t requestFrom(uint8_t address,uint8_t count){assert(address==0x51);return !present?0:shortRead?count-1:count;}
  uint8_t read(){return registers[cursor++];}
} Wire;
''' + rtc + r'''
int main(){
  uint32_t result=0;
  Wire.present=false;boardSensorsBegin();assert(!rtcAvailable);
  assert(!boardReadRtc(result)&&!boardWriteRtc(1792380000));
  Wire.present=true;boardSensorsBegin();assert(rtcAvailable);
  for(const auto& date:{dragon::Calendar{2026,10,19,23,59,59},dragon::Calendar{2028,2,29,0,0,0},dragon::Calendar{2099,12,31,23,59,59}}){
    auto epoch=dragon::dateEpoch(date);assert(boardWriteRtc(epoch));assert(boardReadRtc(result)&&result==epoch);
    assert((Wire.registers[0]&0x22)==0);
  }
  auto epoch=dragon::dateEpoch({2028,2,29,12,34,56});Wire.registers[0]=5;assert(boardWriteRtc(epoch));assert(Wire.registers[0]==5);
  Wire.registers[4]|=0x80;assert(!boardReadRtc(result)); // oscillator-stop flag
  assert(boardWriteRtc(epoch));Wire.registers[0]|=0x20;assert(!boardReadRtc(result));
  assert(boardWriteRtc(epoch));Wire.registers[0]|=2;assert(!boardReadRtc(result));
  assert(boardWriteRtc(epoch));Wire.registers[0]|=0x80;assert(!boardReadRtc(result));
  assert(boardWriteRtc(epoch));assert(!(Wire.registers[0]&0xa2));
  assert(!boardWriteRtc(0)&&!boardWriteRtc(4102444800u));
  assert(boardWriteRtc(epoch));Wire.registers[5]=0x6a;assert(!boardReadRtc(result));
  assert(boardWriteRtc(epoch));Wire.registers[10]=0x27;assert(!boardReadRtc(result)); // Feb 29 in a non-leap year
  assert(boardWriteRtc(epoch));Wire.shortRead=true;assert(!boardReadRtc(result)&&!boardWriteRtc(epoch));Wire.shortRead=false;
  Wire.failWriteRegister=4;assert(!boardWriteRtc(epoch));assert(!(Wire.registers[0]&0x20)); // restart even after failed date write
  Wire.failWriteRegister=0;assert(!boardWriteRtc(epoch));
  Wire.failWriteRegister=-1;assert(boardWriteRtc(epoch));
  Wire.present=false;assert(!boardReadRtc(result)&&!boardWriteRtc(epoch));
}
'''
path = WORK / 'rtc.cpp'
path.write_text(source, encoding='utf-8')
exe = WORK / ('rtc.exe' if sys.platform == 'win32' else 'rtc')
subprocess.run(compiler + flags + [str(path), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
# Run the production touch adapters with a fake controller. LVGL reads touch
# once per UI pass; the controller is also read while display transfers are in
# flight, and what happened between two LVGL reads must still reach LVGL, in
# order. The LILYGO 1.75 has the same CST9217 adapter in its own file.
start = driver.index('static dragon::TouchLatch touchLatch;')
adapter = driver[start:driver.index('#endif\n', driver.index('static void touchRead(', driver.index('#else', start))) + len('#endif\n')]
assert 'disp_drv.wait_cb=flushWait;' in driver
lilygo = (ROOT / 'firmware/src/board_lilygo_175.cpp').read_text(encoding='utf-8')
start = lilygo.index('static dragon::TouchLatch touchLatch;')
lilygo_adapter = lilygo[start:lilygo.index('\n}\n', lilygo.index('static void touchRead(', start)) + 3]
assert 'disp_drv.wait_cb=flushWait;' in lilygo
touch_test = r"""
#include "touch_latch.h"
#include "waveshare_206_touch.h"
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>
constexpr int SCREEN_RES=466,TP_I2C_ADDR=0x38,ESP_OK=0;
#define constrain(v,lo,hi) ((v)<(lo)?(lo):(v)>(hi)?(hi):(v))
struct lv_indev_drv_t {};struct lv_disp_drv_t {};
enum {LV_INDEV_STATE_RELEASED,LV_INDEV_STATE_PRESSED};
struct lv_indev_data_t {struct {int16_t x,y;} point;int state;bool continue_reading;};
uint32_t nowMs=1000;uint32_t millis(){return nowMs;}uint32_t micros(){return nowMs*1000;}
struct {template<class... T>void printf(const char*,T...){}} Serial;
volatile bool touchIrq=false;bool touchReady=true;
uint32_t touchReads=0,touchDowns=0,touchUps=0,touchTimeouts=0,touchMaxReadUs=0;
struct Touch {bool down;int x,y;};std::deque<Touch> reports;   // one per controller interrupt
struct {int getPoint(int16_t* x,int16_t* y,int){assert(!reports.empty());Touch t=reports.front();reports.pop_front();if(!t.down)return 0;x[0]=t.x;y[0]=t.y;return 1;}} touch;
// LILYGO: the touch read shares a mutex with the RTC; its adapter keeps no counters.
constexpr int pdTRUE=1;constexpr unsigned pdMS_TO_TICKS(unsigned ms){return ms;}int mutexObject;int* i2cMutex=&mutexObject;bool held=false;
int xSemaphoreTake(int* m,unsigned){assert(m==i2cMutex&&!held);held=true;return pdTRUE;}void xSemaphoreGive(int* m){assert(m==i2cMutex&&held);held=false;}
#ifdef BOARD_LILYGO_175
#define COUNTED(x) true
#else
#define COUNTED(x) (x)
#endif
std::deque<std::vector<uint8_t>> packets;bool busOk=true;unsigned busReads=0;   // FT3168 polls
int i2cWriteReadNonStop(int,int address,const uint8_t* reg,size_t,uint8_t* data,size_t size,int,size_t* count){
  assert(address==TP_I2C_ADDR&&*reg==2&&size==5);++busReads;if(!busOk){*count=0;return -1;}
  std::vector<uint8_t> p=packets.empty()?std::vector<uint8_t>{0,0,0,0,0}:packets.front();if(packets.size()>1)packets.pop_front();
  memcpy(data,p.data(),5);*count=5;return ESP_OK;
}
struct Seen {bool pressed;int x,y;};std::vector<Seen> ui;
bool uiTouch(bool pressed,int x,int y){ui.push_back({pressed,x,y});return true;}
""" + adapter + r"""
struct Read {bool pressed,more;int x,y;};
// One LVGL read, repeated while the driver asks for more, like lv_indev_read_timer_cb.
std::vector<Read> lvglRead(){std::vector<Read> out;lv_indev_drv_t drv;lv_indev_data_t d;
  do{d={};touchRead(&drv,&d);out.push_back({d.state==LV_INDEV_STATE_PRESSED,d.continue_reading,d.point.x,d.point.y});}while(d.continue_reading);return out;}
void irq(bool down,int x=0,int y=0){reports.push_back({down,x,y});touchIrq=true;}
lv_disp_drv_t disp;
int main(){
#ifdef BOARD_WAVESHARE_206
  auto poll=[](std::vector<uint8_t> p){packets={p};nowMs+=10;flushWait(&disp);};
  const std::vector<uint8_t> up{0,0,0,0,0},at{1,0x80|0,100,0,200};
  // A tap that starts and ends while the radar is drawn: press, then release.
  assert(lvglRead().size()==1);poll(at);poll(at);poll(up);
  auto r=lvglRead();assert(r.size()==2&&r[0].pressed&&r[0].more&&r[0].x==100&&r[0].y==200&&!r[1].pressed&&!r[1].more);
  // Flush waits poll at most every 10 ms.
  unsigned before=busReads;flushWait(&disp);flushWait(&disp);assert(busReads==before);
  // A held finger stays pressed; a bus that stopped answering is left to LVGL's reads.
  poll(at);r=lvglRead();assert(r.size()==1&&r[0].pressed);
  // A missed read keeps an active drag (Ft3168Contact); 90 ms of failed reads release it.
  busOk=false;nowMs+=10;r=lvglRead();assert(r.size()==1&&r[0].pressed&&touchTimeouts==1);
  before=busReads;poll(at);assert(busReads==before);
  nowMs+=80;r=lvglRead();assert(r.size()==1&&!r[0].pressed&&!r[0].more&&touchTimeouts==2);
  busOk=true;nowMs+=10;r=lvglRead();assert(r.size()==1&&r[0].pressed);
  // LVGL holds that press; before its next read the finger lifts and taps
  // elsewhere. LVGL gets the release where it held first, then the new tap.
  const std::vector<uint8_t> other{1,0x80|1,0x2c,0,50};
  poll(up);poll(other);poll(up);r=lvglRead();
  assert(r.size()==3&&!r[0].pressed&&r[0].x==100&&r[0].y==200&&r[1].pressed&&r[1].x==300&&r[1].y==50&&!r[2].pressed&&!r[2].more);
#else
  // A tap that starts and ends while the radar is drawn: both reports are read
  // during display transfers, and LVGL gets the press and then the release.
  assert(lvglRead().size()==1&&ui.back().pressed==false);
  irq(true,100,200);flushWait(&disp);nowMs+=20;irq(false);flushWait(&disp);
  auto r=lvglRead();assert(r.size()==2&&r[0].pressed&&r[0].more&&r[0].x==100&&r[0].y==200&&!r[1].pressed&&!r[1].more);
  assert(ui.size()==3&&ui[1].pressed&&!ui[2].pressed&&COUNTED(touchDowns==1&&touchUps==1));
  // Without an interrupt the controller is not read.
  unsigned reads=touchReads;flushWait(&disp);lvglRead();assert(touchReads==reads&&reports.empty());
  // A held finger stays pressed between reports, and a lost release times out.
  irq(true,120,220);flushWait(&disp);r=lvglRead();assert(r.size()==1&&r[0].pressed&&!r[0].more);
  nowMs+=150;r=lvglRead();assert(r[0].pressed);nowMs+=60;r=lvglRead();assert(r.size()==1&&!r[0].pressed&&COUNTED(touchTimeouts==1));
  // A press LVGL already has ends normally.
  irq(true,130,230);r=lvglRead();assert(r[0].pressed);irq(false);flushWait(&disp);r=lvglRead();assert(r.size()==1&&!r[0].pressed);
  // A drag made between two reads reaches LVGL with its movement: a press at
  // the start, the point where it lifted, then the release. LVGL's scroll and
  // gesture handling judge it as they would a slower drag.
  irq(true,100,200);flushWait(&disp);irq(true,140,200);flushWait(&disp);irq(false);flushWait(&disp);
  r=lvglRead();assert(r.size()==3&&r[0].pressed&&r[0].x==100&&r[1].pressed&&r[1].x==140&&!r[2].pressed&&r[2].x==140&&!r[2].more);
  // A press that starts just after a tap was passed on waits for the tap's release.
  irq(true,100,200);flushWait(&disp);irq(false);flushWait(&disp);
  {lv_indev_drv_t drv;lv_indev_data_t d{};touchRead(&drv,&d);assert(d.state==LV_INDEV_STATE_PRESSED&&d.continue_reading);
   irq(true,300,310);d={};touchRead(&drv,&d);assert(d.state==LV_INDEV_STATE_RELEASED&&d.continue_reading);
   d={};touchRead(&drv,&d);assert(d.state==LV_INDEV_STATE_PRESSED&&!d.continue_reading&&d.point.x==300);}
  irq(false);r=lvglRead();assert(r.size()==1&&!r[0].pressed);
  // LVGL holds a press; before its next read the finger lifts and taps
  // elsewhere. LVGL gets the release where it held first, then the new tap.
  irq(true,50,60);r=lvglRead();assert(r.size()==1&&r[0].pressed&&r[0].x==50);
  irq(false);flushWait(&disp);irq(true,300,300);flushWait(&disp);irq(false);flushWait(&disp);
  r=lvglRead();assert(r.size()==3&&!r[0].pressed&&r[0].x==50&&r[0].y==60&&r[1].pressed&&r[1].x==300&&!r[2].pressed&&!r[2].more);
  // Two quick taps far apart between two reads both arrive, in order.
  irq(true,100,100);flushWait(&disp);irq(false);flushWait(&disp);irq(true,200,100);flushWait(&disp);irq(false);flushWait(&disp);
  r=lvglRead();assert(r.size()==4&&r[0].pressed&&r[0].x==100&&!r[1].pressed&&r[2].pressed&&r[2].x==200&&!r[3].pressed&&!r[3].more);
  // More than the queue holds: later steps are dropped, and LVGL then gets the
  // current contact, here a finger held at (400,400), and its release.
  for(int i=0;i<6;++i){irq(true,10*i,10);flushWait(&disp);irq(false);flushWait(&disp);}
  irq(true,400,400);flushWait(&disp);r=lvglRead();
  assert(r.size()==9&&r[6].pressed&&r[6].x==30&&!r[7].pressed&&r[7].more&&r[8].pressed&&r[8].x==400&&!r[8].more);
  irq(false);r=lvglRead();assert(r.size()==1&&!r[0].pressed&&r[0].x==400);
  // Coordinates are clamped to the panel.
  irq(true,900,-5);flushWait(&disp);r=lvglRead();assert(r[0].pressed&&r[0].x==SCREEN_RES-1&&r[0].y==0);
#endif
}
"""
for board in list(profiles) + ['BOARD_WAVESHARE_206', 'BOARD_LILYGO_175']:
    path = WORK / (board + '_tap.cpp')
    path.write_text(touch_test.replace(adapter, lilygo_adapter) if board == 'BOARD_LILYGO_175' else touch_test, encoding='utf-8')
    exe = path.with_suffix('.exe' if sys.platform == 'win32' else '.bin')
    subprocess.run(compiler + flags + ['-D' + board] + [str(path), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS AMOLED 1.75C/1.75/2.16 pins, geometry, production touch mirroring/absence, 16 MB partitions, RTC UTC round trips and I2C/oscillator failures, taps, drags and lifts between UI passes on the 1.75C/1.75/2.16/2.06 and LILYGO 1.75')
