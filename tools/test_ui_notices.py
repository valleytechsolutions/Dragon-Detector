"""Run the production notice queues, the Display brightness row, and the USB
commands and theme hooks that change page and rebuild it (firmware/src/ui.cpp,
clockTab from clock_settings.inc) with small stand-ins for LVGL, the radios and
the settings store. Install ziglang, or pass --cxx g++."""
from pathlib import Path
import argparse
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
work = root / '.work/ui-notice-tests'
work.mkdir(parents=True, exist_ok=True)
parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
ui = (root / 'firmware/src/ui.cpp').read_text(encoding='utf-8')
clock_settings = (root / 'firmware/src/clock_settings.inc').read_text(encoding='utf-8')


def block(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def lines(source, first, last=None):
    """Whole source lines from the one holding `first` to the one holding `last`."""
    start = source.rindex('\n', 0, source.index(first)) + 1
    return source[start:source.index('\n', source.index(last or first, start))] + '\n'


# Leaving the player or a P4 GATT session is build()'s job: it must still see the page being left.
assert 'if(page==Player&&pending!=Player)voicePlayStop();' in block(ui, 'static void build(){')
assert 'if(page==P4Gatt && pending!=P4Gatt)p4GattCancel();' in block(ui, 'static void build(){')
assert '#else\nstatic constexpr uint8_t DefaultRadarTheme=1;\n#endif' in ui
assert 'python tools/test_ui_notices.py --cxx g++' in (root / '.github/workflows/build.yml').read_text(encoding='utf-8')

source = r'''
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "notifications.h"
#include "personal_theme_format.h"
#include "wearable.h"
using dragon::Family;
inline size_t testStrlcpy(char* out,const char* in,size_t size){size_t n=strlen(in);if(size){memcpy(out,in,std::min(n,size-1));out[std::min(n,size-1)]=0;}return n;}
#define strlcpy testStrlcpy
struct String:std::string {using std::string::string;String(const std::string& s):std::string(s){}String substring(size_t n)const{return substr(n);}bool startsWith(const char* s)const{return rfind(s,0)==0;}};
struct {std::string last;void println(const char* s){last=s;}void printf(const char* f,...){char b[96];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);last=b;}} Serial;
static uint32_t now=1000,lastInteraction=0;uint32_t millis(){return now;}
// LVGL: only object lifetimes matter here; the notice's heading records what was shown.
struct lv_obj_t {};struct lv_font_t {};
static lv_obj_t topLayer;static int objects=0;
lv_obj_t* lv_layer_top(){return &topLayer;}
lv_obj_t* lv_obj_create(lv_obj_t*){++objects;return new lv_obj_t;}
void lv_obj_del(lv_obj_t* o){--objects;delete o;}
#define lv_obj_set_size(...)
#define lv_obj_set_pos(...)
#define lv_obj_set_height(...)
#define lv_obj_clear_flag(...)
#define lv_obj_set_style_bg_color(...)
#define lv_obj_set_style_border_color(...)
#define lv_obj_set_style_border_width(...)
#define lv_obj_set_style_radius(...)
#define lv_obj_set_style_pad_all(...)
#define lv_obj_set_style_text_align(...)
#define lv_label_set_long_mode(...)
static const lv_font_t f12{},f14{},f16{};static const lv_font_t *F12=&f12,*F14=&f14,*F16=&f16;
static std::vector<std::string> shown;
lv_obj_t* label(lv_obj_t*,const char* text,int,int,int=0,const lv_font_t* font=F14,uint32_t=0){if(font==F16)shown.push_back(text);return nullptr;}
lv_obj_t* button(lv_obj_t*,const char*,int,int,int,int,int){return nullptr;}
struct Colors {uint32_t accent=1,bg=2;};Colors uiColors(){return {};}
uint32_t color(uint32_t c){return c;}int S(int n){return n;}bool uiAscii(){return false;}
// Radio sessions and devices.
static bool node=false,usbDrive=false,upload=false,drive=false;
bool nodeBusy(){return node;}bool usbDriveOn(){return usbDrive;}bool wardriveUploadBusy(){return upload;}bool wardriveBusy(){return drive;}
void wardriveUploadCancel(){}void reconPage(const char*){}void reconEndWardrive(){}
static unsigned recipeStops=0,reconStops=0,bleLabStops=0,reconLeaves=0,badusbLeaves=0;
void recipeStop(){++recipeStops;}void reconStop(){++reconStops;}void bleLabStop(){++bleLabStops;}void reconLeave(){++reconLeaves;}void badusbLeave(){++badusbLeaves;}
dragon::DetectorSettings detector;
struct {struct {Family family=Family::Wifi;} match;} contacts[1];
int findContact(const dragon::DeviceKey&){return -1;}
constexpr unsigned RuleIgnore=1,RuleSnooze=2;unsigned deviceRules(const dragon::DeviceKey&){return 0;}
// Settings store.
static unsigned saved=0;struct {void putUChar(const char*,unsigned v){saved=v;}} settings;
static unsigned watchFace=0;bool watchFaceAllowed(unsigned n){return n<52;}
// Themes and the clock editor.
constexpr unsigned RadarThemeCount=3;static const char* radarThemeCommands[]={"dragon","green","gold"};bool radarThemeActive(unsigned){return true;}
static unsigned radarTheme=0;bool personalThemeReady(){return true;}
static constexpr uint8_t DefaultRadarTheme=1;   // ui.cpp outside the C5 and Chain Captain
void selectRadarTheme(unsigned i){radarTheme=i;if(i==dragon::PersonalThemeId)watchFace=dragon::PersonalWatchId;}
static bool clockDateTab=false;void clockLocal(dragon::Calendar&){}long wallTime(){return 1;}
struct {void begin(const dragon::Calendar&,bool){}} clockEditor;
'''
source += block(ui, 'enum Page {') + ';\n'
source += r'''
static Page page=Boot,pending=Boot,watchReturnPage=Menu;
static lv_obj_t *notice=nullptr,*clockPrompt=nullptr;
static int brightness=100,outputBrightness=-1;
'''
source += lines(ui, 'static dragon::DeviceKey noticeKey;', 'static dragon::NoticeQueue noticeQueue,systemQueue;')
source += lines(ui, 'static void dismissNotice(){')
source += lines(ui, 'static bool noticeDeferred(){')
source += lines(ui, 'static bool sameNotice(')
source += block(ui, 'void uiNotify(') + '\n'
source += 'void noticeLoop(){\n' + lines(ui, 'if(notice&&!noticeWatch&&millis()-noticeAt>=6000)dismissNotice();', 'noticeQueue.take(millis(),next)') + '}\n'
source += block(ui, 'static void go(Page p)') + '\n'
source += 'void tapRow(int id){switch(id){\n' + lines(ui, 'case 44:brightness=') + 'default:break;}}\n'
source += 'bool uiCommand(const String& cmd){\n' + lines(ui, 'if(cmd.startsWith("clock face "))') + lines(ui, 'if(cmd.startsWith("radar theme "))') + 'return false;}\n'
source += 'void uiShow(const String& name){\n' + lines(ui, 'if(name=="startup")') + '}\n'
source += lines(ui, 'void uiPersonalThemeChanged(){', 'void uiPersonalThemeRemoved(){')
source += lines(clock_settings, 'static bool onClockSettings(){') + block(clock_settings, 'static void clockTab(') + '\n'
source += r'''
static void open(Page p){page=pending=p;}
static void pass(unsigned ms=20){now+=ms;noticeLoop();}
static dragon::DeviceKey device(uint8_t n){dragon::DeviceKey k;k.mac[5]=n;return k;}
int main(){
 // L12: a system notice raised on a clock page waits there, however long, and shows on the next page that takes notices.
 open(Clock);uiNotify("RECORDING STOPPED","Card full",nullptr,false);
 assert(!notice&&shown.empty()&&systemQueue.count==1&&noticeQueue.count==0);
 for(int i=0;i<300;++i)pass(1000);
 assert(!notice&&systemQueue.count==1);
 for(Page p:{Stopwatch,ClockSettings,ClockWheels,ClockEdit,BleLab,BadUsb,Startup,Boot}){open(p);pass();assert(!notice&&systemQueue.count==1);}
 page=Menu;pending=Settings;pass();assert(!notice&&systemQueue.count==1); // not while the page is changing
 open(Menu);pass();assert(notice&&shown.back()=="RECORDING STOPPED"&&systemQueue.count==0);
 pass(6000);assert(!notice&&objects==0);
 // The same message again is not queued twice, or behind itself; a different one waits its turn.
 uiNotify("Device expired","Select it again",nullptr,false);assert(notice&&shown.size()==2);
 uiNotify("Device expired","Select it again",nullptr,false);assert(shown.size()==2&&systemQueue.count==0);
 uiNotify("Rule not saved","List full",nullptr,false);uiNotify("Rule not saved","List full",nullptr,false);
 assert(shown.size()==2&&systemQueue.count==1);
 pass(6000);assert(notice&&shown.back()=="Rule not saved"&&systemQueue.count==0);pass(6000);assert(!notice);
 // Detection cards stay radar-only: off the radar they are neither shown nor kept.
 auto a=device(1),b=device(2);
 uiNotify("Flock",">> ALPR",&a,false);assert(!notice&&noticeQueue.count==0);
 // On a quiet radar a watched card stays up; a system notice waits behind it, past quiet mode and the
 // family filter, and shows once the card is dismissed. Queued detections still follow those filters.
 open(Radar);detector.quiet=true;detector.families&=~(1u<<unsigned(Family::Wifi));
 uiNotify("LOCKED ON","Watched device",&a,true);assert(notice&&shown.back()=="LOCKED ON");
 uiNotify("RECORDING STOPPED","Card removed",nullptr,false);assert(systemQueue.count==1&&noticeQueue.count==0);
 for(int i=0;i<60;++i)pass(1000);
 assert(shown.back()=="LOCKED ON"&&systemQueue.count==1);
 uiNotify("Wi-Fi","Unwatched",&b,false);assert(noticeQueue.count==1);
 dismissNotice();pass();assert(notice&&shown.back()=="RECORDING STOPPED"&&systemQueue.count==0&&noticeQueue.count==1);
 pass(6000);assert(!notice&&noticeQueue.count==0); // taken, and dropped by the quiet radar's filters
 // Leaving the radar takes the detection card away and shows the waiting system notice at once.
 uiNotify("LOCKED ON","Watched device",&a,true);uiNotify("USB drive off","Card back",nullptr,false);
 assert(shown.back()=="LOCKED ON"&&systemQueue.count==1);
 open(Menu);pass();assert(notice&&shown.back()=="USB drive off"&&systemQueue.count==0&&noticeQueue.count==0);
 pass(6000);assert(!notice&&objects==0);
 // A node, a wardrive, an upload or the USB drive owns the screen and uiNotify refuses then:
 // a notice already waiting stays queued until it ends, instead of being taken and lost.
 open(Clock);uiNotify("RECORDING STOPPED","Card full",nullptr,false);assert(systemQueue.count==1);
 for(bool* busy:{&node,&drive,&upload,&usbDrive}){*busy=true;open(Menu);for(int i=0;i<5;++i)pass(1000);assert(!notice&&systemQueue.count==1);*busy=false;}
 open(Menu);pass();assert(notice&&shown.back()=="RECORDING STOPPED"&&systemQueue.count==0);
 pass(6000);assert(!notice&&objects==0);
 puts("PASS system notices: kept off the radar and past quiet mode, shown on the next page that takes notices, never doubled or lost");

 // M3: the Display row steps to the next quarter and wraps at 100%, whatever `display set` stored.
 for(int start=25;start<=100;++start){
  brightness=start;int taps=0;
  do{open(Display);tapRow(44);++taps;assert(brightness>=25&&brightness<=100&&brightness%25==0&&saved==unsigned(brightness));assert(page==Boot&&pending==Display&&outputBrightness==-1);}while(brightness!=25);
  assert(taps<=4);
 }
 brightness=25;for(int next:{50,75,100,25}){tapRow(44);assert(brightness==next);}
 brightness=90;tapRow(44);assert(brightness==100);tapRow(44);assert(brightness==25);
 puts("PASS brightness row: 25/50/75/100 cycle, any USB value 25..100 snaps up and wraps");

 // M4: `clock face N` leaves the page through go(), so every page's leave hook runs.
 open(Player);assert(uiCommand("clock face 8")&&Serial.last=="CLOCK_FACE_OK"&&watchFace==8&&saved==8);
 assert(page==Player&&pending==Clock); // build() now sees the player being left and stops the file
 open(Recon);uiCommand("clock face 3");assert(reconLeaves==1&&page==Recon&&pending==Clock&&watchFace==3);
 open(BadUsb);uiCommand("clock face 4");assert(badusbLeaves==1&&page==BadUsb&&pending==Clock);
 open(BleLab);uiCommand("clock face 5");assert(bleLabStops==1&&page==BleLab&&pending==Clock);
 open(Clock);uiCommand("clock face 6");assert(page==Boot&&pending==Clock&&watchFace==6); // rebuilt with the new face
 open(Menu);assert(uiCommand("clock face 60")&&Serial.last=="CLOCK_FACE_ERROR"&&page==Menu&&pending==Menu&&watchFace==6);
 assert(uiCommand("clock face 1x")&&Serial.last=="CLOCK_FACE_ERROR"&&pending==Menu);
 puts("PASS clock face command: leave hooks for player, Recon, BadUSB and BLE Lab; rebuild on the clock; errors unchanged");

 // M4 (same pattern): USB `radar theme`, `screen startup`, the personal theme hooks and clockTab
 // leave through go() too, and rebuild only a page that stays (new theme colours, a replay).
 open(Player);assert(uiCommand("radar theme gold")&&Serial.last=="RADAR_THEME 2\n"&&radarTheme==2&&page==Player&&pending==Radar);
 open(Radar);uiCommand("radar theme green");assert(radarTheme==1&&page==Boot&&pending==Radar);
 {unsigned r=reconLeaves,b=badusbLeaves;open(Recon);uiCommand("radar theme dragon");assert(reconLeaves==r+1&&page==Recon);open(BadUsb);uiCommand("radar theme gold");assert(badusbLeaves==b+1&&page==BadUsb);}
 open(Menu);uiCommand("radar theme none");assert(Serial.last=="RADAR_THEME_ERROR unknown theme"&&page==Menu&&pending==Menu);
 node=true;open(Node);uiCommand("radar theme dragon");assert(radarTheme==0&&page==Boot&&pending==Node);node=false; // a running node keeps its screen, redrawn in the new colours
 open(Player);uiShow("startup");assert(page==Player&&pending==Startup);
 open(Startup);uiShow("startup");assert(page==Boot&&pending==Startup); // replayed
 open(Player);uiPersonalThemeChanged();assert(radarTheme==dragon::PersonalThemeId&&watchFace==dragon::PersonalWatchId&&page==Player&&pending==Clock);
 open(Clock);uiPersonalThemeChanged();assert(page==Boot&&pending==Clock);
 open(Player);uiPersonalThemeRemoved();assert(radarTheme==1&&watchFace==0&&page==Player&&pending==Radar);
 open(Radar);uiPersonalThemeRemoved();assert(page==Boot&&pending==Radar);
 open(Player);clockTab(2,true);assert(page==Player&&pending==ClockSettings&&!clockDateTab);
 {unsigned b=bleLabStops;open(BleLab);clockTab(0,true);assert(bleLabStops==b+1&&page==BleLab&&pending==ClockWheels);}
 open(ClockWheels);clockTab(1);assert(page==Boot&&pending==ClockWheels&&clockDateTab); // Time to Date: same page, rebuilt
 open(ClockWheels);clockTab(2);assert(page==ClockWheels&&pending==ClockSettings);
 puts("PASS radar theme, screen startup, personal theme and clock tabs: the page being left reaches build(); a page that stays is rebuilt");
}
'''
cpp = work / 'ui_notices.cpp'
cpp.write_text(source, encoding='utf-8')
exe = work / ('ui_notices.exe' if sys.platform == 'win32' else 'ui_notices')
subprocess.run(compiler + ['-std=c++17', '-O1', '-UNDEBUG', '-I' + str(root / 'firmware/include'), '-I' + str(root / 'lib/opendroneid/src'), str(cpp), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)
