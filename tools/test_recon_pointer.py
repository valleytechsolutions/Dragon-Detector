"""Test production Running controls with real LVGL and fake platform/session I/O."""
from pathlib import Path
import argparse
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--native', type=Path, required=True,
                    help='Native LVGL directory from render_node_screen.py')
parser.add_argument('--profile', help='Run one board macro instead of all panel configurations')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
work = root / '.work/recon-pointer-tests'
work.mkdir(parents=True, exist_ok=True)
ui = (root / 'firmware/src/recon_ui.cpp').read_text(encoding='utf-8')
driver = (root / 'firmware/src/recon.cpp').read_text(encoding='utf-8')
header = (root / 'firmware/include/recon_internal.h').read_text(encoding='utf-8')
board = (root / 'firmware/src/board_waveshare_185b.cpp').read_text(encoding='utf-8')
main_ui = (root / 'firmware/src/ui.cpp').read_text(encoding='utf-8')


def function(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


source = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <lvgl.h>
#include "lab_ui_scale.h"
#include "ble_schedule.h"
#include "waveshare_185b_pointer.h"
using String=std::string;
using namespace dragon::labui;
static uint32_t now=1000,lastInteraction,touchPresses,deliveredPresses,deliveredMoves,priorityReads;
static uint32_t millis(){return now;}
static int outputBrightness=100;
static size_t fixtureStrlcpy(char* out,const char* in,size_t capacity){
 const size_t n=std::strlen(in);if(capacity){const size_t copied=std::min(n,capacity-1);std::memcpy(out,in,copied);out[copied]=0;}return n;
}
#define strlcpy fixtureStrlcpy
#define portENTER_CRITICAL(lock) ((void)0)
#define portEXIT_CRITICAL(lock) ((void)0)
struct TouchEvent{bool pressed;uint16_t x,y;uint32_t queuedAt;bool validSample;};
static TouchEvent latestTouch{};
static waveshare185b::PointerBuffer pointerBuffer;
static lv_indev_t* touchDevice;
#ifdef BOARD_WAVESHARE_206
#include "rectangular_navigation.h"
// The preserved 2.06 port keeps its real Home-swipe recognizer in uiTouch.
// These tests supply logical pointer coordinates for each layout orientation;
// hardware touch-coordinate rotation is outside this UI fixture.
static unsigned displayRotation=0;
enum FixturePage{FixtureRecon,Clock,Menu,Boot,Startup,BadUsb};
static FixturePage page=FixtureRecon,pending=FixtureRecon;
static dragon::WatchHomeSwipe watchHomeSwipe;
static bool watchHomePending=false;
bool nodeBusy(){return false;}
bool wardriveBusy();bool wardriveUploadBusy();
bool voiceRecording(){return false;}bool usbDriveOn(){return false;}
bool uiSideKeyModalOpen(){return false;}
struct BadUsbStatus{bool running=false;};BadUsbStatus badusbStatus(){return {};}
#endif
'''
source += function(main_ui, 'bool uiTouch(bool pressed,') + '\n'
for signature in ('void publishTouchSample(bool pressed,', 'void touchRead(lv_indev_drv_t*',
                  'void waveshare185bResetPointer()', 'bool waveshare185bServicePointer()'):
    source += function(board, signature) + '\n'
source += r'''
namespace tx {enum class AttackMode{Beacon,Ble,ActiveEapol,Count};}
using tx::AttackMode;
struct Definition{const char* name;bool ble;};
const Definition attackDefinitions[]={{"Wi-Fi fixture",false},{"BLE fixture",true},{"Capture fixture",false}};
''' + function(header, 'struct Status ') + r''';
Status status;dragon::bleads::Schedule bleSchedule;
static unsigned starts=0,restores=0,wifiStops=0,bleStops=0,captureStops=0,recipeStops=0;
static uint8_t channelLock=9,previousLock=9;
static bool radioEnabled=true,resumeRadio=true;
void setRadio(bool enabled){radioEnabled=enabled;if(enabled)++restores;}
void say(const char* message){strlcpy(status.message,message,sizeof(status.message));}
void captureStop(){++captureStops;status.recording=false;}
constexpr int ESP_FAIL=-1,WIFI_MODE_NULL=0,BLE_OWN_ADDR_PUBLIC=0;
void esp_wifi_set_promiscuous(bool enabled){assert(!enabled);++wifiStops;}
void esp_wifi_set_mode(int mode){assert(mode==WIFI_MODE_NULL);}
struct Advertising{bool stop(){++bleStops;return true;}bool reset(){return true;}};
struct NimBLEDevice{static Advertising* getAdvertising(){static Advertising a;return &a;}static bool setOwnAddrType(int){return true;}};
// No protocol worker is linked. The real UI must request manual lifetime.
bool start(AttackMode mode,bool continuous=false){
 assert(!status.active&&continuous);++starts;status=Status{};status.active=true;
 status.attack=mode;status.started=millis();status.durationSeconds=continuous?0:15;
 resumeRadio=radioEnabled;previousLock=channelLock;radioEnabled=false;channelLock=6;
 say("Running until stopped / Home restores radar");return true;
}
'''
active = driver[driver.index('bool start(AttackMode m,'):]
source += function(active, 'void stop()') + '\n'
source += 'void wardriveStop(){}void networkStop(){}void csiStop(){}void portalStop(){}\n'
source += function(driver, 'void reconStop()') + '\n'
source += function(ui, 'enum View ') + ';\n'
source += r'''
View view=Confirm,networkReturn=WifiTools,requested=Modes;
lv_obj_t *root=nullptr,*body=nullptr,*info=nullptr;
bool redraw=true,pageRequested=false;uint32_t updated=0;
AttackMode chosen=AttackMode::Beacon;
struct Colors{uint32_t bg=0,ink=0xffffff,muted=0x999999,accent=0x00ddff,surface=0x333333,border=0x777777;};
Colors uiColors(){return {};}
const lv_font_t* uiFont(const lv_font_t* font){return font;}bool uiAscii(){return false;}
struct Mode{const char* name;};Mode reconModes[]={{"Dragon radar"}};unsigned reconMode(){return 0;}
void action(lv_event_t*);void updateStatus();void draw();
bool wardriveUploadBusy(){return false;}void wardriveUploadCancel(){}
bool wardriveBusy(){return false;}void reconEndWardrive(){}
bool bluejayBusy(){return false;}void bluejayClose(){}
void recipeStop(){++recipeStops;}
std::string shown;void uiShow(const char* page){shown=page;}
void csiSurvey(bool){}void surveyRestore(){}
// Unrelated workflows are idle; their guards remain in the real view loop.
bool wardriveExitRequested=false,toolsWardriveAvailable=false;
struct DriveSnapshot{bool failed=false;};DriveSnapshot wardriveSnapshot(){return {};}
bool wardriveAvailable(){return false;}bool gpsMenuInputReleased(){return true;}
void updateUploads(){}void updateGpsSetup(){}void updateWardrive(){}void updateBluejay(){}
'''
for signature in ('void sessionTime(', 'lv_obj_t* text(', 'lv_obj_t* btn(', 'void change('):
    source += function(ui, signature) + '\n'
action = function(ui, 'void action(lv_event_t* e)')
# Retain ownership guards and Home/Back; only the tested switch cases are linked.
source += action[:action.index(' if(id>=100&&')] + ' switch(id){\n'
source += action[action.index('case 32:'):action.index('case 33:')]
stop_case = action.index('case 33:')
source += action[stop_case:action.index('break;', stop_case) + len('break;')] + 'default:break;}}\n'
update = function(ui, 'void updateStatus(){')
source += 'void updateStatus(){if(!info)return;char line[520];' + function(update, 'if(view==Running)')
source += 'else return;' + update[update.index('if(strcmp(lv_label_get_text(info),line))'):]
source += '\n' + function(ui, 'void drawRunning()') + '\n'
# This port has alternative guarded menu blocks with separate closing braces;
# retain the complete production function before selecting its common frame.
draw = ui[ui.index('void draw(){'):ui.index('void action(lv_event_t* e)')]
common = draw[draw.index('#ifdef BOARD_ESP_MOSAICO\n const char* titles[]='):draw.index(' unsigned n=0;')]
assert 'else if(view==Running)drawRunning();' in draw
source += 'void draw(){lv_obj_clean(root);info=nullptr;lv_obj_set_style_bg_color(root,lv_color_hex(uiColors().bg),0);\n'
source += common
# Minimal entry page activates the actual Start callback through a real pointer.
# Running geometry, common navigation and refresh come directly from production.
source += r'''
 if(view==Running)drawRunning();else if(view==Confirm)btn(body,"START TEST",30,40,278,48,32);
 redraw=false;updated=millis();
}
'''
source += function(ui, 'void reconViewLoop()') + r'''
static void advance(unsigned ms){now+=ms;lv_tick_inc(ms);}
static void sample(bool pressed,int x,int y){advance(5);publishTouchSample(pressed,x,y,true,now);}
static void service(){waveshare185bServicePointer();reconViewLoop();lv_obj_update_layout(root);}
static void flush(lv_disp_drv_t* display,const lv_area_t*,lv_color_t*){lv_disp_flush_ready(display);}
static lv_obj_t* named(lv_obj_t* parent,const char* name){
 for(unsigned i=0;i<lv_obj_get_child_cnt(parent);++i){auto* child=lv_obj_get_child(parent,i);
  if(lv_obj_check_type(child,&lv_btn_class))for(unsigned j=0;j<lv_obj_get_child_cnt(child);++j){auto* label=lv_obj_get_child(child,j);
   if(lv_obj_check_type(label,&lv_label_class)&&std::strcmp(lv_label_get_text(label),name)==0)return child;}
  if(auto* found=named(child,name))return found;
 }return nullptr;
}
static lv_area_t area(lv_obj_t* object){assert(object);lv_area_t result;lv_obj_get_coords(object,&result);return result;}
static bool equal(const lv_area_t& a,const lv_area_t& b){return a.x1==b.x1&&a.y1==b.y1&&a.x2==b.x2&&a.y2==b.y2;}
static lv_point_t center(lv_obj_t* object){auto a=area(object);return {lv_coord_t((a.x1+a.x2)/2),lv_coord_t((a.y1+a.y2)/2)};}
static void tap(lv_obj_t* object){auto p=center(object);sample(true,p.x,p.y);sample(false,p.x,p.y);service();}
static void assertControls(int width,int height,bool round){
 auto* stopButton=named(root,"STOP NOW");assert(stopButton&&lv_obj_get_parent(stopButton)==root);
 const auto stopBox=area(stopButton),bodyBox=area(body),homeBox=area(named(root,"HOME")),backBox=area(named(root,"BACK"));
 assert(stopBox.y1>bodyBox.y2&&stopBox.y2<homeBox.y1&&stopBox.y2<backBox.y1);
 for(auto box:{stopBox,homeBox,backBox}){
  assert(box.x1>=0&&box.y1>=0&&box.x2<width&&box.y2<height);
  // Stop's entire hit box fits the glass. Existing rounded footer corners
  // need not fit their enclosing rectangle inside the circle.
  if(round&&equal(box,stopBox))for(int x:{int(box.x1),int(box.x2)})for(int y:{int(box.y1),int(box.y2)}){
   const long dx=2*x-(width-1),dy=2*y-(height-1);assert(dx*dx+dy*dy<=long(width-1)*(width-1));
  }
  if(round){const long dx=box.x1+box.x2-(width-1),dy=box.y1+box.y2-(height-1);assert(dx*dx+dy*dy<=long(width-1)*(width-1));}
 }
}
static void begin(AttackMode mode){
 assert(!status.active);shown.clear();chosen=mode;view=Confirm;redraw=true;reconViewLoop();lv_obj_update_layout(root);
 const auto count=starts;tap(named(root,"START TEST"));assert(starts==count+1&&view==Running&&status.active&&status.durationSeconds==0);
 assert(lv_obj_get_scroll_y(body)==0);
}
static void restored(){assert(!status.active&&radioEnabled&&channelLock==9);}
int main(int argc,char** argv){
 assert(argc==4);const int width=std::atoi(argv[1]),height=std::atoi(argv[2]);const bool round=std::atoi(argv[3]);
 lv_init();std::vector<lv_color_t> pixels(width*32);lv_disp_draw_buf_t buffer;
 lv_disp_draw_buf_init(&buffer,pixels.data(),nullptr,pixels.size());lv_disp_drv_t display;lv_disp_drv_init(&display);
 display.hor_res=width;display.ver_res=height;display.draw_buf=&buffer;display.flush_cb=flush;lv_disp_drv_register(&display);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
 assert(SCREEN_RES==width);
#else
 assert(panelWidth()==width);
#endif
 lv_indev_drv_t input;lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;input.read_cb=touchRead;
 touchDevice=lv_indev_drv_register(&input);lv_timer_set_period(touchDevice->driver->read_timer,10);
 root=lv_scr_act();lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
 for(auto mode:{AttackMode::Beacon,AttackMode::Ble})for(unsigned repeat=0;repeat<3;++repeat){
  begin(mode);assertControls(width,height,round);
  auto* stopButton=named(root,"STOP NOW");const auto fixed=area(stopButton);
  // A quick tap works immediately, with no scrolling or display timer delay.
  auto previousRestores=restores;tap(stopButton);restored();assert(view==Running&&restores==previousRestores+1);
  tap(stopButton);assert(restores==previousRestores+1);advance(310);reconViewLoop();
  assert(std::strstr(lv_label_get_text(info),"Stopped"));
  begin(mode);stopButton=named(root,"STOP NOW");auto* oldInfo=info;
  // Real refresh grows the text; it must not rebuild the controls.
  std::memset(status.message,'W',sizeof(status.message)-1);status.message[sizeof(status.message)-1]=0;
  status.accepted=2000000;advance(310);reconViewLoop();lv_obj_update_layout(root);
  assert(info==oldInfo&&equal(fixed,area(stopButton))&&status.active);
  auto b=area(body);const int x=(b.x1+b.x2)/2;
  sample(true,x,b.y2-5);
  for(int y=b.y2-10;y>=b.y1+8;y-=5)sample(true,x,y);
  sample(false,x,b.y1+8);service();
  assert(lv_obj_get_scroll_y(body)>0&&status.active&&equal(fixed,area(stopButton)));
  // Refresh during a held press must preserve the eventual click.
  auto p=center(stopButton);sample(true,p.x,p.y);service();
  assert(lv_obj_has_state(stopButton,LV_STATE_PRESSED));
  for(unsigned i=0;i<4;++i){advance(90);sample(true,p.x,p.y);service();++status.accepted;}
  assert(info==oldInfo&&status.active&&equal(fixed,area(stopButton)));
  sample(false,p.x,p.y);service();restored();assert(view==Running);
  begin(mode);previousRestores=restores;tap(named(root,"BACK"));restored();
  assert(view==Tools&&restores==previousRestores+1);
  begin(mode);previousRestores=restores;const auto previousRecipeStops=recipeStops;
  tap(named(root,"HOME"));restored();assert(shown=="radar"&&restores==previousRestores+1&&recipeStops==previousRecipeStops+1);
 }
 assert(starts==24&&restores==24&&wifiStops==12&&bleStops==12&&deliveredMoves&&priorityReads);
#ifdef BOARD_WAVESHARE_206
 assert(!watchHomePending);
#endif
 std::printf("PASS %dx%d: visible fixed Stop; actual scroll/refresh/press/release; repeated Wi-Fi/BLE Stop/Back/Home\n",width,height);
}
'''
(work / 'test.cpp').write_text(source, encoding='utf-8')
lv = root / 'hardware/spotpear/lib/lvgl'
includes = ['-I' + str(path) for path in (args.native, lv, root / 'firmware/include')]
profiles = [
    ('BOARD_WAVESHARE_185B', [(360, 360, 1)]),
    ('BOARD_XIAO_ROUND', [(240, 240, 1)]),
    ('BOARD_M5DIAL', [(240, 240, 1)]),
    ('BOARD_WATCHER', [(412, 412, 1)]),
    ('BOARD_AMOLED_175C', [(466, 466, 1)]),
    ('BOARD_CROWPANEL_21', [(480, 480, 1)]),
    ('BOARD_AMOLED_216', [(480, 480, 0)]),
    ('BOARD_WAVESHARE_206', [(410, 502, 0), (502, 410, 0)]),
]
if args.profile:
    # Native ports have branch-local scaling helpers. They are opt-in only and
    # must never silently run against the main tree's generic fallback geometry.
    native_profiles = {
        'BOARD_WAVESHARE_C5_169': [(240, 280, 0)],
        'BOARD_CHAIN_CAPTAIN': [(240, 240, 0)],
    }
    if args.profile in native_profiles:
        pins = (root / 'firmware/include/board_pins.h').read_text(encoding='utf-8')
        scale = (root / 'firmware/include/lab_ui_scale.h').read_text(encoding='utf-8')
        assert args.profile in pins and args.profile in scale, 'Native profile requires its own source branch'
        profiles = [(args.profile, native_profiles[args.profile])]
    else:
        profiles = [(macro, sizes) for macro, sizes in profiles if macro == args.profile]
    assert profiles, 'Unknown profile'
for macro, dimensions in profiles:
    exe = work / (macro.lower() + ('.exe' if sys.platform == 'win32' else ''))
    macros = [macro, 'BOARD_AMOLED_175'] if macro == 'BOARD_AMOLED_216' else [macro]
    subprocess.run([sys.executable, '-m', 'ziglang', 'c++', '-std=c++17', '-UNDEBUG',
                    '-DLV_CONF_INCLUDE_SIMPLE', *['-D' + value for value in macros], *includes,
                    str(work / 'test.cpp'), str(args.native / 'liblvgl.a'), '-o', str(exe)],
                   cwd=root, check=True)
    for dimensions_args in dimensions:
        subprocess.run([str(exe), *map(str, dimensions_args)], cwd=root, check=True)
print(f'PASS: {sum(len(sizes) for _, sizes in profiles)} native LVGL panel configurations; no device I/O')
