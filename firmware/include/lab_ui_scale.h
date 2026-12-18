#pragma once
#include "board_pins.h"
#include <lvgl.h>
#include <algorithm>
namespace dragon::labui {
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
// The rectangular panel uses the space otherwise left outside a round bezel.
inline int px(int n){return n*SCREEN_RES/400;}
inline int logical(int n){return (n*400+SCREEN_RES-1)/SCREEN_RES;}
inline int rootY(lv_obj_t*,int y){return px(y);}
inline void size(lv_obj_t* o,int w,int h){lv_obj_set_size(o,px(w),px(h));}
inline void pos(lv_obj_t* o,int x,int y){
 if(lv_obj_get_parent(o)==lv_scr_act())x=std::max(0,x-33);
 lv_obj_set_pos(o,px(x),px(y));
}

#else
inline int panelWidth(){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  return lv_disp_get_hor_res(nullptr);
#else
  return SCREEN_RES;
#endif
}
inline int px(int n){return n*panelWidth()/466;}
inline int logical(int n){return (n*466+panelWidth()-1)/panelWidth();}
inline int rootY(lv_obj_t* o,int y){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(lv_obj_get_parent(o)==lv_scr_act())return y*lv_disp_get_ver_res(nullptr)/466;
#endif
  return px(y);
}
inline void pos(lv_obj_t* o,int x,int y){lv_obj_set_pos(o,px(x),rootY(o,y));}
inline void size(lv_obj_t* o,int w,int h){lv_obj_set_size(o,px(w),rootY(o,h));}
#endif
inline void width(lv_obj_t* o,int w){lv_obj_set_width(o,px(w));}
inline void height(lv_obj_t* o,int h){lv_obj_set_height(o,rootY(o,h));}
#if (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
inline const lv_font_t* font14(){return &lv_font_montserrat_12;}
inline const lv_font_t* font16(){return &lv_font_montserrat_14;}
inline const lv_font_t* font18(){return &lv_font_montserrat_14;}
inline const lv_font_t* font26(){return &lv_font_montserrat_18;}
#elif defined(BOARD_XIAO_ROUND)
inline const lv_font_t* font14(){return &lv_font_montserrat_8;}
inline const lv_font_t* font16(){return &lv_font_montserrat_10;}
inline const lv_font_t* font18(){return &lv_font_montserrat_10;}
inline const lv_font_t* font26(){return &lv_font_montserrat_14;}
#elif defined(BOARD_WATCHER) || defined(BOARD_LILYGO_175) || defined(BOARD_WAVESHARE_143C) || defined(BOARD_AMOLED_175C) || (defined(BOARD_AMOLED_175) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))) || defined(BOARD_STOPWATCH) || defined(BOARD_CROWPANEL_21) || defined(BOARD_WAVESHARE_P4_KNOB)
inline const lv_font_t* font14(){return &lv_font_montserrat_14;}
inline const lv_font_t* font16(){return &lv_font_montserrat_16;}
inline const lv_font_t* font18(){return &lv_font_montserrat_18;}
inline const lv_font_t* font26(){return &lv_font_montserrat_26;}
#else
inline const lv_font_t* font14(){return &lv_font_montserrat_10;}
inline const lv_font_t* font16(){return &lv_font_montserrat_12;}
inline const lv_font_t* font18(){return &lv_font_montserrat_14;}
inline const lv_font_t* font26(){return &lv_font_montserrat_20;}
#endif
}
