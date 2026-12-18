"""Exercise the production clock widgets and swipes with native LVGL."""
import argparse
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--native', type=Path, required=True, help='Native LVGL library/config directory')
sizes = {'waveshare_206': ((410, 502), (502, 410)),
         'waveshare_c5_169': ((240, 280),), 'esp_mosaico': ((480, 480),)}
parser.add_argument('--board', choices=sizes, default='waveshare_206')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
work = root/'.work/clock-navigation'
work.mkdir(parents=True, exist_ok=True)
watch = (root/'firmware/src/watch_faces.inc').read_text()
builder = watch[watch.index('static void buildWatch()'):watch.index('static void watchTick()')]
ui = (root/'firmware/src/ui.cpp').read_text()
navigation = ui[ui.index('static void go(Page p)'):ui.index('// The node screen calls this')]
enum = ui[ui.index('enum Page {'):ui.index('enum Page {')+ui[ui.index('enum Page {'):].index(';')+1]
source = r'''
#include <lvgl.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
''' + enum + r'''
static Page page=Menu,pending=Menu,watchReturnPage=Menu;
bool nodeBusy(){return false;}bool wardriveUploadBusy(){return false;}
bool wardriveBusy(){return false;}
void wardriveUploadCancel(){}void reconPage(const char*){}void reconEndWardrive(){}
void recipeStop(){}void reconStop(){}void bleLabStop(){}void reconLeave(){}void badusbLeave(){}
''' + navigation + r'''
static lv_obj_t *root,*watchDial;
static unsigned watchFace=12,watchFrameAt,pigFrameAt,pigNextAt;
static int changes=0;
constexpr int RadarHeight=280,DagNaztyDarkWatch=49,DagDigitalWatch=50,DagDarkDigitalWatch=51,LawLockToolsWatch=46;
namespace dragon {constexpr unsigned PersonalWatchId=37,PersonalThemeId=34;}
struct Palette{unsigned bg=0,ink=0xffffff,muted=0x777777;};
static Palette watches[60];
Palette personalTheme(){return {};}Palette themeUiColors(unsigned){return {};}
static lv_color_t color(unsigned rgb){return lv_color_hex(rgb);}
static const lv_font_t* F12=&lv_font_montserrat_12;
const lv_font_t* uiFont(const lv_font_t* font){return font;}
static unsigned millis(){return lv_tick_get();}
void dismissNotice(){}
void watchDraw(lv_event_t*){}
void pigTap(lv_event_t*){}
void watchRectangle(lv_draw_ctx_t*,const lv_area_t&,unsigned,int){}
void chooseWatch(int step){changes+=step;}
int S(int n){return n*SCREEN_RES/360;}
lv_obj_t* button(lv_obj_t*,const char*,int,int,int,int,int){assert(false&&"clock created a footer button");return nullptr;}
#include "watch_navigation.inc"
''' + builder + r'''
static lv_point_t pointer;
static bool down=false;
static void read(lv_indev_drv_t*,lv_indev_data_t* data){data->state=down?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;data->point=pointer;}
static void flush(lv_disp_drv_t* drv,const lv_area_t*,lv_color_t*){lv_disp_flush_ready(drv);}
static void sample(int x,int y,bool pressed,int delay=100){
 pointer={lv_coord_t(x),lv_coord_t(y)};down=pressed;
 for(int t=0;t<delay;t+=10){lv_tick_inc(10);lv_timer_handler();}
}
int main(int argc,char** argv){
 const int w=std::atoi(argv[1]),h=std::atoi(argv[2]);lv_init();
 std::vector<lv_color_t> pixels(w*h);lv_disp_draw_buf_t buffer;
 lv_disp_draw_buf_init(&buffer,pixels.data(),nullptr,pixels.size());
 lv_disp_drv_t driver;lv_disp_drv_init(&driver);driver.hor_res=w;driver.ver_res=h;driver.draw_buf=&buffer;driver.flush_cb=flush;lv_disp_drv_register(&driver);
 lv_indev_drv_t input;lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;input.read_cb=read;lv_indev_drv_register(&input);
 root=lv_obj_create(lv_scr_act());lv_obj_remove_style_all(root);lv_obj_set_size(root,w,h);lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
 go(Clock);assert(watchReturnPage==Menu);page=pending;buildWatch();lv_obj_update_layout(root);
 assert(lv_obj_get_child_cnt(root)==1&&lv_obj_get_child_cnt(watchDial)==0);
 assert(lv_obj_get_width(watchDial)==w&&lv_obj_get_height(watchDial)==h);
 // Slow samples deliberately include stationary reads between movements.
 for(int x:{w/4,w*3/4}){sample(x,h-20,true);sample(x,h-20,false);assert(pending==Clock&&changes==0);}
 sample(w/2,h/3,true);sample(w/2,h/2,true);sample(w/2,h/2,false);assert(pending==Clock);
 sample(w/2,h-10,true);sample(w/2,h-20,true);sample(w/2,h-20,false);assert(pending==Clock);
 sample(w*3/4,h/2,true);sample(w/2,h/2,true);sample(w/4,h/2,true);sample(w/4,h/2,false);assert(changes==1&&pending==Clock);
 sample(w/4,h/2,true);sample(w/2,h/2,true);sample(w*3/4,h/2,true);sample(w*3/4,h/2,false);assert(changes==0);
 for(Page origin:{Menu,Radar}){
  page=origin;go(Clock);assert(watchReturnPage==Menu);page=pending;
  sample(w/2,h-10,true);
  for(int y=h-20;y>=h/2;y-=10)sample(w/2,y,true);
  assert(pending==Menu);sample(w/2,h/2,false);
 }
 puts("PASS full-screen clock has no footer controls; slow up returns once; taps/down stay; horizontal changes once");
}
'''
if args.board=='waveshare_c5_169':
    source=source.replace('page=origin;go(Clock);assert(watchReturnPage==Menu);page=pending;','page=origin;go(Clock);assert(watchReturnPage==origin);page=pending;').replace('assert(pending==Menu);sample(w/2,h/2,false);','assert(pending==origin);sample(w/2,h/2,false);')
(work/'test.cpp').write_text(source)
lv = root/'hardware/spotpear/lib/lvgl'
includes = ['-I'+str(p) for p in (args.native, lv, root/'firmware/src')]
macro = 'BOARD_'+args.board.upper()
width, height = sizes[args.board][0]
exe = work/'test.exe'
subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-UNDEBUG','-DLV_CONF_INCLUDE_SIMPLE','-D'+macro,f'-DSCREEN_RES={width}',f'-DSCREEN_HEIGHT={height}',*includes,str(work/'test.cpp'),str(args.native/'liblvgl.a'),'-o',str(exe)],check=True)
for w,h in sizes[args.board]:
    subprocess.run([str(exe),str(w),str(h)],check=True)
