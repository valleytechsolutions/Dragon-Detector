"""Drive production launcher widgets with real LVGL pointer events."""
from pathlib import Path
import argparse,subprocess,sys
from PIL import Image
root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument('--mosaico',action='store_true',help='Also exercise the 480 x 480 Mosaico layout')
args=parser.parse_args()
work=root/'.work/watch-launcher';work.mkdir(parents=True,exist_ok=True)
native=root/'.work/node-render/native'
entries=(root/'firmware/src/rectangular_launcher.inc').read_text().split('static const dragon::WatchApp watchApps[]=')[1].split(';',1)[0]
source=r'''
#include <lvgl.h>
#include <cassert>
#include <cstdio>
#include <vector>
#include "rectangular_launcher.h"
static const dragon::WatchApp apps[]='''+entries+r''';
static int opened=0,calls=0,width=410,height=502;
static lv_point_t point{};static bool down=false;
static std::vector<lv_color_t> pixels;
static void read(lv_indev_drv_t*,lv_indev_data_t* d){d->point=point;d->state=down?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;}
static void flush(lv_disp_drv_t* d,const lv_area_t* a,lv_color_t* c){
 for(int y=a->y1;y<=a->y2;++y)for(int x=a->x1;x<=a->x2;++x)pixels[y*width+x]=*c++;
 lv_disp_flush_ready(d);
}
static void sample(int x,int y,bool press,int time=90){point={lv_coord_t(x),lv_coord_t(y)};down=press;for(int t=0;t<time;t+=10){lv_tick_inc(10);lv_timer_handler();}}
static void shot(const char* folder,int group){
 char path[512];snprintf(path,sizeof(path),"%s/%dx%d-menu-%d.ppm",folder,width,height,group);FILE* f=fopen(path,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(auto color:pixels){auto c=lv_color_to32(color);fputc((c>>16)&255,f);fputc((c>>8)&255,f);fputc(c&255,f);}fclose(f);
}
static void bounds(lv_obj_t* o){
 for(unsigned i=0;i<lv_obj_get_child_cnt(o);++i){auto* child=lv_obj_get_child(o,i);lv_area_t a;lv_obj_get_coords(child,&a);
  assert(a.x1>=0&&a.y1>=0&&a.x2<width&&a.y2<height);
  if(lv_obj_check_type(child,&lv_label_class))assert(lv_obj_get_height(child)<=65);
  bounds(child);
 }
}
int main(int argc,char** argv){width=atoi(argv[2]);height=atoi(argv[3]);lv_init();pixels.resize(width*height);
 std::vector<lv_color_t> buf(width*32);lv_disp_draw_buf_t buffer;lv_disp_draw_buf_init(&buffer,buf.data(),nullptr,buf.size());
 lv_disp_drv_t drv;lv_disp_drv_init(&drv);drv.hor_res=width;drv.ver_res=height;drv.draw_buf=&buffer;drv.flush_cb=flush;lv_disp_drv_register(&drv);
 lv_indev_drv_t pointer;lv_indev_drv_init(&pointer);pointer.type=LV_INDEV_TYPE_POINTER;pointer.read_cb=read;lv_indev_drv_register(&pointer);
 auto* root=lv_scr_act();lv_obj_remove_style_all(root);lv_obj_set_style_bg_opa(root,LV_OPA_COVER,0);lv_obj_set_style_bg_color(root,lv_color_hex(0x050607),0);lv_obj_clear_flag(root,LV_OBJ_FLAG_SCROLLABLE);
 dragon::RectangularLauncher launcher;launcher.create(root,dragon::UiPalettes[3],apps,sizeof(apps)/sizeof(*apps),[](int action){opened=action;++calls;});
 sample(0,0,false,300);bounds(root);
 for(unsigned i=0;i<sizeof(apps)/sizeof(*apps);++i){assert(launcher.currentAction()==apps[i].action);launcher.activate();assert(opened==apps[i].action);launcher.turn(1);sample(0,0,false,200);bounds(root);}
 assert(launcher.current()==0);calls=0;
 const int yy=height/2;
 sample(width*3/4,yy,true);sample(width/2,yy,true);sample(width/4,yy,true);sample(width/4,yy,false,300);
 assert(launcher.current()==1&&calls==0); // A drag on the large button never launches it.
 sample(width/4,yy,true);sample(width*3/4,yy,true);sample(width*3/4,yy,false,300);assert(launcher.current()==0&&calls==0);
 sample(width/2,yy,true);sample(width/2,yy,false,300);assert(calls==1&&opened==1);
 sample(width/2,height-10,true);sample(width/2,height*2/3,true);sample(width/2,height*2/3,false,300);assert(calls==2&&opened==133);
 for(unsigned group=0;group<4;++group){launcher.group(group);sample(0,0,false,300);bounds(root);
  auto* surface=lv_obj_get_child(root,0);auto* tab=lv_obj_get_child(surface,1+group);auto* caption=lv_obj_get_child(tab,0);
  assert(lv_color_to32(lv_obj_get_style_text_color(caption,0))==lv_color_to32(lv_color_hex(dragon::UiPalettes[3].onAccent)));
  shot(argv[1],group);
 }
 launcher.awake(false);lv_obj_clean(root);launcher.forget();sample(0,0,false,500); // Animation callbacks cannot retain deleted widgets.
 puts("PASS every app reachable, bounds, swipe/tap separation, clock return and animation cleanup");
}
'''
(work/'test.cpp').write_text(source)
includes=['-I'+str(p) for p in (native,root/'hardware/spotpear/lib/lvgl',root/'firmware/include')]
profiles=[('WAVESHARE_206',[(410,502),(502,410)])]
if args.mosaico:profiles.append(('ESP_MOSAICO',[(480,480)]))
for board,sizes in profiles:
    exe=work/(board.lower()+'.exe')
    subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-O2','-UNDEBUG','-DBOARD_'+board,'-DLV_CONF_INCLUDE_SIMPLE',*includes,str(work/'test.cpp'),str(root/'firmware/src/node_logo.cpp'),str(native/'liblvgl.a'),'-o',str(exe)],check=True)
    for w,h in sizes:subprocess.run([str(exe),str(work),str(w),str(h)],check=True)
for f in work.glob('*.ppm'):Image.open(f).save(f.with_suffix('.png'))
