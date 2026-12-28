"""Exercise the production BLE pages/actions with real LVGL and simulated reports."""
from pathlib import Path
import argparse
import re
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--native', type=Path, required=True, help='Native LVGL directory from render_node_screen.py')
parser.add_argument('--profile', help='Run a single board macro')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
work = root / '.work/ble-browsing-ui'
work.mkdir(parents=True, exist_ok=True)
ui = (root / 'firmware/src/ui.cpp').read_text()
compiler = [sys.executable, '-m', 'ziglang', 'c++']


def block(source, signature, full=True):
    start = source.index(signature)
    brace = source.index('{', start)
    end, depth = brace + 1, 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start if full else brace:end]


prelude = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <lvgl.h>
#include "board_pins.h"
#include "contacts.h"
#include "target_pages.h"
#include "ble_rate_history.h"
#include "p4_menu.h"
using String=std::string;
struct Colors{uint32_t ink=0xffffff,muted=0x999999,accent=0x00ddff,surface=0x333333,border=0x777777;bool light=false;};
Colors uiColors(){return {};}
const lv_font_t* uiFont(const lv_font_t* font){return font;}
bool uiAscii(){return false;}bool lawLockTools(){return false;}
namespace dragon {constexpr uint32_t RadarLabelBackground=0;}
template<class T> T constrain(T x,T a,T b){return std::min(b,std::max(a,x));}
static uint32_t now=1000,bleFrames=0;uint32_t millis(){return now;}
static unsigned notices=0,stops=0;
bool nodeBusy(){return false;}bool usbDriveOn(){return false;}bool wardriveUploadBusy(){return false;}bool wardriveBusy(){return false;}
void wardriveUploadCancel(){}void reconEndWardrive(){}void reconPage(const char*){}
void recipeStop(){++stops;}void reconStop(){++stops;}void bleLabStop(){++stops;}void reconLeave(){}void badusbLeave(){}
uint32_t p4RadarBleReports(){return bleFrames;}const char* p4RadarStatus(){return "Listening";}
void uiNotify(const char*,const char*,const dragon::DeviceKey*,bool){++notices;}
static size_t fixtureStrlcat(char* out,const char* in,size_t size){size_t at=strlen(out),n=strlen(in);if(at<size)snprintf(out+at,size-at,"%s",in);return at+n;}
#define strlcat fixtureStrlcat
void line(lv_draw_ctx_t*,int,int,int,int,uint32_t,int=1){}
void disc(lv_draw_ctx_t*,int,int,int,uint32_t){}
Contact contacts[MAX_CONTACTS];dragon::DetectorSettings detector;
bool radarVisible(const Contact& c,uint32_t){return c.used;}
auto contactKey(const Contact& c){return keyOf(c);}
int findContact(const dragon::DeviceKey& key){for(size_t i=0;i<MAX_CONTACTS;++i)if(contacts[i].used&&keyOf(contacts[i])==key)return i;return -1;}
void displayMac(const uint8_t* mac,char* out){snprintf(out,18,"00:00:00:00:00:%02x",mac[5]);}
String contactPageTitle(int i,const char* mac){return contacts[i].name[0]?contacts[i].name:mac;}
unsigned deviceRules(const dragon::DeviceKey&){return 0;}
constexpr unsigned RuleWatch=1,RuleIgnore=2;
uint32_t familyColor(dragon::Family){return 0xffffff;}
'''

checks = r'''
static bool pressed=false;static lv_point_t point{};static lv_indev_t* input;
static void readPointer(lv_indev_drv_t*,lv_indev_data_t* data){data->state=pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;data->point=point;}
static void flush(lv_disp_drv_t* display,const lv_area_t*,lv_color_t*){lv_disp_flush_ready(display);}
static lv_area_t area(lv_obj_t* object){assert(object);lv_area_t a;lv_obj_get_coords(object,&a);return a;}
static lv_obj_t* named(lv_obj_t* parent,const char* name){
 for(unsigned i=0;i<lv_obj_get_child_cnt(parent);++i){auto* c=lv_obj_get_child(parent,i);
  if(lv_obj_check_type(c,&lv_btn_class))for(unsigned j=0;j<lv_obj_get_child_cnt(c);++j){auto* l=lv_obj_get_child(c,j);if(lv_obj_check_type(l,&lv_label_class)&&!strcmp(lv_label_get_text(l),name))return c;}
  if(auto* found=named(c,name))return found;
 }return nullptr;
}
static void service(){lv_obj_update_layout(root);lv_tick_inc(20);lv_timer_handler();}
static void tick(){now+=1100;bleFrames+=22;update();service();}
static void tap(lv_obj_t* object){auto a=area(object);point={lv_coord_t((a.x1+a.x2)/2),lv_coord_t((a.y1+a.y2)/2)};pressed=true;service();pressed=false;service();}
static void show(Page p){pending=p;draw();service();}
static void control(lv_obj_t* object,int width,int height,bool round){auto a=area(object);assert(a.x1>=0&&a.y1>=0&&a.x2<width&&a.y2<height);
 if(round)for(int x:{a.x1,a.x2})for(int y:{a.y1,a.y2}){double dx=x-width/2.0,dy=y-height/2.0;assert(dx*dx+dy*dy<=width*width/4.0);}
 for(unsigned i=0;i<lv_obj_get_child_cnt(object);++i){auto* c=lv_obj_get_child(object,i);if(lv_obj_check_type(c,&lv_label_class)){auto b=area(c);assert(b.x1>=a.x1&&b.x2<=a.x2&&b.y1>=a.y1&&b.y2<=a.y2);}}
}
static bool separate(lv_obj_t* a,lv_obj_t* b){auto x=area(a),y=area(b);return x.x2<y.x1||y.x2<x.x1||x.y2<y.y1||y.y2<x.y1;}
static Contact make(unsigned address,const char* name,int rssi,dragon::Family family,uint32_t seen=1000,uint8_t type=0){Contact c;c.used=c.ble=true;c.packets=1;c.mac[5]=address;c.addressType=type;c.rssi=rssi;c.match.family=family;c.seen=seen;strncpy(c.name,name,sizeof(c.name)-1);return c;}
int main(int argc,char** argv){
 assert(argc==4);int width=atoi(argv[1]),height=atoi(argv[2]);bool round=atoi(argv[3]);
 lv_init();std::vector<lv_color_t> pixels(width*32);lv_disp_draw_buf_t buffer;lv_disp_draw_buf_init(&buffer,pixels.data(),nullptr,pixels.size());
 lv_disp_drv_t display;lv_disp_drv_init(&display);display.hor_res=width;display.ver_res=height;display.draw_buf=&buffer;display.flush_cb=flush;lv_disp_drv_register(&display);
 lv_indev_drv_t pointer;lv_indev_drv_init(&pointer);pointer.type=LV_INDEV_TYPE_POINTER;pointer.read_cb=readPointer;input=lv_indev_drv_register(&pointer);lv_timer_set_period(input->driver->read_timer,5);
 root=lv_scr_act();lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);lv_obj_set_style_pad_all(root,0,0);
 contacts[0]=make(2,"Zulu",-30,dragon::Family::Tracker);contacts[1]=make(1,"alpha",-60,dragon::Family::IBeacon);
 contacts[2]=make(1,"alpha",-60,dragon::Family::Tracker,1000,1);
 filter=2;show(Devices);assert(deviceRows==3&&deviceKeys[0].mac[5]==2);
 tap(named(root,"Sort: signal"));assert(bleContactSort==BleContactSort::Name&&pending==Devices);draw();service();
 assert(deviceKeys[0].mac[5]==1&&deviceKeys[0].addressType==0&&deviceKeys[1].addressType==1);
 auto shown=deviceKeys[0];contacts[1].rssi=-10;contacts[0].rssi=-90;
 tap(lv_obj_get_child(body,0));assert(pending==Details&&selectionValid()&&keyOf(contacts[selected])==shown);
 show(Devices);shown=deviceKeys[0];auto* oldRow=lv_obj_get_child(body,0);contacts[1].addressType=3;
 tap(oldRow);assert(notices==1&&pending==Devices);contacts[1].addressType=0;
 show(Devices);tap(named(root,"BLE views"));assert(pending==BleViews);draw();service();
 assert(named(root,"Find My monitor")&&named(root,"iBeacon contacts")&&named(root,"BLE analyzer"));
 tap(named(root,"Find My monitor"));assert(pending==BleMonitor);draw();service();
 assert(strstr(lv_label_get_text(bleMonitorLabel),"2 addresses in last 60s"));auto* monitor=bleMonitorLabel;
 auto* back=named(root,"Back");control(back,width,height,round);tick();assert(monitor==bleMonitorLabel);
 tap(named(root,"Contacts"));assert(filter==FindMyContacts&&pending==Devices);draw();service();assert(deviceRows==2);
 now=62000;show(Devices);assert(deviceRows==0);tap(named(root,"Recent"));assert(!bleRecentOnly);draw();service();assert(deviceRows==2);
 tap(named(root,"Views"));assert(pending==BleViews);draw();service();tap(named(root,"iBeacon contacts"));draw();service();assert(filter==IBeaconContacts&&deviceRows==1);
 for(unsigned repeat=0;repeat<3;++repeat){
  show(BleAnalyzer);auto* graph=bleRateGraph;back=named(root,"Back to BLE views");auto* home=named(root,LV_SYMBOL_HOME);
  control(back,width,height,round);control(home,width,height,round);auto ba=area(back);
  assert(separate(back,home));
  for(unsigned i=0;i<lv_obj_get_child_cnt(root);++i){auto* c=lv_obj_get_child(root,i);if(lv_obj_check_type(c,&lv_label_class)){auto a=area(c);if(a.y1>area(graph).y2)assert(a.y2<ba.y1);}}
  tick();tick();assert(bleRateGraph==graph&&bleRateHistory.count()==2&&bleRateHistory.latest()==20);
  assert(strstr(lv_label_get_text(bleRateLabel),"Now 20 / Peak 20"));
  assert(area(bleRateLabel).y2<area(graph).y1);
  // Status updates during a press preserve the original navigation object.
  auto a=area(back);point={lv_coord_t((a.x1+a.x2)/2),lv_coord_t((a.y1+a.y2)/2)};pressed=true;service();tick();pressed=false;service();assert(pending==BleViews);
  show(BleAnalyzer);assert(bleRateHistory.count()==0);tap(named(root,LV_SYMBOL_HOME));assert(pending==Radar);
 }
 assert(stops==9); // Only three deliberate Home exits invoke existing cleanup.
 printf("PASS %dx%d BLE pages: real pointer sorting/identity/filter/navigation, live monitor, analyzer refresh and footer geometry\n",width,height);
}
'''

profiles = [('BOARD_XIAO_ROUND', 240, 240, 1), ('BOARD_WAVESHARE_185B', 360, 360, 1),
            ('BOARD_M5DIAL', 240, 240, 1), ('BOARD_WATCHER', 412, 412, 1), ('BOARD_CROWPANEL_21', 480, 480, 1),
            ('BOARD_AMOLED_175C', 466, 466, 1), ('BOARD_AMOLED_216', 480, 480, 0),
            ('BOARD_WAVESHARE_206', 410, 502, 0), ('BOARD_WAVESHARE_206', 502, 410, 0),
            ('BOARD_WAVESHARE_P4_KNOB', 466, 466, 1)]
if args.profile:
    native_profiles = {'BOARD_WAVESHARE_C5_169': (240, 280, 0), 'BOARD_CHAIN_CAPTAIN': (240, 240, 0)}
    if args.profile in native_profiles:
        pins = (root / 'firmware/include/board_pins.h').read_text(encoding='utf-8')
        assert args.profile in pins and 'static void panelRow(' in ui, 'Native branch helpers required'
        profiles = [(args.profile, *native_profiles[args.profile])]
    else:
        profiles = [p for p in profiles if p[0] == args.profile]
    assert profiles, 'Unknown board profile'
for macro, width, height, round_panel in profiles:
    macros = [macro, 'BOARD_AMOLED_175'] if macro == 'BOARD_AMOLED_216' else [macro]
    stripped = '#include "board_pins.h"\n' + re.sub(r'^#include[^\n]*', '', ui, flags=re.M)
    raw = work / 'production.cpp'
    raw.write_text(stripped)
    source = subprocess.check_output(compiler + ['-E', '-P', *['-D' + m for m in macros], '-I' + str(root / 'firmware/include'), str(raw)], text=True)
    generated = prelude + block(source, 'enum Page ') + ';\n'
    generated += r'''
Page page=Boot,pending=Boot,watchReturnPage=Menu;
lv_obj_t *root=nullptr,*body=nullptr,*bleRateGraph=nullptr,*bleRateLabel=nullptr,*bleMonitorLabel=nullptr;
int filter=0,devicePage=0,deviceRows=0,deviceTotal=0,devicePages=1,selected=-1;
uint8_t selectedMac[6]{},selectedType=0;bool selectedBle=false;
constexpr int FindMyContacts=4,IBeaconContacts=5,P4RecentContacts=3;
BleContactSort bleContactSort=BleContactSort::Signal;bool bleRecentOnly=true;
dragon::DeviceKey deviceKeys[10];dragon::BleRateHistory<60> bleRateHistory;
void action(lv_event_t*);void draw();void update();
'''
    for signature in ('static bool bleContactView()', 'static BleContactCategory bleContactCategory()', 'static void selectContact(', 'static bool selectionValid()', 'static lv_color_t color(', 'static int pageY(', 'static void panelRow(', 'static lv_obj_t* label(', 'static void go('):
        generated += block(source, signature) + '\n'
    if macro == 'BOARD_WAVESHARE_P4_KNOB':
        generated += block(source, 'static bool p4UnavailableAction(') + '\n'
    for signature in ('static lv_obj_t* button(', 'static void title(', 'static void setText(', 'static lv_obj_t* scrollBody(', 'static void row(', 'static uint32_t observedBleReports()', 'static void bleRateDraw(', 'static void updateBleMonitor()'):
        generated += block(source, signature) + '\n'
    actions = block(source, 'static void runAction(int id){')
    generated += 'void action(lv_event_t* e){int id=int(intptr_t(lv_event_get_user_data(e)));\n'
    generated += block(actions, 'if(id>=6000 && id<6000+deviceRows)') + '\nswitch(id){'
    for action_id in (1, 21, *range(7300, 7307)):
        start = actions.index(f'case {action_id}:')
        generated += actions[start:actions.index('break;', start) + 6] + '\n'
    generated += 'default:break;}}\nvoid draw(){page=pending;lv_obj_clean(root);body=bleRateLabel=bleRateGraph=bleMonitorLabel=nullptr;\n'
    generated += 'if(page==BleViews)' + block(source, 'else if(page==BleViews)', False)
    for p in ('BleMonitor', 'BleAnalyzer', 'Devices'):
        generated += 'else if(page==' + p + ')' + block(source, 'else if(page==' + p + ')', False)
    generated += '}\nvoid update(){'
    generated += 'if(page==BleMonitor&&bleMonitorLabel)updateBleMonitor();'
    generated += 'if(page==BleAnalyzer&&bleRateLabel&&bleRateGraph&&bleRateHistory.sample(millis(),observedBleReports()))' + block(source, 'if(page==BleAnalyzer&&bleRateLabel', False)
    generated += '}\n' + checks
    cpp = work / (macro + '.cpp')
    exe = work / (macro + ('.exe' if sys.platform == 'win32' else ''))
    cpp.write_text(generated)
    includes = ['-I' + str(p) for p in (args.native, root / 'hardware/spotpear/lib/lvgl', root / 'firmware/include', root / 'lib/opendroneid/src')]
    subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', '-DLV_CONF_INCLUDE_SIMPLE', *['-D' + m for m in macros], *includes, str(cpp), str(args.native / 'liblvgl.a'), '-o', str(exe)], check=True, cwd=root)
    subprocess.run([str(exe), str(width), str(height), str(round_panel)], check=True, cwd=root)
print(f'PASS {len(profiles)} actual panel configurations; simulated reports, no device I/O')
