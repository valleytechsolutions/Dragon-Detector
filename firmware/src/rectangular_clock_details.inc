// Theme-specific decoration follows the rectangular chapter, clear of the time.
static void rectGear(lv_draw_ctx_t* ctx,int x,int y,int r,int teeth,float phase,uint32_t metal,uint32_t bg){
  for(int i=0;i<teeth;++i){float a=phase+i*6.2831853f/teeth;line(ctx,x+cosf(a)*(r-5),y+sinf(a)*(r-5),x+cosf(a)*r,y+sinf(a)*r,metal,4);}
  lv_draw_arc_dsc_t arc;lv_draw_arc_dsc_init(&arc);arc.color=color(metal);arc.width=3;lv_point_t center{lv_coord_t(x),lv_coord_t(y)};
  lv_draw_arc(ctx,&arc,&center,r-5,0,360);lv_draw_arc(ctx,&arc,&center,r-10,0,360);
  for(int i=0;i<6;++i){float a=phase+i*6.2831853f/6;line(ctx,x+cosf(a)*6,y+sinf(a)*6,x+cosf(a)*(r-11),y+sinf(a)*(r-11),metal,3);}
  disc(ctx,x,y,7,metal);disc(ctx,x,y,4,bg);line(ctx,x-2,y+1,x+2,y-1,metal);
}
static void rectangularDetails(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,const dragon::Calendar& d){
  const int u=l.unit,m=l.margin,w=l.width,h=l.height;
  auto x=[&](int n){return n*w/360;};auto y=[&](int n){return n*(l.time.y-12)/300;};
  const float phase=(watchFrameAt%30000)/30000.f*6.2831853f;
  if(p.analog){
    const int inset=m+u/22;
    lv_draw_rect_dsc_t edge;lv_draw_rect_dsc_init(&edge);edge.bg_opa=0;edge.border_width=1;edge.border_color=color(p.muted);edge.border_opa=70;edge.radius=u/14;
    lv_area_t a{lv_coord_t(inset),lv_coord_t(m+u/22),lv_coord_t(w-inset),lv_coord_t(l.time.y-22)};lv_draw_rect(ctx,&edge,&a);
  }
  if(watchFace==8){
    rectGear(ctx,x(110),y(211),u/10,16,phase,0x777777,p.bg);
    rectGear(ctx,x(185),y(234),u/13,12,-phase*4/3,0x555b60,p.bg);
    rectGear(ctx,x(256),y(200),u/11,14,phase*8/7,0x858b90,p.bg);
  }
  if(watchFace==13){
    auto mushroom=[&](int xx,int yy,int r,uint32_t c){line(ctx,xx,yy,xx,yy+r,c,r/3);disc(ctx,xx,yy,r,c);panelBox(ctx,xx-r,yy+r/4,2*r,r,p.bg,p.bg,0);line(ctx,xx,yy+r/4,xx,yy+r,c,r/3);disc(ctx,xx-r/3,yy-r/3,2,0xf4d5ff);};
    mushroom(x(83),y(206),u/23,0xb53ce5);mushroom(x(279),y(187),u/25,0xd452e7);
    for(int i=0;i<5;++i){int xx=i<3?x(68+i*11):x(281+(i-3)*9);int top=y(i<3?63:104);line(ctx,xx,top,xx,top+u/(i%2?15:23),i%2?0x43dce7:0xd452e7,3);}
  }
  if(watchFace==19){
    const int left=x(104),right=x(256),mid=y(238),amp=u/45;
    for(int i=left;i<right;i+=4)line(ctx,i,mid+int(sinf((i-left)*.12f)*amp),i+4,mid+int(sinf((i+4-left)*.12f)*amp),p.accent,2);
    line(ctx,left,mid-amp-3,right,mid-amp-3,p.muted);line(ctx,left,mid+amp+3,right,mid+amp+3,p.muted);
  }
  if(watchFace==20||watchFace==21||watchFace==33||watchFace==38||watchFace==42){
    const int top=p.analog?y(142):h/5,bottom=p.analog?y(247):l.time.y-24;
    for(int side:{-1,1})for(int i=0;i<3;++i){int xx=w/2+side*(w/2-m-12-i*7);uint32_t ink=side<0?p.accent:p.muted;
      line(ctx,xx,top+i*8,xx,bottom-i*6,ink);line(ctx,xx,bottom-i*6,xx-side*12,bottom+12-i*6,ink);
      disc(ctx,xx,top+i*8,2,ink);if(watchFace==38){const int dy=int(watchFrameAt/45+i*20)%(std::max(1,bottom-top));disc(ctx,xx,top+dy,2,p.ink);}}
  }
  if(watchFace==23){
    const uint32_t rainbow[]={0xff617b,0xffb958,0xf4e56b,0x65e5a2,0x61c7fc,0xc182f8};
    const int left=x(114),top=y(237),step=std::max(2,u/125);
    for(int i=0;i<6;++i)line(ctx,left,top+i*step,left+u/5,top+i*step,rainbow[i],step);
    const int catX=left+u/5,catY=top-2;
    panelBox(ctx,catX,catY,u/10,u/15,0xffa0d1,0x76617f,3);disc(ctx,catX+u/10,catY+u/26,u/27,0xbbc3d0);
    disc(ctx,catX+u/10+2,catY+u/30,1,0x12131b);
  }
  if(watchFace==34){
    for(int side:{-1,1}){int xx=side<0?m+6:w-m-6;for(int i=0;i<3;++i)line(ctx,xx,y(120+i*12),xx+side*5,y(120+i*12),0x2e6e94,3);}
  }
  if(watchFace==30){
    const int yy=l.time.y-20;for(int i=0;i<6;++i){int xx=w/2-u/5+i*u/15;panelBox(ctx,xx,yy,u/25,5,(d.second/2+i)%6==0?0x8dff61:p.muted,p.bg,0);}
  }
}
static void rectangularCanTime(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,const dragon::Calendar& d,bool valid){
  const int gap=l.compact?5:8,cell=(l.time.w-2*gap)/3,height=std::min(l.time.h,l.compact?44:82);
  const char* names[]={"HOUR","MIN","SEC"};const int values[]={d.hour,d.minute,d.second};char text[48];
  for(int i=0;i<3;++i){const int x=l.time.x+i*(cell+gap);
    panelBox(ctx,x,l.time.y,cell,height,0x0e1b26,0x385668,8);
    rectangularText(ctx,names[i],{x,l.time.y+4,cell,20},&lv_font_montserrat_14,p.muted);
    if(valid)snprintf(text,sizeof(text),"%02d",values[i]);else strcpy(text,"--");
    rectangularDigits(ctx,text,{x+3,l.time.y+(l.compact?17:23),cell-6,height-(l.compact?18:24)},i==2?p.accent:p.ink);
  }
  if(!l.landscape){
    snprintf(text,sizeof(text),valid?"0x4D4   DATA  %02X %02X %02X":"0x4D4   DATA  -- -- --",d.hour,d.minute,d.second);
    rectangularText(ctx,text,{l.time.x,l.time.y+height+12,l.time.w,24},rectangularFont(l.unit,true),p.accent);
  }
}
