"""Host checks for Captain alerts and the production LVGL button navigation."""
import subprocess
import sys
from pathlib import Path

root=Path(__file__).resolve().parents[1]
work=root/'.work/chain-tests';work.mkdir(parents=True,exist_ok=True)
zig=[sys.executable,'-m','ziglang']
subprocess.run(zig+['c++','-std=c++17','-UNDEBUG','-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),str(root/'tests/chain_alert_policy_test.cpp'),'-o',str(work/'policy.exe')],check=True)
subprocess.run([str(work/'policy.exe')],check=True)
native=root/'.work/node-render/native'
if not (native/'liblvgl.a').exists():
    subprocess.run([sys.executable,str(root/'tools/render_node_screen.py')],check=True)
production=(root/'firmware/src/rotary_ui.cpp').read_text(encoding='utf-8').replace('#include "app.h"','#include "test_app.h"')
(work/'rotary_ui.cpp').write_text(production,encoding='utf-8')
(work/'test_app.h').write_text('''#pragma once
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <lvgl.h>
uint32_t now=0;
uint32_t millis(){return now;}
void uiKey(bool);
''',encoding='utf-8')
(work/'navigation.cpp').write_text(r'''
#define BOARD_CHAIN_CAPTAIN
#include <cassert>
#include "rotary_ui.cpp"
lv_obj_t* scope=nullptr;
bool node=false,wake=false,clockFace=false;
int clicked=0,backs=0,nodeClicks=0,nodeHolds=0,clockSteps=0;
const dragon::UiPalette& uiColors(){static dragon::UiPalette p{};return p;}
lv_obj_t* uiRotaryScope(){return scope;}
bool uiRotaryWake(){bool v=wake;wake=false;return v;}
bool uiRotaryNode(bool click,bool back){if(!node)return false;nodeClicks+=click;nodeHolds+=back;return true;}
bool uiCaptainInput(int steps,bool click,bool back){if(back){++backs;return true;}if(clockFace){clockSteps+=steps;return true;}return false;}
void uiKey(bool){++backs;}
void frame(int ms=200){now+=ms;lv_tick_inc(ms);rotaryUiLoop();lv_timer_handler();}
void click(){rotaryUiInput(0,true,false);frame();frame();}
lv_obj_t* button(int y){auto* b=lv_btn_create(scope);lv_obj_set_pos(b,10,y);lv_obj_set_size(b,190,35);lv_obj_add_event_cb(b,[](lv_event_t*){++clicked;},LV_EVENT_CLICKED,nullptr);return b;}
int main(){
 lv_init();static lv_color_t pixels[240*32];static lv_disp_draw_buf_t buf;
 lv_disp_draw_buf_init(&buf,pixels,nullptr,240*32);lv_disp_drv_t driver;lv_disp_drv_init(&driver);
 driver.hor_res=driver.ver_res=240;driver.draw_buf=&buf;driver.flush_cb=[](lv_disp_drv_t* d,const lv_area_t*,lv_color_t*){lv_disp_flush_ready(d);};lv_disp_drv_register(&driver);
 scope=lv_scr_act();auto* a=button(0);auto* b=button(50);auto* c=button(300);rotaryUiBegin();frame();
 auto* g=static_cast<lv_group_t*>(lv_obj_get_group(a));assert(g&&lv_group_get_focused(g)==a);
 rotaryUiInput(1,false,false);frame();assert(lv_group_get_focused(g)==b);
 rotaryUiInput(1,false,false);frame();assert(lv_group_get_focused(g)==c);
 frame();assert(lv_obj_get_scroll_y(scope)>0);
 rotaryUiInput(-1,false,false);frame();assert(lv_group_get_focused(g)==b);
 click();assert(clicked==1);frame();assert(clicked==1);
 rotaryUiInput(0,false,true);frame();assert(backs==1&&clicked==1);
 wake=true;rotaryUiInput(0,true,false);frame();frame();assert(clicked==1);
 auto* slider=lv_slider_create(scope);lv_obj_set_pos(slider,10,100);lv_obj_set_size(slider,180,20);lv_slider_set_range(slider,0,100);lv_slider_set_value(slider,50,LV_ANIM_OFF);frame();
 lv_group_focus_obj(slider);click();assert(lv_group_get_editing(g));
 rotaryUiInput(1,false,false);frame();assert(lv_slider_get_value(slider)>50);click();assert(!lv_group_get_editing(g));
 auto* roller=lv_roller_create(scope);lv_roller_set_options(roller,"Jan\nFeb\nMar",LV_ROLLER_MODE_NORMAL);frame();lv_group_focus_obj(roller);click();assert(lv_group_get_editing(g));rotaryUiInput(1,false,false);frame();assert(lv_roller_get_selected(roller)==1);click();assert(!lv_group_get_editing(g));
 auto* textarea=lv_textarea_create(scope);auto* keyboard=lv_keyboard_create(scope);lv_keyboard_set_textarea(keyboard,textarea);frame();assert(lv_obj_get_group(keyboard)==g);
 lv_group_focus_obj(keyboard);click();assert(lv_group_get_editing(g));
 for(int i=0;i<5;++i){rotaryUiInput(1,false,false);frame();}click();assert(strlen(lv_textarea_get_text(textarea))>0);
 auto* modal=lv_msgbox_create(nullptr,"Confirm","Keep data",nullptr,true);frame();assert(lv_group_get_obj_count(g)==1);lv_msgbox_close(modal);frame();
 node=true;rotaryUiInput(1,false,false);rotaryUiInput(0,true,false);rotaryUiInput(0,false,true);frame();assert(nodeClicks==1&&nodeHolds==1&&clicked==1);node=false;
 clockFace=true;rotaryUiInput(1,false,false);rotaryUiInput(-1,false,false);frame();assert(clockSteps==0&&clicked==1);
 puts("PASS Captain PREV/NEXT/OK navigation, one click, hold, wake, scrolling, sliders, date rollers, keyboard focus, modal scope, clock and node interception");
}
''',encoding='utf-8')
includes=['-I'+str(p) for p in (work,native,root/'hardware/spotpear/lib/lvgl',root/'firmware/include')]
subprocess.run(zig+['c++','-std=c++17','-UNDEBUG','-DLV_CONF_INCLUDE_SIMPLE',*includes,str(work/'navigation.cpp'),str(native/'liblvgl.a'),'-o',str(work/'navigation.exe')],check=True)
subprocess.run([str(work/'navigation.exe')],check=True)
