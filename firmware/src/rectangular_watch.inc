#include "rectangular_clock_art.inc"
#include "rectangular_clock_hands.inc"

static void rectangularDigits(lv_draw_ctx_t* ctx,const char* value,dragon::PanelBox box,uint32_t ink,unsigned style=0){
  if(!style){
    const lv_font_t* font=&lv_font_montserrat_20;
    for(const auto* candidate:{FWATCH,&lv_font_montserrat_48,&lv_font_montserrat_40,&lv_font_montserrat_26,&lv_font_montserrat_20}){
      lv_point_t size;lv_txt_get_size(&size,value,candidate,0,0,LV_COORD_MAX,LV_TEXT_FLAG_NONE);
      if(size.x<=box.w&&size.y<=box.h){font=candidate;break;}}
    rectangularText(ctx,value,{box.x,box.y+(box.h-font->line_height)/2,box.w,font->line_height+2},font,ink);return;
  }
  static const uint8_t pixels[10][7]={{14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},{30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},{14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},{14,17,17,15,1,1,14}};
  static const uint8_t segments[]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
  const float scale=std::min(box.w/(float(strlen(value))*32),box.h/36.f);
  int origin=box.x+(box.w-int(strlen(value)*32*scale))/2;
  for(const char* p=value;*p;++p,origin+=int(32*scale)){
    auto rect=[&](int x,int y,int w,int h){panelBox(ctx,origin+int(x*scale),box.y+int(y*scale),std::max(1,int(w*scale)),std::max(1,int(h*scale)),ink,ink,0);};
    if(*p==':'){rect(12,8,3,3);rect(12,25,3,3);continue;}
    if(*p=='-'){rect(4,16,20,3);continue;}
    if(*p<'0'||*p>'9')continue;unsigned n=*p-'0';
    if(style==1){for(unsigned y=0;y<7;++y)for(unsigned x=0;x<5;++x)if(pixels[n][y]&(16>>x))rect(x*5,y*5,4,4);}
    else{const int parts[7][4]={{4,0,18,3},{22,3,3,13},{22,19,3,13},{4,32,18,3},{1,19,3,13},{1,3,3,13},{4,16,18,3}};for(unsigned i=0;i<7;++i)if(segments[n]&(1<<i))rect(parts[i][0],parts[i][1],parts[i][2],parts[i][3]);}
  }
}
#include "rectangular_clock_details.inc"
static unsigned rectangularWatchTheme(unsigned face){
  return face>=13?face-3:face==12?9:face==11?8:face==10?7:face==9?6:face==8?4:face==2?5:face==1?3:0;
}
static void rectangularWatch(lv_draw_ctx_t* ctx,WatchPalette p,const dragon::Calendar& d,bool valid){
  const bool personal=watchFace==dragon::PersonalWatchId;const auto& custom=personalTheme();
  if(personal){p.bg=custom.bg;p.ink=custom.ink;p.accent=custom.accent;p.muted=custom.secondary;p.name=custom.name;p.analog=custom.layout!=2;}
  const int w=lv_disp_get_hor_res(nullptr),h=lv_disp_get_ver_res(nullptr);
  const auto l=dragon::rectangularClockLayout(w,h,p.analog);
  const auto* small=rectangularFont(l.unit,true);const auto* textFont=rectangularFont(l.unit);
  const bool seconds=!personal||(custom.flags&1),dateVisible=!personal||(custom.flags&2);
  const int hour=personal&&!(custom.flags&4)?dragon::hour12(d.hour):d.hour;
  const unsigned theme=rectangularWatchTheme(watchFace);
  panelBox(ctx,0,0,w,h,p.bg,p.bg,0);rectangularFrame(ctx,l,p);
  if(!personal)rectangularDetails(ctx,l,p,d);
  char text[64];auto artwork=l.artwork;
  if(personal){const int shrink=(2-custom.logoSize)*artwork.w/8;artwork.x+=shrink;artwork.w-=shrink*2;}
  const auto* logo=rectangularClockArtwork(watchFace);
  if(p.analog){
    const bool portrait=watchFace==dragon::VladWatch||watchFace==29||watchFace==31||watchFace==45||watchFace==47;
    if(portrait){artwork={l.margin*3,h/7,w-l.margin*6,h*55/100};}
    if(watchFace==12){artwork={w/2-w/8,h*15/100,w/4,h/5};}
    const bool circle=watchFace==9||watchFace==11||watchFace==14||watchFace==17||watchFace==22||watchFace==24||watchFace==25||watchFace==29||watchFace==39||watchFace==45;
    rectangularArt(ctx,logo,artwork,0,portrait?225:255,watchFace==46?p.ink:p.accent,watchFace==1||watchFace==13||watchFace==46,circle);
    if(watchFace==12){const int height=h*15/100;rectangularArt(ctx,&watch_logo_mcnally,{w/2-w/7,l.time.y-height-8,w*2/7,height},1);}
    if(watchFace==29){rectangularArt(ctx,&watch_logo_ci,{w/2-w/16,h*15/100,w/8,h/7},1);}
    if(watchFace==16){
      const int x=l.cx,y=h/4,r=l.unit/9;
      disc(ctx,x,y,r,p.ink);panelBox(ctx,x-r,y,r*2,r,p.ink,p.ink,0);
      for(int side:{-1,1})disc(ctx,x+side*r/3,y,3,p.bg);
      for(int i=-1;i<=1;++i)disc(ctx,x+i*r*2/3,y+r,r/3,p.ink);
    }
    const int hw=l.halfWidth-5,hh=l.halfHeight-6;
    if(!personal||custom.markers!=3){
      for(int i=0;i<60;++i){const float turn=i/60.f;const int depth=i%5?l.unit/70:l.unit/32;
        const auto a=dragon::rectangularRay(turn,l.cx,l.cy,hw,hh),b=dragon::rectangularRay(turn,l.cx,l.cy,hw-depth,hh-depth);
        uint32_t tick=i%5?p.muted:p.accent;
        if(!personal&&(watchFace==13||watchFace==23)){static const uint32_t bright[]={0xff617b,0xffb958,0xf4e56b,0x65e5a2,0x61c7fc,0xc182f8};if(i%5==0)tick=bright[(i/5)%6];}
        line(ctx,a.x,a.y,b.x,b.y,tick,i%5?1:3);
        if(watchFace==31&&i%5==0){const int lift=int(4+4*sinf(float(d.second-i)*.3f));auto c=dragon::rectangularRay(turn,l.cx,l.cy,hw-depth-lift,hh-depth-lift);line(ctx,b.x,b.y,c.x,c.y,p.ink,3);}
      }
      const char* roman[]={"XII","III","VI","IX"};
      for(int i=0;i<12;++i){if(i%3&&watchFace!=1&&watchFace!=9&&watchFace!=11&&watchFace!=17&&watchFace!=25)continue;auto a=dragon::rectangularRay(i/12.f,l.cx,l.cy,hw-l.unit/13,hh-l.unit/13);
        snprintf(text,sizeof(text),"%d",i?i:12);
        const bool useRoman=watchFace==14||watchFace==29||(personal&&custom.markers==1);
        if(!personal||custom.markers<2)rectangularText(ctx,useRoman?roman[i/3]:text,{a.x-24,a.y-textFont->line_height/2,48,textFont->line_height+2},textFont,p.ink);
      }
    }
    if(valid){
      auto hand=[&](float turns,float reach,bool minute){
        const int handTop=l.margin+8,handBottom=l.time.y-12;
        const int handHalfHeight=std::max(1,std::min(l.cy-handTop,handBottom-l.cy));
        const auto tip=dragon::rectangularRay(turns,l.cx,l.cy,int(hw*reach),int(handHalfHeight*reach));
        const PanelInstrument ray{{l.cx,l.cy},tip};
        const uint32_t ink=minute?(personal?custom.secondary:p.ink):p.accent;
        panelStroke(ctx,ray.at(-.12f,0),ray.at(1,0),p.bg,9);
        if(watchFace==45)rectArgylePick(ctx,ray,l.unit,minute?132:88,false,minute);
        else if(watchFace==47)rectMokiPick(ctx,ray,l.unit,minute?133:91,false,minute);
        else if(watchFace==48)rectDelta44Pick(ctx,ray,l.unit,minute);
        else if(watchFace==22)rectSasquachArm(ctx,ray,l.unit,minute);
        else if(watchFace==36)panelFeather(ctx,ray,p.muted,ink);
        else if((personal&&custom.hands==3)||(!personal&&panelLocksport(theme)))panelPick(ctx,ray,minute,p.muted,ink);
        else if(personal&&(custom.hands==0||custom.hands==1)){panelStroke(ctx,ray.at(-.12f,0),ray.at(1,0),ink,custom.hands==1?7:3);}
        else if(watchFace==34)panelSpear(ctx,ray,minute?0x3b92bc:0xffffff,minute?0xffffff:0x287da8,0x12354e);
        else panelSpear(ctx,ray,ink,p.muted,p.accent);
      };
      hand((d.hour%12+d.minute/60.f+d.second/3600.f)/12.f,.62f,false);
      hand((d.minute+d.second/60.f)/60.f,.86f,true);
      if(seconds){auto tip=dragon::rectangularRay(d.second/60.f,l.cx,l.cy,hw-3,hh-3);disc(ctx,tip.x,tip.y,l.compact?2:3,p.accent);}
      disc(ctx,l.cx,l.cy,l.compact?4:6,p.bg);disc(ctx,l.cx,l.cy,l.compact?2:3,p.accent);
    }
    if(!personal||custom.layout){
      if(valid)snprintf(text,sizeof(text),"%02d:%02d",hour,d.minute);else strcpy(text,"--:--");
      panelBox(ctx,l.time.x-8,l.time.y-3,l.time.w+16,l.time.h+6,watchFace==34?0x0c472c:p.bg,p.muted,8);
      rectangularDigits(ctx,text,l.time,watchFace==34?0xe5ff9e:p.ink,personal?custom.font:0);
    }
  }else{
    if(watchFace==32&&!l.landscape)artwork.h-=l.compact?42:70;
    if(watchFace==27){
      rectangularText(ctx,"0ct0's Pig",{artwork.x,artwork.y,artwork.w,30},textFont,p.accent);
      const char* pig[]={"   ^-----^   ",pigStep%37<2?"  ( -   - )  ":"  ( o   o )  ","  /  (oo) \\__",pigStep%6<3?" (  _____  )~":" (  _____  )-",pigStep%6<3?"  |_|   |_|  ":"  _||   ||_  "};
      for(int row=0;row<5;++row)rectangularText(ctx,pig[row],{artwork.x,artwork.y+40+row*22,artwork.w,24},&dragon_ascii_small,p.accent);
      rectangularText(ctx,pigReacting?"OINK!":"TAP TO SAY HELLO",{artwork.x,artwork.y+artwork.h-26,artwork.w,24},small,p.ink);
    }else rectangularArt(ctx,logo,artwork);
    if(watchFace==32){dragon::PanelBox track=l.landscape?dragon::PanelBox{artwork.x,artwork.y+artwork.h-35,artwork.w,35}:dragon::PanelBox{artwork.x,artwork.y+artwork.h,artwork.w,l.compact?44:72};rectangularDino(ctx,track,watchFrameAt,p.accent,p.muted);}
    if(watchFace==38||watchFace==21||watchFace==33||watchFace==42){
      const int y=l.time.y-12;for(int side:{-1,1}){int x=l.cx+side*(w/2-l.margin*2);line(ctx,x,y-18,x,y,p.accent,2);line(ctx,x,y,x-side*l.unit/10,y,p.accent,2);}
    }
    if(valid)snprintf(text,sizeof(text),"%02d:%02d",hour,d.minute);else strcpy(text,"--:--");
    if(watchFace==38)rectangularCanTime(ctx,l,p,d,valid);
    else rectangularDigits(ctx,text,l.time,p.ink,personal?custom.font:watchFace==2?2:0);
    const int y=l.time.y+l.time.h+(l.compact?4:10);
    if(seconds&&watchFace!=38){
      if(valid)snprintf(text,sizeof(text),"%02d",d.second);else strcpy(text,"--");
      rectangularText(ctx,text,{l.time.x,y,l.time.w,small->line_height+2},small,p.accent);
      if(valid){const int start=l.time.x+l.time.w/4,end=l.time.x+l.time.w*3/4,barY=y+small->line_height+3;
        line(ctx,start,barY,end,barY,p.muted,2);line(ctx,start,barY,start+(end-start)*d.second/59,barY,p.accent,2);}
    }
    if(watchFace==10){
      const int gap=l.compact?13:19,base=l.time.y-24;const unsigned values[]={unsigned(d.hour),unsigned(d.minute),unsigned(d.second)};
      for(int row=0;row<3;++row)for(int bit=0;bit<6;++bit){const int x=artwork.x+artwork.w/2-gap*3+bit*gap,y=base-(2-row)*gap;panelBox(ctx,x,y,gap-4,gap-6,valid&&(values[row]&(1u<<(5-bit)))?p.ink:p.bg,p.muted,2);}
    }
  }
  static const char* months[]={"JAN","FEB","MAR","APR","MAY","JUN","JUL","AUG","SEP","OCT","NOV","DEC"};
  if(valid)snprintf(text,sizeof(text),"%02d  %s  %04d",d.day,months[std::clamp(int(d.month)-1,0,11)],d.year);else strcpy(text,"SET TIME IN SETTINGS");
  if(dateVisible||!valid){panelBox(ctx,l.date.x,l.date.y,l.date.w,l.date.h,p.bg,p.bg,0);rectangularText(ctx,text,l.date,small,p.accent);}
  if(personal&&valid&&!(custom.flags&4))snprintf(text,sizeof(text),"%s   %d%%%s",d.hour<12?"AM":"PM",batteryPercent(),batteryCharging()?" +":"");
  else if(batteryPercent()<0)strcpy(text,"USB POWER");
  else snprintf(text,sizeof(text),"%d%%%s",batteryPercent(),batteryCharging()?"  CHARGING":"");
  panelBox(ctx,l.status.x,l.status.y,l.status.w,l.status.h,p.bg,p.bg,0);rectangularText(ctx,text,l.status,small,p.muted);
}
