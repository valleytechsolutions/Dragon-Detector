#include "rectangular_clock_layout.h"
#include "dino_runner.h"
#include <esp_heap_caps.h>

extern lv_img_dsc_t rect_clock_valleytech,rect_clock_marauder,rect_clock_biscuit,rect_clock_toool;
extern lv_img_dsc_t boot_dragon_logo,watch_logo_church,watch_logo_ci,watch_logo_mcnally,watch_logo_lpl;
extern lv_img_dsc_t watch_logo_awok,watch_logo_baph,watch_logo_wdgwars,watch_logo_n3rdsec;
extern lv_img_dsc_t watch_logo_halehound_splash,watch_logo_waveshare,watch_logo_m5stack,watch_logo_lab5;
extern lv_img_dsc_t watch_logo_sasquach,watch_logo_nyan,watch_logo_dmac,watch_logo_seeed;
extern lv_img_dsc_t watch_skull_dagnazty,watch_skull_dagnazty_dark,watch_logo_deflock;
extern lv_img_dsc_t watch_logo_ghostbusters,watch_logo_lpu,watch_logo_hackazillarex,watch_logo_m33k;
extern lv_img_dsc_t watch_logo_capsule,watch_logo_sparrows,watch_logo_dzaz,watch_logo_can_commander;
extern lv_img_dsc_t watch_logo_ogg,watch_logo_xombi,watch_logo_muldersrevenge,watch_logo_mitm;
extern lv_img_dsc_t watch_logo_vp,watch_logo_argyle,watch_logo_llt,watch_logo_moki,watch_logo_delta44;
extern lv_img_dsc_t watch_lock_vp,watch_dial_dagnazty,watch_dial_dagnazty_dark;
extern lv_img_dsc_t watch_dial_delta44,radar_logo_llt;
const lv_img_dsc_t* vladPortraitImage();

static const lv_img_dsc_t* rectangularClockArtwork(unsigned face){
  switch(face){
    case 0:return &boot_dragon_logo;case 1:return &rect_clock_valleytech;
    case 2:return &rect_clock_marauder;case 8:return &rect_clock_biscuit;
    case 9:case 11:return &rect_clock_toool;case 10:return &watch_logo_church;
    case 12:return &watch_logo_ci;case 13:return &watch_logo_awok;
    case 14:return &watch_logo_baph;case 15:return &watch_logo_wdgwars;
    case 17:return &watch_logo_n3rdsec;case 18:return &watch_logo_halehound_splash;
    case 19:return &watch_logo_waveshare;case 20:return &watch_logo_m5stack;
    case 21:return &watch_logo_lab5;case 22:return &watch_logo_sasquach;
    case 23:return &watch_logo_nyan;case 24:return &watch_logo_dmac;
    case 25:return &watch_logo_seeed;case 26:case 50:return &watch_skull_dagnazty;
    case 28:return &watch_logo_deflock;case 29:return &watch_logo_lpl;
    case 30:return &watch_logo_ghostbusters;case 31:return &watch_logo_lpu;
    case 32:return &watch_logo_hackazillarex;case 33:return &watch_logo_m33k;
    case 34:return &watch_logo_capsule;case 35:return &watch_logo_sparrows;
    case 36:return &watch_logo_dzaz;case 37:return personalThemeLogo(true);
    case 38:return &watch_logo_can_commander;case 39:return &watch_logo_ogg;
    case 40:return &watch_logo_xombi;case 41:return &watch_logo_muldersrevenge;
    case 42:return &watch_logo_mitm;case 44:return &watch_logo_vp;
    case 45:return &watch_logo_argyle;case 46:return &radar_logo_llt;
    case 47:return &watch_logo_moki;case 48:return &watch_dial_delta44;
    case 49:case 51:return &watch_skull_dagnazty_dark;
    case dragon::VladWatch:return vladPortraitImage();
    default:return nullptr;
  }
}

// LVGL cannot transform indexed images. Cache only the two visible artworks in PSRAM.
struct RectangularArtCache {
  const lv_img_dsc_t* source=nullptr;
  const uint8_t* sourceData=nullptr;
  lv_img_dsc_t image{};
  uint8_t* pixels=nullptr;
  uint32_t failedAt=0; // LVGL tick of a failed allocation for source
};
static RectangularArtCache rectangularArtCache[2];
static void releaseRectangularClockArt(){
  for(auto& cache:rectangularArtCache){
    lv_img_cache_invalidate_src(&cache.image);
    heap_caps_free(cache.pixels);cache={};
  }
}
static const lv_img_dsc_t* rectangularScalableArt(const lv_img_dsc_t* source,unsigned slot){
  if(!source||!source->data)return nullptr;
  if(source->header.cf<LV_IMG_CF_INDEXED_1BIT||source->header.cf>LV_IMG_CF_INDEXED_8BIT)return source;
  auto& cache=rectangularArtCache[slot%2];
  // After a failed PSRAM allocation the art is blank only until a later draw tries again,
  // at most twice a second rather than in every 32-row tile.
  if(cache.source==source&&cache.sourceData==source->data&&(cache.pixels||lv_tick_elaps(cache.failedAt)<500))return cache.pixels?&cache.image:nullptr;
  lv_img_cache_invalidate_src(&cache.image);heap_caps_free(cache.pixels);cache={};
  cache.source=source;cache.sourceData=source->data;
  const size_t size=size_t(source->header.w)*source->header.h*LV_IMG_PX_SIZE_ALPHA_BYTE;
  cache.pixels=(uint8_t*)heap_caps_malloc(size,MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  if(!cache.pixels){cache.failedAt=lv_tick_get();return nullptr;}
  cache.image.header=source->header;cache.image.header.cf=LV_IMG_CF_TRUE_COLOR_ALPHA;
  cache.image.data_size=size;cache.image.data=cache.pixels;
  for(unsigned y=0;y<source->header.h;++y)for(unsigned x=0;x<source->header.w;++x){
    const auto index=lv_img_buf_get_px_color(source,x,y,lv_color_black()).full;
    const uint8_t* entry=source->data+index*4;
    lv_img_buf_set_px_color(&cache.image,x,y,lv_color_make(entry[2],entry[1],entry[0]));
    lv_img_buf_set_px_alpha(&cache.image,x,y,entry[3]);
  }
  return &cache.image;
}
static void rectangularArt(lv_draw_ctx_t* ctx,const lv_img_dsc_t* source,dragon::PanelBox box,
                           unsigned slot=0,int opacity=255,uint32_t tint=0,bool recolor=false,bool circular=false){
  const auto* image=rectangularScalableArt(source,slot);if(!image)return;
  const auto fit=dragon::fitPanelArtwork(box,image->header.w,image->header.h);
  if(!fit.w||!fit.h)return;
  lv_draw_img_dsc_t d;lv_draw_img_dsc_init(&d);d.pivot={0,0};
  d.zoom=std::max(1,fit.w*256/int(image->header.w));d.antialias=true;d.opa=opacity;
  if(recolor){d.recolor=color(tint);d.recolor_opa=LV_OPA_COVER;}
  lv_area_t bounds{lv_coord_t(fit.x),lv_coord_t(fit.y),lv_coord_t(fit.x+image->header.w-1),lv_coord_t(fit.y+image->header.h-1)};
  lv_draw_mask_radius_param_t mask;int16_t maskId=-1;
  if(circular){lv_area_t a{lv_coord_t(fit.x),lv_coord_t(fit.y),lv_coord_t(fit.x+fit.w-1),lv_coord_t(fit.y+fit.h-1)};
    lv_draw_mask_radius_init(&mask,&a,LV_RADIUS_CIRCLE,false);maskId=lv_draw_mask_add(&mask,nullptr);}
  lv_draw_img(ctx,&d,&bounds,image);
  if(circular){if(maskId>=0)lv_draw_mask_remove_id(maskId);lv_draw_mask_free_param(&mask);}
}
static const lv_font_t* rectangularFont(int width,bool small=false){
  return small?(width<300?&lv_font_montserrat_14:&lv_font_montserrat_16)
              :(width<300?&lv_font_montserrat_16:&lv_font_montserrat_20);
}
static void rectangularText(lv_draw_ctx_t* ctx,const char* text,dragon::PanelBox box,const lv_font_t* font,uint32_t ink){
  if(box.w<=0||box.h<=0)return;
  lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);d.font=font;d.color=color(ink);d.align=LV_TEXT_ALIGN_CENTER;
  d.flag=LV_TEXT_FLAG_FIT;
  lv_area_t a{lv_coord_t(box.x),lv_coord_t(box.y),lv_coord_t(box.x+box.w-1),lv_coord_t(box.y+box.h-1)};
  const auto* old=ctx->clip_area;lv_area_t clip;
  if(_lv_area_intersect(&clip,old,&a)){ctx->clip_area=&clip;lv_draw_label(ctx,&d,&a,text,nullptr);ctx->clip_area=old;}
}
static void rectangularFrame(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p){
  const int m=l.margin/2,r=l.compact?14:24;
  panelBox(ctx,m,m,l.width-m*2,l.height-m*2,p.bg,p.muted,r);
  const int length=l.unit/12;
  for(int side:{-1,1}){const int x=side<0?l.margin:l.width-l.margin;
    line(ctx,x,l.margin+r,x,l.margin+r+length,p.accent,2);
    line(ctx,x,l.height-l.margin-r,x,l.height-l.margin-r-length,p.accent,2);}
}
static void rectangularDino(lv_draw_ctx_t* ctx,dragon::PanelBox box,uint32_t tick,uint32_t ink,uint32_t muted){
  const auto f=dragon::dinoRunner(tick);const float s=box.w/300.f;
  const int ground=box.y+box.h-3,x=box.x+box.w/4,y=ground-std::min(int(f.lift*s),std::max(0,box.h-int(40*s)));
  auto pixel=[&](int dx,int dy,int w,int h,uint32_t c){panelBox(ctx,x+int(dx*s),y+int(dy*s),std::max(1,int(w*s)),std::max(1,int(h*s)),c,c,0);};
  line(ctx,box.x,ground,box.x+box.w,ground,muted);
  pixel(5,-25,13,15,ink);pixel(10,-37,20,17,ink);pixel(-4,-19,15,12,ink);pixel(-10,-24,7,10,ink);
  pixel(24,-34,3,3,0x000000);pixel(19,-15,10,3,ink);
  pixel(f.leg?1:7,-8,4,8,ink);pixel(f.leg?11:1,-8,4,5,ink);
  const int cactus=box.x+int(f.cactusX*box.w/360.f);
  line(ctx,cactus,ground,cactus,ground-int(24*s),ink,std::max(2,int(4*s)));
  line(ctx,cactus-int(7*s),ground-int(11*s),cactus+int(7*s),ground-int(11*s),ink,3);
  for(int side:{-1,1})line(ctx,cactus+side*int(7*s),ground-int(11*s),cactus+side*int(7*s),ground-int(20*s),ink,3);
}
