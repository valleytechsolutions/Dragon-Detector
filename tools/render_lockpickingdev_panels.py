"""Render the production LockPickingDev panel artwork and check tiled drawing."""
from pathlib import Path
import argparse
import subprocess
import sys
from PIL import Image

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--lvgl-cache', type=Path, required=True)
args = parser.parse_args()
work = root / '.work/lockpickingdev-panels'
work.mkdir(parents=True, exist_ok=True)
lv = root / 'hardware/spotpear/lib/lvgl'
cache = args.lvgl_cache.resolve()
assert (cache / 'lvgl.lib').is_file()
assert '#define LV_COLOR_16_SWAP 1' in (cache / 'lv_conf.h').read_text()

def function(text, signature):
    start = text.index(signature)
    brace = text.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end] + '\n'

renderer = (root / 'firmware/src/radar_renderer.inc').read_text()
helpers = function(renderer, 'static void line(') + function(renderer, 'static void disc(')
helpers += function((root / 'firmware/src/capsule_theme.inc').read_text(), 'static void capsuleText(')
source = r'''
#include <lvgl.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "wearable.h"
#include "rectangular_layout.h"
#define S(v) (((v)*SCREEN_RES+((v)>=0?180:-180))/360)
static constexpr int CENTER=SCREEN_RES/2;
static lv_color_t color(uint32_t c){return lv_color_hex(c);}
''' + helpers + r'''
#include "lockpickingdev_theme.inc"
#include "lockpickingdev_panel.inc"
static int width,height,mode;
static std::vector<unsigned char> pixels;
static void flush(lv_disp_drv_t* display,const lv_area_t* a,lv_color_t* data){
  for(int y=a->y1;y<=a->y2;++y)for(int x=a->x1;x<=a->x2;++x){
    assert(x>=0&&x<width&&y>=0&&y<height);auto c=lv_color_to32(*data++);auto n=(y*width+x)*3;
    pixels[n]=(c>>16)&255;pixels[n+1]=(c>>8)&255;pixels[n+2]=c&255;
  }lv_disp_flush_ready(display);
}
static void draw(lv_event_t* e){
  auto* ctx=lv_event_get_draw_ctx(e);dragon::Calendar date{2026,12,18,10,8,36};
  if(mode==0){lpdPanelWatch(ctx,date,true,1600);return;}
  if(mode==1){
    if(SCREEN_RES==240){lpdPanelFill(ctx,width,height);lpdRadarField(ctx);lpdRadarSweep(ctx,.18f,1600);}
    else {const auto b=dragon::rectangularRadarField(width,height);lpdPanelRadar(ctx,b.x+b.w/2,b.y+b.h/2,1600);}
    return;
  }
  lpdPanelFill(ctx,width,height,true);lpdPanelTimerHeader(ctx);
}
int main(int argc,char** argv){
  assert(argc==5);width=atoi(argv[1]);height=atoi(argv[2]);const int tile=atoi(argv[3]);
  pixels.resize(width*height*3);lv_init();std::vector<lv_color_t> data(width*tile);
  lv_disp_draw_buf_t buffer;lv_disp_draw_buf_init(&buffer,data.data(),nullptr,data.size());
  lv_disp_drv_t display;lv_disp_drv_init(&display);display.hor_res=width;display.ver_res=height;
  display.draw_buf=&buffer;display.flush_cb=flush;lv_disp_drv_register(&display);
  auto* obj=lv_obj_create(lv_scr_act());lv_obj_remove_style_all(obj);lv_obj_set_size(obj,width,height);
  lv_obj_clear_flag(obj,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(obj,draw,LV_EVENT_DRAW_MAIN,nullptr);
  for(mode=0;mode<3;++mode){
    lv_obj_invalidate(obj);lv_refr_now(nullptr);char name[1024];snprintf(name,sizeof(name),"%s/%dx%d-%d-%d.ppm",argv[4],width,height,tile,mode);
    FILE* out=fopen(name,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",width,height);fwrite(pixels.data(),1,pixels.size(),out);fclose(out);
  }return 0;
}
'''
cpp = work / 'render.cpp'
cpp.write_text(source)
for unit, shapes in [(240, [(240, 240), (240, 280), (280, 240)]), (410, [(410, 502), (502, 410)]), (480, [(480, 480)])]:
    exe = work / f'render-{unit}.exe'
    command = [sys.executable, '-m', 'ziglang', 'c++', '-std=c++17', '-O2', '-DLV_CONF_INCLUDE_SIMPLE', f'-DSCREEN_RES={unit}',
               '-I'+str(cache), '-I'+str(lv), '-I'+str(root/'firmware/include'), '-I'+str(root/'firmware/src'),
               str(cpp), str(cache/'lvgl.lib'), '-o', str(exe)]
    subprocess.run(command, check=True, cwd=root)
    for width, height in shapes:
        for tile in (height, 23):
            subprocess.run([str(exe), str(width), str(height), str(tile), str(work)], check=True, cwd=root)
        for mode, label in enumerate(('clock', 'radar', 'timer-header')):
            full = work / f'{width}x{height}-{height}-{mode}.ppm'
            tiled = work / f'{width}x{height}-23-{mode}.ppm'
            assert full.read_bytes() == tiled.read_bytes(), (width, height, label)
            Image.open(full).save(work / f'{width}x{height}-{label}.png')
        print(f'PASS {width}x{height}: clock, radar and timer header; full/tiled pixels identical', flush=True)
