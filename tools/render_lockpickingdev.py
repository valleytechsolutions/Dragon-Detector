"""Render the actual LockPickingDev LVGL artwork at supported round panel sizes."""
from pathlib import Path
import argparse,subprocess,sys
from PIL import Image

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--lvgl-cache',type=Path);args=parser.parse_args()
work=root/'.work/lockpickingdev';stub=work/'native';stub.mkdir(parents=True,exist_ok=True)
config='''#ifndef LV_CONF_H
#define LV_CONF_H
#include <stdint.h>
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 1
#define LV_MEM_CUSTOM 1
#define LV_MEM_CUSTOM_INCLUDE <stdlib.h>
#define LV_MEM_CUSTOM_ALLOC malloc
#define LV_MEM_CUSTOM_FREE free
#define LV_MEM_CUSTOM_REALLOC realloc
#define LV_USE_LOG 0
#define LV_USE_SNAPSHOT 1
#define LV_TICK_CUSTOM 0
'''+''.join(f'#define LV_FONT_MONTSERRAT_{n} 1\n' for n in [8,10,12,14,16,18,20,22,24,26,28,32,40,48])+'#endif\n'
(stub/'lv_conf.h').write_text(config)
lv=root/'hardware/spotpear/lib/lvgl';zig=[sys.executable,'-m','ziglang']
includes=['-I'+str(stub),'-I'+str(lv),'-I'+str(root/'firmware/include'),'-I'+str(root/'firmware/src'),'-DLV_CONF_INCLUDE_SIMPLE']
lib=stub/'lvgl.lib'
if args.lvgl_cache:
    assert (args.lvgl_cache/'lv_conf.h').read_text()==config,'Incompatible cached LVGL configuration'
    lib=args.lvgl_cache/'lvgl.lib';assert lib.is_file()
if not lib.exists():
    sources=[str(p) for p in (lv/'src').rglob('*.c') if 'demos' not in p.parts]
    flags=['-lc','-O','ReleaseFast','--name','lvgl',*includes,'-femit-bin='+str(lib),'-cflags','-std=c99','--',*sources]
    rsp=stub/'lvgl.rsp';rsp.write_text(' '.join('"'+a.replace('\\','/')+'"' for a in flags))
    subprocess.run(zig+['build-lib','@'+str(rsp)],check=True,cwd=root)
renderer=(root/'firmware/src/radar_renderer.inc').read_text()
helpers=renderer[renderer.index('static void line('):renderer.index('#include "radar_fx.inc"')]
capsule=(root/'firmware/src/capsule_theme.inc').read_text()
helpers+=capsule[capsule.index('static void capsulePanel'):capsule.index('static void capsuleShell')]
source='''#include <lvgl.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include "board_pins.h"
#include "wearable.h"
#define S(v) (((v)*SCREEN_RES+((v)>=0?180:-180))/360)
static constexpr int CENTER=SCREEN_RES/2;
static lv_color_t color(uint32_t c){return lv_color_hex(c);}
'''+helpers+'\n#include "lockpickingdev_theme.inc"\n'+r'''
static int mode=0;
static uint32_t now=1600;
static bool valid=true;
static dragon::Calendar date{2026,12,18,10,8,36};
static std::vector<unsigned char> pixels(SCREEN_RES*SCREEN_RES*3);
static void flush(lv_disp_drv_t* display,const lv_area_t* area,lv_color_t* buffer){
 for(int y=area->y1;y<=area->y2;++y)for(int x=area->x1;x<=area->x2;++x){auto c=lv_color_to32(*buffer++);auto n=(y*SCREEN_RES+x)*3;pixels[n]=(c>>16)&255;pixels[n+1]=(c>>8)&255;pixels[n+2]=c&255;}lv_disp_flush_ready(display);
}
static void draw(lv_event_t* e){auto* ctx=lv_event_get_draw_ctx(e);
 if(mode==0)lpdWatch(ctx,date,valid,now);
 else if(mode==1){lpdRadarField(ctx);lpdRadarSweep(ctx,float(now%6000)/6000.f,now);
  capsuleText(ctx,"WI-FI + BLE",56,30,248,LpdSmall,0xe0f1f3);
  capsulePanel(ctx,62,301,110,32,0x0b1b29,0x35677b);capsuleText(ctx,"TARGETS",62,310,110,LpdSmall,0xe0f1f3);
  capsulePanel(ctx,184,301,110,32,0x0b1b29,0x35677b);capsuleText(ctx,"TOOLS",184,310,110,LpdSmall,0xe0f1f3);
 }else{
  disc(ctx,CENTER,CENTER,S(180),LpdBlack);lpdRim(ctx,false);lpdTimerHeader(ctx);
  capsuleText(ctx,"R E A D Y",50,106,260,LpdSmall,LpdTeal);
#if SCREEN_RES>=400
  const lv_font_t* digits=&lv_font_montserrat_40;
#elif SCREEN_RES>=360
  const lv_font_t* digits=&lv_font_montserrat_32;
#else
  const lv_font_t* digits=&lv_font_montserrat_22;
#endif
  capsuleText(ctx,"00:00.00",33,136,294,digits,0xe0f1f3);
  capsuleText(ctx,"Start when your pick is ready",30,190,300,LpdSmall,0x92b2c0);
  capsulePanel(ctx,64,226,110,40,0x0b1b29,0x35677b);capsuleText(ctx,"START",64,239,110,LpdSmall,0xe0f1f3);
  capsulePanel(ctx,186,226,110,40,0x0b1b29,0x35677b);capsuleText(ctx,"RESET",186,239,110,LpdSmall,0x92b2c0);
 }
}
int main(int argc,char** argv){
 lv_init();static std::vector<lv_color_t> buffer(SCREEN_RES*SCREEN_RES);lv_disp_draw_buf_t buf;lv_disp_draw_buf_init(&buf,buffer.data(),nullptr,buffer.size());
 lv_disp_drv_t display;lv_disp_drv_init(&display);display.hor_res=SCREEN_RES;display.ver_res=SCREEN_RES;display.draw_buf=&buf;display.flush_cb=flush;lv_disp_drv_register(&display);
 lv_obj_set_style_bg_color(lv_scr_act(),lv_color_hex(0),0);auto* obj=lv_obj_create(lv_scr_act());lv_obj_remove_style_all(obj);lv_obj_set_size(obj,SCREEN_RES,SCREEN_RES);lv_obj_clear_flag(obj,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(obj,draw,LV_EVENT_DRAW_MAIN,nullptr);
 for(int i=0;i<9;++i){mode=i<4?0:i<8?1:2;valid=i!=3;now=i<4?1600:800+(i-4)*1450;date.hour=i==1?6:10;date.minute=i==2?0:i==1?32:8;
  lv_obj_invalidate(obj);lv_refr_now(nullptr);char path[1024];snprintf(path,sizeof(path),"%s/%d-lpd-%d-%s.ppm",argv[1],SCREEN_RES,i,mode==0?"clock":mode==1?"radar":"timer");
  FILE* out=fopen(path,"wb");if(!out)return 3;fprintf(out,"P6\n%d %d\n255\n",SCREEN_RES,SCREEN_RES);fwrite(pixels.data(),1,pixels.size(),out);fclose(out);
 }return 0;
}
'''
(stub/'render.cpp').write_text(source)
for size,flag in [(466,'BOARD_STOPWATCH'),(240,'BOARD_RADAR_LITE'),(360,None),(480,'BOARD_CROWPANEL_21')]:
    exe=stub/f'render-{size}.exe'
    subprocess.run(zig+['c++','-std=c++17','-O2',*includes,*(['-D'+flag] if flag else []),str(stub/'render.cpp'),str(lib),'-o',str(exe)],check=True,cwd=root)
    subprocess.run([str(exe),str(work)],check=True,cwd=root)
    print('Rendered LockPickingDev:',size,flush=True)
for p in work.glob('*.ppm'):Image.open(p).save(p.with_suffix('.png'))
print('Actual LVGL theme artwork rendered. Radar/timer controls in these previews are illustrative.')
