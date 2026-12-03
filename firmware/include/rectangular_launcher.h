#pragma once
#include <lvgl.h>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include "ui_palette.h"
#include "p4_launcher_art.h"

namespace dragon {
struct WatchApp {const char* name;const char* detail;int action;int artwork;unsigned group;};
// Native-size touch launcher; the icon language is shared with the P4.
class RectangularLauncher {
  lv_obj_t *surface=nullptr,*card=nullptr,*art=nullptr,*name=nullptr,*detail=nullptr,*position=nullptr;
  lv_obj_t* tabs[4]{};
  const WatchApp* apps=nullptr;unsigned count=0,index=0;
  unsigned remembered[4]{};
  UiPalette colors{};void (*open)(int)=nullptr;
  int phase=0,width=0,height=0;lv_point_t start{};
  bool tracking=false,dragged=false,awakeState=false;
  static RectangularLauncher* owner(lv_obj_t* obj){return static_cast<RectangularLauncher*>(lv_obj_get_user_data(obj));}
  static void motion(void* object,int32_t value){auto* s=owner(static_cast<lv_obj_t*>(object));s->phase=value;lv_obj_invalidate(s->art);}
  static void slide(void* object,int32_t value){lv_obj_set_style_translate_x(static_cast<lv_obj_t*>(object),value,0);}
  static lv_obj_t* text(lv_obj_t* parent,const char* value,int x,int y,int w,const lv_font_t* font,uint32_t ink){
    auto* o=lv_label_create(parent);lv_label_set_text(o,value);lv_obj_set_pos(o,x,y);lv_obj_set_width(o,w);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,lv_color_hex(ink),0);
    lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);lv_label_set_long_mode(o,LV_LABEL_LONG_WRAP);
    lv_obj_add_flag(o,LV_OBJ_FLAG_EVENT_BUBBLE);return o;
  }
  static void draw(lv_event_t* e){auto* o=lv_event_get_target(e);auto* s=owner(o);lv_area_t a;lv_obj_get_coords(o,&a);
    p4ui::IconPainter p{lv_event_get_draw_ctx(e),a.x1,a.y1,s->phase,lv_color_hex(s->colors.accent),lv_color_hex(s->colors.ink)};
    p.draw(s->apps[s->index].artwork);
  }
  void refresh(int direction){
    const auto& app=apps[index];remembered[app.group]=index;
    lv_label_set_text(name,app.name);lv_label_set_text(detail,app.detail);lv_obj_invalidate(art);
    unsigned number=0,total=0;for(unsigned i=0;i<count;++i)if(apps[i].group==app.group){++total;if(i<=index)++number;}
    char value[48];std::snprintf(value,sizeof(value),"%02u  /  %02u",number,total);lv_label_set_text(position,value);
    for(unsigned i=0;i<4;++i){lv_obj_set_style_bg_color(tabs[i],lv_color_hex(i==app.group?colors.accent:colors.surface),0);
      lv_obj_set_style_text_color(lv_obj_get_child(tabs[i],0),lv_color_hex(i==app.group?colors.onAccent:colors.muted),0);}
    lv_anim_del(card,slide);lv_obj_set_style_translate_x(card,0,0);
    if(direction){lv_anim_t a;lv_anim_init(&a);lv_anim_set_var(&a,card);lv_anim_set_exec_cb(&a,slide);
      lv_anim_set_values(&a,direction>0?36:-36,0);lv_anim_set_time(&a,180);lv_anim_set_path_cb(&a,lv_anim_path_ease_out);lv_anim_start(&a);}
  }
  static void gesture(lv_event_t* e){
    auto* s=static_cast<RectangularLauncher*>(lv_event_get_user_data(e));auto* input=lv_indev_get_act();if(!input)return;
    auto code=lv_event_get_code(e);lv_point_t point;lv_indev_get_point(input,&point);
    if(code==LV_EVENT_PRESSED){s->start=point;s->tracking=true;s->dragged=false;return;}
    if(code==LV_EVENT_PRESS_LOST){s->tracking=false;s->dragged=true;return;}
    if(!s->tracking||(code!=LV_EVENT_PRESSING&&code!=LV_EVENT_RELEASED))return;
    const int dx=point.x-s->start.x,dy=point.y-s->start.y;
    if(std::abs(dx)>s->width/6&&std::abs(dx)>std::abs(dy)){
      s->tracking=false;s->dragged=true;lv_indev_wait_release(input);s->turn(dx<0?1:-1);
    }else if(s->start.y>=s->height*2/3&&dy<-s->height/6&&-dy>std::abs(dx)){
      s->tracking=false;s->dragged=true;lv_indev_wait_release(input);if(s->open)s->open(133);
    }else if(code==LV_EVENT_RELEASED)s->tracking=false;
  }
public:
  unsigned current()const{return index;}
  int currentAction()const{return apps&&count?apps[index].action:0;}
  void forget(){surface=card=art=name=detail=position=nullptr;tracking=dragged=awakeState=false;}
  void awake(bool on){if(!card||awakeState==on)return;awakeState=on;lv_anim_del(card,motion);if(!on)return;
    lv_anim_t a;lv_anim_init(&a);lv_anim_set_var(&a,card);lv_anim_set_exec_cb(&a,motion);lv_anim_set_values(&a,0,359);
    lv_anim_set_time(&a,6000);lv_anim_set_repeat_count(&a,LV_ANIM_REPEAT_INFINITE);lv_anim_start(&a);
  }
  void group(unsigned group){if(!card||group>=4)return;unsigned next=remembered[group];
    if(next>=count||apps[next].group!=group){for(next=0;next<count&&apps[next].group!=group;++next){}}
    if(next<count){index=next;refresh(0);}}
  void turn(int direction){if(!card||!count)return;index=unsigned((int(index)+direction+count)%count);refresh(direction);}
  void activate(){if(card&&!dragged&&open)open(apps[index].action);}
  void create(lv_obj_t* parent,const UiPalette& palette,const WatchApp* entries,unsigned size,void (*selected)(int)){
    apps=entries;count=size;colors=palette;open=selected;if(index>=count)index=0;
    width=lv_disp_get_hor_res(nullptr);height=lv_disp_get_ver_res(nullptr);const bool wide=width>height;
    surface=lv_obj_create(parent);lv_obj_remove_style_all(surface);lv_obj_set_size(surface,width,height);
    lv_obj_add_flag(surface,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_PRESS_LOCK);lv_obj_clear_flag(surface,LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(surface,gesture,LV_EVENT_ALL,this);
    text(surface,"COMMAND",0,wide?16:28,width,&lv_font_montserrat_20,colors.ink);
    static const char* groups[]={"RECON","TOOLS","WATCH","SYSTEM"};
    const int margin=18,gap=6,tabWidth=(width-2*margin-3*gap)/4;
    for(unsigned i=0;i<4;++i){auto* b=lv_btn_create(surface);tabs[i]=b;lv_obj_set_pos(b,margin+i*(tabWidth+gap),wide?50:66);lv_obj_set_size(b,tabWidth,40);
      lv_obj_set_style_radius(b,14,0);lv_obj_set_style_border_width(b,0,0);lv_obj_set_style_shadow_width(b,0,0);lv_obj_set_style_pad_all(b,0,0);
      auto* caption=text(b,groups[i],0,0,tabWidth,&lv_font_montserrat_14,colors.ink);lv_obj_center(caption);
      lv_obj_add_flag(b,LV_OBJ_FLAG_EVENT_BUBBLE);lv_obj_set_user_data(b,this);
      lv_obj_add_event_cb(b,[](lv_event_t* e){auto* b=lv_event_get_target(e);auto* s=owner(b);if(s->dragged)return;for(unsigned i=0;i<4;++i)if(s->tabs[i]==b)s->group(i);},LV_EVENT_CLICKED,nullptr);
    }
    const int cardY=wide?106:130,cardHeight=wide?height-178:height-230;
    card=lv_btn_create(surface);lv_obj_set_user_data(card,this);lv_obj_set_pos(card,margin+20,cardY);lv_obj_set_size(card,width-2*(margin+20),cardHeight);
    lv_obj_set_style_bg_color(card,lv_color_hex(colors.surface),0);lv_obj_set_style_radius(card,30,0);
    lv_obj_set_style_border_color(card,lv_color_hex(colors.accent),0);lv_obj_set_style_border_width(card,1,0);
    lv_obj_set_style_shadow_color(card,lv_color_hex(colors.accent),0);lv_obj_set_style_shadow_width(card,20,0);lv_obj_set_style_shadow_opa(card,40,0);
    lv_obj_set_style_pad_all(card,0,0);lv_obj_add_flag(card,LV_OBJ_FLAG_EVENT_BUBBLE|LV_OBJ_FLAG_PRESS_LOCK);
    lv_obj_clear_flag(card,LV_OBJ_FLAG_SCROLLABLE);
    art=lv_obj_create(card);lv_obj_remove_style_all(art);lv_obj_set_size(art,120,120);lv_obj_set_user_data(art,this);
    lv_obj_clear_flag(art,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(art,LV_OBJ_FLAG_EVENT_BUBBLE);
    if(wide)lv_obj_align(art,LV_ALIGN_LEFT_MID,18,0);else lv_obj_align(art,LV_ALIGN_TOP_MID,0,16);
    lv_obj_add_event_cb(art,draw,LV_EVENT_DRAW_MAIN,nullptr);
    const int textX=wide?145:16,textW=width-2*(margin+20)-textX-16;
    name=text(card,"",textX,wide?52:146,textW,&lv_font_montserrat_26,colors.ink);
    detail=text(card,"",textX,wide?99:190,textW,&lv_font_montserrat_16,colors.muted);
    lv_obj_add_event_cb(card,[](lv_event_t* e){owner(lv_event_get_target(e))->activate();},LV_EVENT_CLICKED,nullptr);
    position=text(surface,"",0,height-78,width,&lv_font_montserrat_14,colors.accent);
    text(surface,"SWIPE TO BROWSE  /  TAP TO OPEN",0,height-52,width,&lv_font_montserrat_14,colors.muted);
    auto* home=lv_btn_create(surface);lv_obj_remove_style_all(home);lv_obj_set_size(home,120,22);lv_obj_align(home,LV_ALIGN_BOTTOM_MID,0,-5);
    lv_obj_add_flag(home,LV_OBJ_FLAG_EVENT_BUBBLE);lv_obj_set_user_data(home,this);
    auto* bar=lv_obj_create(home);lv_obj_remove_style_all(bar);lv_obj_set_size(bar,70,4);lv_obj_center(bar);lv_obj_set_style_bg_opa(bar,LV_OPA_COVER,0);lv_obj_set_style_bg_color(bar,lv_color_hex(colors.muted),0);lv_obj_set_style_radius(bar,2,0);lv_obj_clear_flag(bar,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(home,[](lv_event_t* e){auto* s=owner(lv_event_get_target(e));if(!s->dragged&&s->open)s->open(133);},LV_EVENT_CLICKED,nullptr);
    refresh(0);awake(true);
  }
};
}
