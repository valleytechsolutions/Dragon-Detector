"""Render the production rectangular fields and clocks, with tile/full comparisons.

Uses the native LVGL library built by render_node_screen.py. Node pages have their
own complete widget/input harness in render_node_screen.py.
"""
from pathlib import Path
import re
import subprocess
import sys
from PIL import Image

root = Path(__file__).resolve().parents[1]
work = root / '.work/waveshare206-render'
work.mkdir(parents=True, exist_ok=True)
native = root / '.work/node-render/native'
library = native / 'liblvgl.a'
if not library.exists():
    subprocess.run([sys.executable, str(root/'tools/render_node_screen.py')], check=True)
lv = root / 'hardware/spotpear/lib/lvgl'
renderer = (root/'firmware/src/radar_renderer.inc').read_text(encoding='utf-8')
helpers = renderer[renderer.index('static void line('):renderer.index('#ifdef BOARD_WAVESHARE_206')]
capsule = (root/'firmware/src/capsule_theme.inc').read_text(encoding='utf-8')
helpers += capsule[capsule.index('static void capsulePanel'):capsule.index('static void capsuleShell')]
catalog = (root/'firmware/include/radar_theme_catalog.h').read_text(encoding='utf-8')
palettes = '#include "radar_theme_catalog.h"\n'
watch = (root/'firmware/src/watch_faces.inc').read_text(encoding='utf-8')
watch_palettes = watch[watch.index('struct WatchPalette'):watch.index('static constexpr uint8_t WatchFaces')]
watch_vectors = watch[watch.index('static constexpr float WatchTau'):watch.index('static void watchCovert(')]
mitm = (root/'firmware/src/mitm_theme.inc').read_text()
mitm_color = mitm[mitm.index('static uint32_t mitmColor'):mitm.index('static void mitmWatch')]
# watchTick's 2.06 set of faces that repaint between seconds, checked against the renders below.
tick = watch[watch.index('static void watchTick()'):watch.index('static void updateTimerOrbit(')]
panel_moving = re.search(r'#ifdef BOARD_WAVESHARE_206\n(?:\s*//[^\n]*\n)*\s*const bool mechanism=([^;]+);', tick).group(1)
face_ids = '\n'.join(re.search(pattern, (root/'firmware/src'/name).read_text()).group(0) for name, pattern in (
    ('mitm_theme.inc', r'static constexpr unsigned MitmTheme=\d+,MitmWatch=\d+;'),
    ('can_commander_theme.inc', r'static constexpr unsigned CanCommanderTheme=\d+,CanCommanderWatch=\d+;')))
source = r'''
#include <lvgl.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>
#include "wearable.h"
#include "rectangular_layout.h"
#include "ui_palette.h"
#include "personal_theme_format.h"
#define F12 (&lv_font_montserrat_16)
#define F16 (&lv_font_montserrat_20)
#define F20 (&lv_font_montserrat_26)
extern "C" {LV_FONT_DECLARE(dragon_watch_digits);}
#define FWATCH (&dragon_watch_digits)
static unsigned radarTheme=1,watchFace=0;
static float pigX=180;static unsigned pigStep=0;static int pigLook=0;static bool pigReacting=false;
extern "C" {LV_FONT_DECLARE(dragon_ascii_small);}

static uint32_t radarSweepAt=2100,watchFrameAt=3900;
static uint32_t radarFrameAt=3900;
static constexpr unsigned WatchCount=47;
static unsigned watchFacePosition(){return watchFace;}
template<typename T> static T constrain(T value,T low,T high){return std::clamp(value,low,high);}
static std::vector<std::string> labels;
static void recordLabel(lv_draw_ctx_t* ctx,const lv_draw_label_dsc_t* d,const lv_area_t* area,const char* text,lv_draw_label_hint_t* hint){labels.emplace_back(text);lv_draw_label(ctx,d,area,text,hint);}
#define lv_draw_label recordLabel
#define S(v) ((v)*lv_disp_get_hor_res(nullptr)/360)
static constexpr int CENTER=SCREEN_RES/2;
static int batteryPercent(){return 87;}
static bool batteryCharging(){return false;}
static dragon::PersonalTheme custom;
const dragon::PersonalTheme& personalTheme(){return custom;}
static lv_color_t color(uint32_t c){return lv_color_hex(c);}
''' + helpers + palettes + watch_palettes + mitm_color + r'''
bool personalThemeReady(){return true;}
''' + face_ids + r'''
static bool panelFaceMoves(unsigned watchFace){return ''' + panel_moving + r''';}
const dragon::UiPalette& themeUiColors(unsigned i){return dragon::UiPalettes[i];}
static lv_img_dsc_t personalLogo;
const lv_img_dsc_t* personalThemeLogo(bool){return &personalLogo;}
#include "pick_hands.inc"
#include "lockpickingdev_theme.inc"
#include "lockpickingdev_panel.inc"
#include "rectangular_draw.inc"
extern lv_img_dsc_t watch_logo_mcnally;
extern lv_img_dsc_t radar_logo_valleytech,radar_logo_biscuit,radar_logo_toool,watch_logo_halehound;
extern lv_img_dsc_t watch_dial_dagnazty_dark,watch_dial_dagnazty;
static bool dagNaztyDarkTheme(unsigned theme){return theme==46||theme==48;}
''' + watch_vectors + r'''
#include "community_dials.inc"
#include "rectangular_watch.inc"
static int width=410,height=502;
static bool clockPage=false;
static bool clockValid=true;
static dragon::Calendar clockDate{2026,12,4,10,10,36};
static std::vector<unsigned char> pixels;
static void flush(lv_disp_drv_t* display,const lv_area_t* area,lv_color_t* buffer){
 for(int y=area->y1;y<=area->y2;++y)for(int x=area->x1;x<=area->x2;++x){assert(x>=0&&x<width&&y>=0&&y<height);auto c=lv_color_to32(*buffer++);auto n=(y*width+x)*3;pixels[n]=(c>>16)&255;pixels[n+1]=(c>>8)&255;pixels[n+2]=c&255;}
 lv_disp_flush_ready(display);
}
static void draw(lv_event_t* e){auto* ctx=lv_event_get_draw_ctx(e);auto* oldBuffer=ctx->buf_area;auto* oldClip=ctx->clip_area;
 if(clockPage){rectangularWatch(ctx,watches[watchFace],clockDate,clockValid);assert(ctx->buf_area==oldBuffer&&ctx->clip_area==oldClip&&watchArtUnit==0);}
 else{
  rectangularRadarField(ctx,2100);const auto p=radarPalette(radarTheme);
  panelText(ctx,"WI-FI + BLE / 6 SIGNALS",16,13,width-32,F12,p.text);
  panelText(ctx,"NEARBY / 3 DEVICES",16,38,width-32,F12,p.text);
  for(int i=0;i<6;++i){auto b=dragon::rectangularRadarLabel(i,width,height);panelBox(ctx,b.x,b.y,b.w,b.h,0x020c0c,p.ring,5);panelText(ctx,i%2?"Camera vendor\n-68 dBm":"Axon / TASER\n-55 dBm",b.x,b.y,b.w,&lv_font_montserrat_14,0xeaf9dd);}
  for(int i=0;i<12;++i){auto pt=dragon::rectangularRadarPoint(100+i*5,std::cos(i*.52f),std::sin(i*.52f),width,height);disc(ctx,pt.x,pt.y,5,i%2?0xffad68:0x60e4fa);}
  const char* labels[]={"TARGETS","TOOLS",LV_SYMBOL_VOLUME_MAX};
  for(unsigned i=0;i<3;++i){
   const auto b=dragon::rectangularRadarButton(i,width,height);
   panelBox(ctx,b.x,b.y,b.w,b.h,p.panel,p.ring,14);
   panelText(ctx,labels[i],b.x,b.y+(b.h-F16->line_height)/2,b.w,F16,p.text);
  }
 }
}
int main(int argc,char** argv){
 lv_init();
 { // Indexed artwork must retain palette color and alpha when transformed.
   std::vector<uint8_t> data(1026);data[2]=255;data[3]=255;data[4]=255;data[7]=128;data[1024]=0;data[1025]=1;
   lv_img_dsc_t indexed{};indexed.header.cf=LV_IMG_CF_INDEXED_8BIT;indexed.header.w=2;indexed.header.h=1;indexed.data=data.data();indexed.data_size=data.size();
   auto* decoded=rectangularScalableArt(&indexed,0);assert(decoded&&decoded->header.cf==LV_IMG_CF_TRUE_COLOR_ALPHA);
   assert(lv_img_buf_get_px_color(decoded,0,0,lv_color_black()).full==lv_color_make(255,0,0).full);
   assert(lv_img_buf_get_px_color(decoded,1,0,lv_color_black()).full==lv_color_make(0,0,255).full);
   assert(lv_img_buf_get_px_alpha(decoded,1,0)==128);
   const auto calls=heapCalls;assert(rectangularScalableArt(&indexed,0)==decoded&&heapCalls==calls);
   releaseRectangularClockArt();assert(liveHeapCalls==0);
   // A failed PSRAM allocation is tried again by a later draw (at most twice a second), not
   // only after the page changes; the tiles of the same pass do not retry it.
   failHeap=true;assert(!rectangularScalableArt(&indexed,0));failHeap=false;auto tries=heapTries;
   assert(!rectangularScalableArt(&indexed,0));lv_tick_inc(499);assert(!rectangularScalableArt(&indexed,0)&&heapTries==tries);
   lv_tick_inc(1);decoded=rectangularScalableArt(&indexed,0);assert(decoded&&lv_img_buf_get_px_alpha(decoded,1,0)==128&&heapTries==tries+1&&liveHeapCalls==1);
   assert(rectangularScalableArt(&indexed,0)==decoded&&heapTries==tries+1);
   failHeap=true;assert(!rectangularScalableArt(&indexed,1));lv_tick_inc(500);assert(!rectangularScalableArt(&indexed,1)&&heapTries==tries+3);failHeap=false;
   releaseRectangularClockArt();assert(liveHeapCalls==0);
 }
 const bool logosReady=prepareThemeLogos();assert(logosReady);width=std::atoi(argv[2]);height=std::atoi(argv[3]);pixels.resize(width*height*3);
 static std::vector<uint8_t> logoPixels(123*123*3);for(int y=0;y<123;++y)for(int x=0;x<123;++x){auto c=lv_color_hex((x/12+y/12)%2?0x68e2c1:0x72aaff);auto* p=&logoPixels[(y*123+x)*3];memcpy(p,&c,2);p[2]=(x>8&&x<114&&y>8&&y<114)?255:0;}
 personalLogo.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;personalLogo.header.w=personalLogo.header.h=123;personalLogo.data=logoPixels.data();personalLogo.data_size=logoPixels.size();
 static std::vector<lv_color_t> buffer(width*height);lv_disp_draw_buf_t buf;lv_disp_draw_buf_init(&buf,buffer.data(),nullptr,buffer.size());
 lv_disp_drv_t driver;lv_disp_drv_init(&driver);driver.hor_res=width;driver.ver_res=height;driver.draw_buf=&buf;driver.flush_cb=flush;auto* display=lv_disp_drv_register(&driver);
 auto* obj=lv_obj_create(lv_scr_act());lv_obj_remove_style_all(obj);lv_obj_set_size(obj,width,height);lv_obj_clear_flag(obj,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_event_cb(obj,draw,LV_EVENT_DRAW_MAIN,nullptr);
 for(int mode=std::min(width,height)<400?1:0;mode<2;++mode){clockPage=mode;unsigned count=mode?sizeof(watches)/sizeof(watches[0]):sizeof(radarPalettes)/sizeof(radarPalettes[0]);
  for(unsigned theme=0;theme<count;++theme){if(mode?!watches[theme].name:!dragon::uiThemeActive(theme))continue;watchFace=radarTheme=theme;printf("render %dx%d %s %u\n",width,height,mode?"clock":"radar",theme);fflush(stdout);
   labels.clear();display->driver->draw_buf->size=width*height;lv_obj_invalidate(obj);lv_refr_now(display);auto full=pixels;const auto allocations=heapCalls;
   if(mode&&(watches[theme].analog||theme==35))for(const auto& text:labels)assert(text.find(':')==std::string::npos);
   display->driver->draw_buf->size=width*32;lv_obj_invalidate(obj);lv_refr_now(display);assert(heapCalls==allocations);// RGB565 alpha rounding can differ by one level at a clipped stroke edge.
   unsigned differences=0;for(size_t n=0;n<pixels.size();n+=3){bool changed=false;for(int c=0;c<3;++c){const int delta=std::abs(int(pixels[n+c])-int(full[n+c]));assert(delta<=(c==1?4:8));changed|=delta!=0;}differences+=changed;}assert(differences<unsigned(width+height));
   char path[512];snprintf(path,sizeof(path),"%s/%dx%d-%s-%02u.ppm",argv[1],width,height,mode?"clock":"radar",theme);FILE* out=fopen(path,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",width,height);fwrite(pixels.data(),1,pixels.size(),out);fclose(out);
  }
 }
 clockPage=true;
 for(unsigned face=0;face<sizeof(watches)/sizeof(watches[0]);++face){
  if(!watches[face].name||(!watches[face].analog&&face!=35))continue;watchFace=face;
  for(int angle=0;angle<5;++angle){clockDate.hour=(angle%4)*3;clockDate.minute=(angle%4)*15;clockValid=angle!=4;labels.clear();
   display->driver->draw_buf->size=width*height;lv_obj_invalidate(obj);lv_refr_now(display);auto full=pixels;
   for(const auto& text:labels)assert(text.find(':')==std::string::npos);
   display->driver->draw_buf->size=width*32;lv_obj_invalidate(obj);lv_refr_now(display);
   for(size_t n=0;n<pixels.size();++n)assert(std::abs(int(pixels[n])-int(full[n]))<=(n%3==1?4:8));
  }
 }
 clockValid=true;clockDate={2026,12,4,10,10,36};watchFace=23;
 watchFrameAt=3600;lv_obj_invalidate(obj);lv_refr_now(display);auto nyanFrame=pixels;
 watchFrameAt=3800;lv_obj_invalidate(obj);lv_refr_now(display);assert(nyanFrame!=pixels);
 // Between seconds watchTick repaints exactly the faces whose panel drawing follows watchFrameAt.
 if(width==410&&height==502)for(unsigned face=0;face<sizeof(watches)/sizeof(watches[0]);++face){if(!watches[face].name)continue;watchFace=face;
  watchFrameAt=3000;lv_obj_invalidate(obj);lv_refr_now(display);const auto first=pixels;bool moved=false;
  for(uint32_t at=3100;at<4000&&!moved;at+=100){watchFrameAt=at;lv_obj_invalidate(obj);lv_refr_now(display);moved=pixels!=first;}
  if(moved!=panelFaceMoves(face))fprintf(stderr,"face %u moves=%u tick=%u\n",face,moved,panelFaceMoves(face));assert(moved==panelFaceMoves(face));
 }
 watchFrameAt=3900;
 clockPage=true;watchFace=dragon::PersonalWatchId;
 for(int option=0;option<5;++option){std::vector<unsigned char> previous;
  const int count=option==0?3:option==1?4:option==2?3:option==3?4:2;
  for(int value=0;value<count;++value){custom={};
   if(option==0)custom.layout=value;if(option==1)custom.hands=value;
   if(option==2){custom.font=value;custom.layout=2;}if(option==3)custom.markers=value;
   if(option==4)custom.flags=value?0:7;
   lv_obj_invalidate(obj);lv_refr_now(display);if(option==0&&value==1)assert(previous==pixels);else assert(previous.empty()||previous!=pixels);previous=pixels;
   char path[512];snprintf(path,sizeof(path),"%s/%dx%d-personal-%d-%d.ppm",argv[1],width,height,option,value);FILE* out=fopen(path,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",width,height);fwrite(pixels.data(),1,pixels.size(),out);fclose(out);
  }
 }
 clockPage=false;radarTheme=dragon::PersonalThemeId;std::vector<unsigned char> previous;
 for(unsigned sweep=0;sweep<3;++sweep){custom.sweep=sweep;lv_obj_invalidate(obj);lv_refr_now(display);assert(previous.empty()||previous!=pixels);previous=pixels;}
 puts("PASS native rectangular clocks and radar fields; full and 32-row tiles agree within one RGB565 level");
}
'''
(work/'render.cpp').write_text(source, encoding='utf-8')
zig = [sys.executable, '-m', 'ziglang']
(work/'esp_heap_caps.h').write_text('#pragma once\n#include <cstdlib>\ninline size_t heapCalls=0,liveHeapCalls=0,heapTries=0;inline bool failHeap=false;\n#define MALLOC_CAP_SPIRAM 0\n#define MALLOC_CAP_8BIT 0\ninline void* heap_caps_malloc(size_t n,int){++heapTries;if(failHeap)return nullptr;auto* p=malloc(n);if(p){++heapCalls;++liveHeapCalls;}return p;}\ninline void heap_caps_free(void* p){if(p){--liveHeapCalls;free(p);}}\n')
(work/'Arduino.h').write_text('#pragma once\nclass String;\n')
includes = ['-I'+str(p) for p in (work, native, lv, root/'firmware/include', root/'firmware/src')]
font = work/'watch-font.o'
subprocess.run(zig+['cc', '-DBOARD_WAVESHARE_206', '-DLV_CONF_INCLUDE_SIMPLE', *includes,
                   '-c', str(root/'firmware/src/watch_digits.c'), '-o', str(font)], check=True)
subprocess.run(zig+['cc', '-DBOARD_WAVESHARE_206', '-DLV_CONF_INCLUDE_SIMPLE', *includes, '-c', str(root/'firmware/src/ascii_fonts.c'), '-o', str(work/'ascii.o')], check=True)
exe = work/'render.exe'
subprocess.run(zig+['c++', '-DBOARD_WAVESHARE_206', '-DSCREEN_RES=410', '-std=c++17', '-UNDEBUG', '-O2', '-DLV_CONF_INCLUDE_SIMPLE', *includes,
                   str(work/'render.cpp'), str(font), str(root/'firmware/src/radar_logo.cpp'), str(root/'firmware/src/vlad_art.cpp'), str(work/'ascii.o'), str(library), '-o', str(exe)], check=True)
for width,height in ((410,502),(502,410),(240,280),(280,240),(320,320)):
    subprocess.run([str(exe),str(work),str(width),str(height)], check=True)
for path in work.glob('*.ppm'):
    Image.open(path).save(path.with_suffix('.png'))
print('Previews:', work)
