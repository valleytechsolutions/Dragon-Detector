// Node screen for BISCUIT NODE and JCMK Node, shared by the full and Lite UIs.
// Original Dragon Detector layout; the logos are supplied artwork (CREDITS.md).
#include "node_ui.h"
#include "node_mode.h"
#include "board_pins.h"
#include <Arduino.h>
#include <math.h>
#include <algorithm>

extern const lv_img_dsc_t node_logo_biscuit;
extern const lv_img_dsc_t node_logo_jcmk;

namespace {
using dragon::node::Core;
using dragon::node::Phase;

// Panel classes, matching the font sets in lv_conf.h.
#if (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
const lv_font_t* const NameFont=&lv_font_montserrat_18;
const lv_font_t* const StatusFont=&lv_font_montserrat_12;
const lv_font_t* const CountFont=&lv_font_montserrat_28;
const lv_font_t* const SmallFont=&lv_font_montserrat_12;
#elif defined(BOARD_XIAO_ROUND) || defined(BOARD_RADAR_LITE)
const lv_font_t* const NameFont=&lv_font_montserrat_14;
const lv_font_t* const StatusFont=&lv_font_montserrat_10;
const lv_font_t* const CountFont=&lv_font_montserrat_22;
const lv_font_t* const SmallFont=&lv_font_montserrat_10;
#elif defined(BOARD_WATCHER) || defined(BOARD_LILYGO_175) || defined(BOARD_WAVESHARE_143C) || defined(BOARD_AMOLED_175C) || (defined(BOARD_AMOLED_175) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))) || defined(BOARD_STOPWATCH) || defined(BOARD_CROWPANEL_21) || defined(BOARD_WAVESHARE_P4_KNOB)
const lv_font_t* const NameFont=&lv_font_montserrat_26;
const lv_font_t* const StatusFont=&lv_font_montserrat_16;
const lv_font_t* const CountFont=&lv_font_montserrat_48;
const lv_font_t* const SmallFont=&lv_font_montserrat_14;
#else
const lv_font_t* const NameFont=&lv_font_montserrat_20;
const lv_font_t* const StatusFont=&lv_font_montserrat_14;
const lv_font_t* const CountFont=&lv_font_montserrat_40;
const lv_font_t* const SmallFont=&lv_font_montserrat_12;
#endif

// Row tops in 466 units (the logo row is its centre). The 240 px panels use
// fonts that are large for their size, so their rows sit closer together and
// clear of the lower curve of the glass.
struct Rows{int16_t name,status,logo,count,label,stats,button,hint;};
#if (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
constexpr Rows Row={40,88,202,290,346,377,411,414};
#elif defined(BOARD_XIAO_ROUND) || defined(BOARD_RADAR_LITE)
constexpr Rows Row={58,93,208,295,339,363,394,392};
#elif defined(BOARD_WATCHER)
constexpr Rows Row={56,96,203,285,350,374,404,412};  // 466 fonts on a 412 px panel
#else
constexpr Rows Row={56,96,208,296,350,374,404,412};
#endif

constexpr uint32_t Black=0x000000,White=0xffffff,Muted=0x8b9099,Track=0x1c1f24;
constexpr uint32_t Linked=0x34d07a,Searching=0xffb020,Problem=0xff5a52,ButtonFill=0x17191d,ButtonEdge=0x3a3f47;
constexpr uint32_t ConfirmMs=3000,HoldConfirmMs=5000,ConfirmGapMs=500,HintMs=3000,DriftMs=60000,RefreshMs=200;
// Small orbit that moves the text, logo and EXIT a few pixels every minute (AMOLED wear).
constexpr int8_t Drift[][2]={{0,0},{2,-2},{-2,2},{2,2},{-2,-2},{0,3},{0,-3},{3,0},{-3,0}};
// Rim marker: a short arc on the track, in its own small object, so a move only
// redraws two small patches of the rim. While searching it orbits once every 9 s.
constexpr int16_t MarkerSpan=16;
constexpr uint32_t OrbitMsPerDegree=25;

struct Widgets {
  lv_obj_t *screen,*content,*ring,*marker,*name,*status,*logo,*count,*countLabel,*stats,*button,*buttonText,*hint;
} w{};
NodeScreenOptions options;
NodeKind shownKind=NodeKind::None;
float scale=1;
lv_coord_t panel=466,markerRadius=228,markerWidth=5;
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
lv_coord_t panelHeight=SCREEN_HEIGHT;
int rowY(int y){return y*panelHeight/466;}
#else
int rowY(int y);
#endif
uint32_t refreshedAt=0,driftAt=0,armedAt=0,armedWindow=ConfirmMs,hintAt=0,requestAt=0;  // requestAt: the last exit request, counted or not
unsigned driftStep=0;
bool armed=false,leaving=false,hinting=false;
char lastStatus[64]="",lastCount[16]="",lastStats[64]="";
uint32_t lastColor=0;
int16_t markerAt=-1;         // marker centre, degrees clockwise from the top; -1 before the first
uint8_t scannedChannel=0;    // last channel scanned while linked; 0 before the first

int nativeWidth=0,nativeHeight=0;
int px(int units){return int(units*scale+(units>=0?.5f:-.5f));}
#if !defined(BOARD_WAVESHARE_C5_169) && !defined(BOARD_CHAIN_CAPTAIN)
int rowY(int y){return px(y);}
#endif
// Width the round glass leaves for a row spanning top..top+height, inside the
// ring with a small gap and room for the burn-in drift.
lv_coord_t room(int top,int height){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  return nativeWidth-px(32);
#endif
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  return panel-22;
#else
  const float r=panel/2.f,inner=r-px(16);
  const float above=r-top,below=top+height-r;
  const float d=above>below?above:below;
  if(d<=0)return lv_coord_t(2*inner);
  return d>=inner?0:lv_coord_t(2*sqrtf(inner*inner-d*d));
#endif
}
// One line of centred text, as wide as the glass allows at that height.
lv_obj_t* text(lv_obj_t* parent,const lv_font_t* font,uint32_t color,int y,int width){
  auto* l=lv_label_create(parent);
  lv_obj_set_style_text_font(l,font,0);lv_obj_set_style_text_color(l,lv_color_hex(color),0);
  lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);
  const lv_coord_t line=lv_font_get_line_height(font),fit=room(rowY(y),line);
  lv_label_set_long_mode(l,LV_LABEL_LONG_DOT);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  lv_obj_set_size(l,fit,line);
#else
  lv_obj_set_size(l,px(width)<fit?px(width):fit,line);
#endif
  #if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_align(l,LV_ALIGN_TOP_MID,0,y*nativeHeight/466);
#else
  lv_obj_align(l,LV_ALIGN_TOP_MID,0,rowY(y));
#endif
  lv_label_set_text(l,"");
  return l;
}
// True when value fits the label on one line.
bool fits(lv_obj_t* label,const char* value){
  lv_point_t size;
  lv_txt_get_size(&size,value,lv_obj_get_style_text_font(label,0),lv_obj_get_style_text_letter_space(label,0),0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
  return size.x<=lv_obj_get_style_width(label,LV_PART_MAIN);
}
void thousands(char* out,size_t size,uint32_t value){
  char digits[12];const int n=snprintf(digits,sizeof(digits),"%lu",(unsigned long)value);
  size_t at=0;
  for(int i=0;i<n&&at+1<size;++i){
    if(i&&(n-i)%3==0&&at+2<size)out[at++]=',';
    out[at++]=digits[i];
  }
  out[at]=0;
}
void setText(lv_obj_t* label,char* last,size_t size,const char* value){
  if(!label||!strcmp(last,value))return;
  snprintf(last,size,"%s",value);lv_label_set_text(label,value);
}
// EXIT or CONFIRM colours, also while pressed: the theme's pressed style would
// otherwise swap in its own fill under the white label.
void paintButton(bool on){
  const lv_style_selector_t states[]={LV_STATE_DEFAULT,LV_STATE_PRESSED};
  for(const lv_style_selector_t state:states){
    lv_obj_set_style_bg_color(w.button,lv_color_hex(on?Problem:ButtonFill),state);
    lv_obj_set_style_border_color(w.button,lv_color_hex(on?Problem:ButtonEdge),state);
  }
}
void arm(bool on){
  armed=on;armedAt=millis();if(on)hinting=false;
  if(!w.button)return;
  paintButton(on);lv_label_set_text(w.buttonText,on?"CONFIRM":"EXIT");
  lastStatus[0]=0;           // the status line explains the second press
}
void pressed(lv_event_t*){Serial.println("NODE_EXIT_PRESS source=screen");nodeScreenExitPress();}
// The marker's arc, drawn around the panel centre inside its own small box.
void drawMarker(lv_event_t* e){
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  {lv_area_t a;lv_obj_get_coords(lv_event_get_target(e),&a);lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=lv_color_hex(lastColor);d.radius=2;lv_draw_rect(lv_event_get_draw_ctx(e),&d,&a);return;}
#endif
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  lv_area_t area;
  lv_obj_get_coords(lv_event_get_target(e),&area);
  lv_draw_rect_dsc_t light;
  lv_draw_rect_dsc_init(&light);
  light.bg_color=lv_color_hex(lastColor);
  lv_draw_rect(lv_event_get_draw_ctx(e),&light,&area);
#else
  lv_area_t s;lv_obj_get_coords(lv_obj_get_parent(lv_event_get_target(e)),&s);
  const lv_point_t centre{lv_coord_t((s.x1+s.x2+1)/2),lv_coord_t((s.y1+s.y2+1)/2)};
  lv_draw_arc_dsc_t d;lv_draw_arc_dsc_init(&d);d.color=lv_color_hex(lastColor);d.width=markerWidth;d.rounded=1;
  // lv_draw_arc counts from 3 o'clock; markerAt counts from 12.
  lv_draw_arc(lv_event_get_draw_ctx(e),&d,&centre,markerRadius,uint16_t((markerAt+270+360-MarkerSpan/2)%360),uint16_t((markerAt+270+MarkerSpan/2)%360));
#endif
}
// Moves the marker; its box covers the stroke, the round caps and the anti-aliasing.
void placeMarker(int16_t middle){
  middle=int16_t((middle%360+360)%360);
  if(middle==markerAt)return;
  markerAt=middle;
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_set_pos(w.marker,px(18)+middle*(nativeWidth-px(76))/359,nativeHeight-px(17));lv_obj_set_size(w.marker,px(40),px(4));return;
#endif
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  constexpr int inset=10,width=29;
  lv_obj_set_pos(w.marker,inset+middle*(panel-2*inset-width)/359,panelHeight-9);
  lv_obj_set_size(w.marker,width,3);
#else
  const float centre=panel/2-.5f,line=markerRadius-markerWidth/2.f,pad=markerWidth/2.f+2;
  float x1=1e9f,y1=1e9f,x2=-1e9f,y2=-1e9f;
  for(int a=-MarkerSpan/2;a<=MarkerSpan/2;a+=2){
    const float r=(middle+a)*.0174532925f,x=centre+line*sinf(r)+(nativeWidth-panel)/2.f,y=centre-line*cosf(r)+(nativeHeight-panel)/2.f;
    x1=fminf(x1,x);x2=fmaxf(x2,x);y1=fminf(y1,y);y2=fmaxf(y2,y);
  }
  const lv_coord_t left=lv_coord_t(floorf(x1-pad)),top=lv_coord_t(floorf(y1-pad));
  lv_obj_set_pos(w.marker,left,top);lv_obj_set_size(w.marker,lv_coord_t(ceilf(x2+pad))-left+1,lv_coord_t(ceilf(y2+pad))-top+1);
#endif
}

// The link state in a few words, longest wording first, and its colour.
uint8_t describe(const char* (&out)[3],uint32_t& color){
  const auto& s=nodeStatus();
  const bool biscuitNode=shownKind==NodeKind::Biscuit;
  if(armed){
    out[0]=options.confirmHint?options.confirmHint:w.button?"TAP CONFIRM TO LEAVE":"PRESS AGAIN TO LEAVE";color=Problem;return 1;
  }
  // A short key press: how to leave, for a moment.
  if(hinting){
    color=White;
    out[0]=options.keyHint?options.keyHint:w.button?"TAP EXIT TO LEAVE":"HOLD BUTTON TO EXIT";
    out[1]=options.keyHintShort?options.keyHintShort:w.button?"TAP EXIT":"HOLD TO EXIT";return 2;
  }
  // A Biscuit gives its nodes a role when a wardrive starts; until then the node waits.
  if(s.linked&&s.waiting){color=Linked;out[0]="WAITING FOR WARDRIVE";out[1]="WAITING FOR DRIVE";out[2]="WAITING";return 3;}
  if(s.linked){
    color=Linked;
    if(s.broadcast){out[0]="LINKED (BROADCAST)";return 1;}
    out[0]=s.core==Core::Piglet?"LINKED TO PIGLET CORE":biscuitNode?"LINKED TO BISCUIT":"LINKED TO CORE";
    out[1]="LINKED";return 2;
  }
  // A core this node cannot join answered: what to change, one step at a time.
  color=Problem;
  switch(s.other){
    case Core::BiscuitSecure:
      if(biscuitNode){out[0]="SET BISCUIT TO EXTENDED MODE";out[1]="BISCUIT: SET EXTENDED MODE";out[2]="USE EXTENDED MODE";return 3;}
      [[fallthrough]];           // JCMK Node: the right node first; BISCUIT NODE then asks for Extended mode
    case Core::Biscuit:if(biscuitNode)break;out[0]="BISCUIT FOUND: USE BISCUIT NODE";out[1]="BISCUIT: USE BISCUIT NODE";out[2]="USE BISCUIT NODE";return 3;
    case Core::Piglet:           // a Piglet core has no ESP-NOW encryption, so a keyed JCMK Node passes it by
      if(!biscuitNode&&nodeKeyed()){out[0]="PIGLET CORE: CLEAR NODE KEY";out[1]="PIGLET: CLEAR NODE KEY";out[2]="CLEAR NODE KEY";return 3;}
      [[fallthrough]];
    case Core::Jcmk:if(!biscuitNode)break;out[0]="JCMK CORE FOUND: USE JCMK Node";out[1]="JCMK CORE: USE JCMK Node";out[2]="USE JCMK Node";return 3;
    default:break;
  }
  color=Searching;
  out[0]=biscuitNode?"SEARCHING FOR BISCUIT":"SEARCHING FOR CORE";out[1]="SEARCHING";return 2;
}
void refresh(uint32_t now){
  const auto& s=nodeStatus();
  const char* wording[3]={};uint32_t color=Searching;
  const uint8_t choices=describe(wording,color);
  uint8_t pick=0;while(pick+1<choices&&!fits(w.status,wording[pick]))++pick;
  setText(w.status,lastStatus,sizeof(lastStatus),wording[pick]);
  if(color!=lastColor){
    lastColor=color;
    lv_obj_set_style_text_color(w.status,lv_color_hex(color),0);lv_obj_invalidate(w.marker);
  }
  char number[16];thousands(number,sizeof(number),s.wifi);
  if(!fits(w.count,number))snprintf(number,sizeof(number),"%lu.%luM",(unsigned long)(s.wifi/1000000u),(unsigned long)(s.wifi/100000u%10u));
  setText(w.count,lastCount,sizeof(lastCount),number);
  // The channel last scanned, as the link reports it. It holds while the radio
  // visits the home channel to talk to the core between scans.
  scannedChannel=s.linked?s.lastScanned:0;
  const unsigned channel=scannedChannel?scannedChannel:s.channel;
  // Fullest line that fits: wide gaps, then narrow gaps, then without the channel.
  // A Piglet core logs every record as Wi-Fi, so no Bluetooth goes to it.
  char sent[16],ble[16],line[64];thousands(sent,sizeof(sent),s.sent);thousands(ble,sizeof(ble),s.ble);
#ifdef BOARD_WAVESHARE_P4_KNOB
  const char* sentLabel="TX";thousands(sent,sizeof(sent),s.submitted);
#else
  const char* sentLabel="SENT";
#endif
  const bool withBle=shownKind==NodeKind::Jcmk&&nodeBleReports()&&s.core!=Core::Piglet;
  for(uint8_t form=0;form<4;++form){
    const char* gap=form==0?"   ":"  ";
    if(withBle&&form<3){
      if(form<2)snprintf(line,sizeof(line),"BLE %s%s%s %s%sCH %u",ble,gap,sentLabel,sent,gap,channel);
      else snprintf(line,sizeof(line),"BLE %s  %s %s",ble,sentLabel,sent);
    }else if(form<2)snprintf(line,sizeof(line),"%s %s%sCH %u",sentLabel,sent,gap,channel);
    else snprintf(line,sizeof(line),"%s %s",sentLabel,sent);
    if(fits(w.stats,line))break;
  }
  setText(w.stats,lastStats,sizeof(lastStats),line);
  // Marker: the slot of that channel, held between scans. While searching, and
  // while linked before the first scan, it orbits.
  int16_t middle=scannedChannel&&markerAt>=0?markerAt:int16_t((now/OrbitMsPerDegree)%360);
  for(uint8_t i=0;scannedChannel&&i<s.planCount;++i)if(s.plan[i]==scannedChannel){middle=int16_t((i*360u+180u)/s.planCount);break;}
  placeMarker(middle);
}
}

void nodeScreenOpen(lv_obj_t* parent,const NodeScreenOptions& opened){
  nodeScreenClose();
  options=opened;shownKind=nodeKind();leaving=false;armed=false;hinting=false;
  const lv_coord_t size=lv_obj_get_width(parent)?lv_obj_get_width(parent):lv_disp_get_hor_res(nullptr);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  const lv_coord_t height=lv_disp_get_ver_res(nullptr);
  panel=std::min(size,height);scale=float(panel)/466.f;
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  const lv_coord_t height=panelHeight=lv_disp_get_ver_res(nullptr);
#else
  const lv_coord_t height=size;
  panel=size;scale=float(size)/466.f;
#endif
  nativeWidth=size;nativeHeight=height;
  w.screen=lv_obj_create(parent);
  lv_obj_remove_style_all(w.screen);lv_obj_set_size(w.screen,size,height);lv_obj_set_pos(w.screen,0,0);
  lv_obj_set_style_bg_color(w.screen,lv_color_hex(Black),0);lv_obj_set_style_bg_opa(w.screen,LV_OPA_COVER,0);
  lv_obj_clear_flag(w.screen,LV_OBJ_FLAG_SCROLLABLE);

  // Rim: a dark track centred on the glass, and the marker on it.
  const lv_coord_t ring=panel-2*px(5);
  w.ring=lv_obj_create(w.screen);
  lv_obj_remove_style_all(w.ring);lv_obj_set_size(w.ring,ring,height-2*px(5));lv_obj_center(w.ring);
  lv_obj_clear_flag(w.ring,LV_OBJ_FLAG_CLICKABLE);lv_obj_clear_flag(w.ring,LV_OBJ_FLAG_SCROLLABLE);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
  lv_obj_set_style_radius(w.ring,6,0);
#else
  lv_obj_set_style_radius(w.ring,LV_RADIUS_CIRCLE,0);
#endif
  lv_obj_set_style_border_width(w.ring,px(3)>1?px(3):2,0);lv_obj_set_style_border_color(w.ring,lv_color_hex(Track),0);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_set_size(w.ring,size-px(12),height-px(12));lv_obj_set_style_radius(w.ring,px(12),0);lv_obj_center(w.ring);
  for(int y:{height*26/100,height*83/100}){
    auto* rule=lv_obj_create(w.screen);
    lv_obj_remove_style_all(rule);
    lv_obj_set_pos(rule,px(24),y);
    lv_obj_set_size(rule,size-2*px(24),1);
    lv_obj_clear_flag(rule,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rule,lv_color_hex(Track),0);
    lv_obj_set_style_bg_opa(rule,LV_OPA_COVER,0);
  }
#endif
  markerRadius=ring/2;markerWidth=px(5)>2?px(5):3;markerAt=-1;scannedChannel=0;
  w.marker=lv_obj_create(w.screen);
  lv_obj_remove_style_all(w.marker);lv_obj_clear_flag(w.marker,LV_OBJ_FLAG_CLICKABLE);lv_obj_clear_flag(w.marker,LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(w.marker,drawMarker,LV_EVENT_DRAW_MAIN,nullptr);

  w.content=lv_obj_create(w.screen);
  lv_obj_remove_style_all(w.content);lv_obj_set_size(w.content,size,height);lv_obj_set_pos(w.content,0,0);
  lv_obj_clear_flag(w.content,LV_OBJ_FLAG_SCROLLABLE);lv_obj_clear_flag(w.content,LV_OBJ_FLAG_CLICKABLE);

  w.name=text(w.content,NameFont,White,Row.name,330);
  lv_obj_set_style_text_letter_space(w.name,px(2),0);lv_label_set_text(w.name,nodeName(shownKind));
  w.status=text(w.content,StatusFont,Searching,Row.status,340);

  w.logo=lv_img_create(w.content);
  lv_img_set_src(w.logo,shownKind==NodeKind::Biscuit?&node_logo_biscuit:&node_logo_jcmk);
  lv_obj_set_style_img_recolor(w.logo,lv_color_hex(White),0);lv_obj_set_style_img_recolor_opa(w.logo,LV_OPA_COVER,0);
  #if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  lv_obj_align(w.logo,LV_ALIGN_CENTER,0,(Row.logo-233)*height/466);
#elif (defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN))
  lv_obj_align(w.logo,LV_ALIGN_CENTER,0,rowY(Row.logo)-height/2);
#else
  lv_obj_align(w.logo,LV_ALIGN_CENTER,0,px(Row.logo-233));
#endif

  w.count=text(w.content,CountFont,White,Row.count,300);
  w.countLabel=text(w.content,SmallFont,Muted,Row.label,300);
  lv_obj_set_style_text_letter_space(w.countLabel,px(2),0);lv_label_set_text(w.countLabel,"WI-FI NETWORKS");
  w.stats=text(w.content,StatusFont,Muted,Row.stats,330);
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
  if(size>height){
    const int right=size/4-px(12);
    const int column=size/2-2*px(20);
    lv_obj_align(w.logo,LV_ALIGN_LEFT_MID,px(34),-px(2));
    for(auto* label:{w.count,w.countLabel,w.stats})lv_obj_set_width(label,column);
    lv_obj_align(w.count,LV_ALIGN_TOP_MID,right,height*38/100);
    lv_obj_align(w.countLabel,LV_ALIGN_TOP_MID,right,height*54/100);
    lv_obj_align(w.stats,LV_ALIGN_TOP_MID,right,height*64/100);
  }
#endif

  // EXIT (or the hint) sits on the drifting layer too; LVGL still hit-tests and
  // focuses a child of the non-clickable content.
  if(options.exitButton){
    w.button=lv_btn_create(w.content);
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
#if defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
    lv_obj_set_size(w.button,132,28);
#else
    lv_obj_set_size(w.button,px(132),px(38));
#endif
    lv_obj_align(w.button,LV_ALIGN_TOP_MID,0,rowY(Row.button));
#else
    lv_obj_set_size(w.button,px(132),px(38));
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO)
    lv_obj_align(w.button,LV_ALIGN_TOP_MID,0,Row.button*height/466);
#else
    lv_obj_align(w.button,LV_ALIGN_TOP_MID,0,px(Row.button));
#endif
#endif
    lv_obj_set_style_radius(w.button,LV_RADIUS_CIRCLE,0);lv_obj_set_style_shadow_width(w.button,0,0);
    lv_obj_set_style_bg_opa(w.button,LV_OPA_COVER,0);lv_obj_set_style_border_width(w.button,1,0);paintButton(false);
    lv_obj_set_style_outline_color(w.button,lv_color_hex(White),LV_STATE_FOCUS_KEY);lv_obj_set_style_outline_width(w.button,2,LV_STATE_FOCUS_KEY);
    lv_obj_add_event_cb(w.button,pressed,LV_EVENT_CLICKED,nullptr);
    w.buttonText=lv_label_create(w.button);lv_obj_set_style_text_font(w.buttonText,StatusFont,0);
    lv_obj_set_style_text_color(w.buttonText,lv_color_hex(White),0);lv_obj_set_style_text_letter_space(w.buttonText,px(2),0);
    lv_label_set_text(w.buttonText,"EXIT");lv_obj_center(w.buttonText);
  }else if(options.exitHint){
    w.hint=text(w.content,SmallFont,Muted,Row.hint,300);lv_label_set_text(w.hint,options.exitHint);
  }
  lastStatus[0]=lastCount[0]=lastStats[0]=0;lastColor=0;
  refreshedAt=driftAt=millis();driftStep=0;
  refresh(refreshedAt);
}

void nodeScreenClose(){w=Widgets{};armed=false;hinting=false;}
bool nodeScreenShown(){return w.screen!=nullptr;}

void nodeScreenLoop(){
  if(!w.screen||leaving)return;
  const uint32_t now=millis();
  if(!nodeBusy()||nodeKind()!=shownKind){
    // Stopped or switched elsewhere (USB): hand the screen back.
    Serial.printf("NODE_SCREEN_CLOSED busy=%u\n",nodeBusy());
    leaving=true;if(options.exited)options.exited();return;
  }
  if(armed&&now-armedAt>=armedWindow)arm(false);
  if(hinting&&now-hintAt>=HintMs){hinting=false;lastStatus[0]=0;refreshedAt=now-RefreshMs;}
  if(now-driftAt>=DriftMs){
    driftAt=now;driftStep=(driftStep+1)%(sizeof(Drift)/sizeof(Drift[0]));
    lv_obj_set_pos(w.content,px(Drift[driftStep][0]),px(Drift[driftStep][1]));
  }
  if(now-refreshedAt<RefreshMs)return;
  refreshedAt=now;refresh(now);
}

bool nodeScreenExitPress(NodeExitInput how){
  if(!nodeBusy())return false;
  const uint32_t now=millis();
  const uint32_t since=now-requestAt;requestAt=now;
  if(!armed||now-armedAt>=armedWindow){
    Serial.println("NODE_EXIT_ARMED");armedWindow=how==NodeExitInput::Hold?HoldConfirmMs:ConfirmMs;
    arm(true);if(w.screen)refresh(now);return false;
  }
  // A bouncing contact or a quick double tap is one press, never both. The gap
  // counts from the last request, so a burst of quick taps never confirms either.
  if(since<ConfirmGapMs){Serial.println("NODE_EXIT_IGNORED reason=too_soon");return false;}
  Serial.println("NODE_EXIT_CONFIRMED");
  armed=false;leaving=true;
  nodeStop();
  if(options.exited)options.exited();
  return true;
}

void nodeScreenKeyHint(){
  if(!w.screen||leaving||armed||!nodeBusy())return;   // armed: the status line already asks for the second press
  hinting=true;hintAt=millis();lastStatus[0]=0;refresh(hintAt);
}
