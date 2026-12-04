static void rectXombiFigure(lv_draw_ctx_t* ctx,int x,int y,int unit,int facing,bool goggles){
  // Two original shambling figures flank the time window. The torn coats,
  // uneven jaws, missing teeth and reaching fingers remain clear at 240px.
  auto scale=[&](int n){return n*unit/360;};
  auto stroke=[&](int a,int b,int c,int d,uint32_t ink,int w=1){line(ctx,x+facing*scale(a),y+scale(b),x+facing*scale(c),y+scale(d),ink,std::max(1,scale(w)));};
  auto dot=[&](int a,int b,int r,uint32_t ink){disc(ctx,x+facing*scale(a),y+scale(b),std::max(1,scale(r)),ink);};
  auto poly=[&](const lv_point_t* v,unsigned n,uint32_t ink){lv_point_t p[8];for(unsigned i=0;i<n;++i)p[i]={lv_coord_t(x+facing*scale(v[i].x)),lv_coord_t(y+scale(v[i].y))};rectHandPoly(ctx,p,n,ink);};
  const lv_point_t coat[]={{-16,23},{13,20},{22,53},{9,60},{-22,55}};
  poly(coat,5,0x2e3e30);
  stroke(-16,23,-22,55,0x54674b,2);stroke(13,22,22,53,0x465d40,2);
  stroke(-5,26,1,55,0x0b180e,3);stroke(3,25,1,55,0x71915a);
  const lv_point_t tear[]={{-16,54},{-9,47},{-6,57}};poly(tear,3,0x090f0b);
  stroke(-12,58,-14,68,0x42553d,5);stroke(12,59,16,68,0x42553d,5);
  // Bent arms reach away from the digital readout.
  stroke(-12,27,-25,15,0x43583d,7);stroke(-25,15,-20,-2,0x638453,5);
  stroke(13,29,24,24,0x43583d,7);stroke(24,24,25,8,0x638453,5);
  for(int finger=0;finger<3;++finger){stroke(-23+finger*3,-1,-25+finger*3,-10-finger%2*3,0x91b76e,2);stroke(23+finger*2,9,22+finger*3,2-finger%2*3,0x91b76e,2);}
  stroke(-2,12,-1,25,0x6a8d55,8);
  dot(0,0,16,0x102015);dot(-1,0,14,0x7c9d62);
  const lv_point_t jaw[]={{-11,5},{10,5},{9,17},{-2,21},{-12,13}};poly(jaw,5,0x739358);
  stroke(-9,-11,2,-15,0x2a3d2b,4);stroke(2,-15,11,-9,0x2a3d2b,4);
  dot(-7,0,goggles?6:5,0x15291b);dot(6,-1,goggles?6:5,0x15291b);
  if(goggles){stroke(-2,-2,1,-2,0xa3ae77,2);stroke(-12,-4,-3,-5,0x93a473);stroke(1,-5,10,-5,0x93a473);}
  dot(-7,0,2,0xc7ff79);dot(6,-1,2,0xc7ff79);
  stroke(0,3,-2,7,0x334b30,2);
  stroke(-8,11,7,12,0x101c13,5);
  for(int i:{-6,1,6})stroke(i,10,i,12,0xd7d5a1,2);
  stroke(7,-12,5,-8,0x334b30);stroke(5,-8,9,-5,0x334b30);
  stroke(-13,6,-7,7,0x3b522f);stroke(-10,4,-11,9,0xb8c48b);
}
// Theme-specific decoration follows the rectangular chapter, clear of the time.
static bool rectangularRoundDetails(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,const dragon::Calendar& d,bool valid){
  WatchArtworkViewport viewport(ctx,l.width,l.height);
  switch(watchFace){
    case 1:watchValley(ctx,p);break;
    case 8:watchMechanism(ctx,p);break;
    case 9:case 11:watchToool(ctx,p);break;
    case 13:watchAwok(ctx);break;case 14:watchBaph(ctx);break;
    case 15:watchWdg(ctx);break;case 16:watchGhost(ctx);break;
    case 17:watchN3rd(ctx);break;case 18:watchHale(ctx);break;
    case 19:watchWave(ctx);break;case 20:watchM5(ctx);break;
    case 22:watchSasquach(ctx);break;case 23:watchNyan(ctx);break;
    case 24:watchDmac(ctx);break;case 25:watchSeeed(ctx);break;
    case 26:case 49:{
      const auto& k=watchFace==49?DagDark:DagLight;
      watchRing(ctx,178,k.bezel,3);watchRing(ctx,171,k.blood);if(valid)dagTrail(ctx,d.second,k.trail);
      for(int i=0;i<60;++i)if(i%5)watchRay(ctx,i/60.f,161,166,k.tick);
      for(int i=0;i<12;++i){if(i%3)dagFang(ctx,i/12.f,167,19,4,k.fang);else for(float side:{-.014f,.014f})dagFang(ctx,i/12.f+side,167,28,5,k.fang);}
      for(auto drip:{std::pair<float,int>{-.09f,9},{-.045f,17},{.035f,12},{.07f,21},{.105f,7}})dagDrip(ctx,drip.first,drip.second,k.blood);
      watchLogo(ctx,watchFace==49?watch_dial_dagnazty_dark:watch_dial_dagnazty,50);dagTalons(ctx,k.claw);break;
    }
    default:return false;
  }
  return true;
}
static void rectangularDetails(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,const dragon::Calendar& d){
  const int u=l.unit,m=l.margin,w=l.width,h=l.height;
  if(watchFace==29){WatchArtworkViewport viewport(ctx,w,h);
    for(int i=0;i<120;++i){auto a=watchArtChapter(i/120.f,168),b=watchArtChapter((i+.5f)/120.f,171);watchLine(ctx,a.x,a.y,b.x,b.y,i%2?0xb18c3d:0xf5d87b);}
  }
  auto x=[&](int n){return n*w/360;};auto y=[&](int n){return n*h/360;};
  if(watchFace==39||watchFace==45||watchFace==47){
    rectangularText(ctx,watchFace==39?"OGG":watchFace==45?"ARGYLE":"MOKI",{w/4,m+u/7,w/2,26},rectangularFont(u),p.accent);
  }
  if(watchFace==40&&!l.landscape){
    rectXombiFigure(ctx,m+u/15,l.time.y+u/24,u*3/4,1,false);
    rectXombiFigure(ctx,w-m-u/15,l.time.y+u/24,u*3/4,-1,true);
  }
  if(watchFace==2||watchFace==41){
    for(int side:{-1,1})for(int end:{-1,1}){int xx=w/2+side*(w/2-m*2),yy=h/2+end*(h/2-m*2);disc(ctx,xx,yy,3,p.accent);line(ctx,xx-2,yy+1,xx+2,yy-1,p.bg);}
  }
  if(watchFace==28){
    const auto b=l.artwork;const int length=u/20;
    for(int side:{-1,1})for(int end:{-1,1}){int xx=side<0?b.x:b.x+b.w,yy=end<0?b.y:b.y+b.h;line(ctx,xx,yy,xx-side*length,yy,p.accent,2);line(ctx,xx,yy,xx,yy-end*length,p.accent,2);}
  }
  if(watchFace==33||watchFace==42){
    for(int i=0;i<60;++i){auto a=dragon::rectangularRay(i/60.f,l.cx,l.cy,w/2-m,h/2-m),b=dragon::rectangularRay((i+.5f)/60.f,l.cx,l.cy,w/2-m,h/2-m);
      const uint32_t ink=watchFace==42?mitmColor(watchFrameAt,i*250):(i+watchFrameAt/300)%3?0x16a0b8:0xff39c8;line(ctx,a.x,a.y,b.x,b.y,ink,2);
    }
  }
  if(watchFace==50||watchFace==51){
    WatchArtworkViewport viewport(ctx,w,h);const auto& k=watchFace==51?DagDark:DagLight;
    for(int i=0;i<60;++i)dagFang(ctx,i/60.f,173,i%15==0?22:i%5==0?16:10,i%15==0?5:i%5==0?3:2,i<=d.second?k.blood:i%5==0?k.claw:k.tick);
  }
  if(p.analog){
    const int inset=m+u/22;
    lv_draw_rect_dsc_t edge;lv_draw_rect_dsc_init(&edge);edge.bg_opa=0;edge.border_width=1;edge.border_color=color(p.muted);edge.border_opa=70;edge.radius=u/14;
    lv_area_t a{lv_coord_t(inset),lv_coord_t(m+u/22),lv_coord_t(w-inset),lv_coord_t(h-m-u/22)};lv_draw_rect(ctx,&edge,&a);
  }
  if(watchFace==20||watchFace==21||watchFace==33||watchFace==38||watchFace==42){
    const int top=p.analog?y(142):h/5,bottom=p.analog?y(247):l.time.y-24;
    for(int side:{-1,1})for(int i=0;i<3;++i){int xx=w/2+side*(w/2-m-12-i*7);uint32_t ink=side<0?p.accent:p.muted;
      line(ctx,xx,top+i*8,xx,bottom-i*6,ink);line(ctx,xx,bottom-i*6,xx-side*12,bottom+12-i*6,ink);
      disc(ctx,xx,top+i*8,2,ink);if(watchFace==38){const int dy=int(watchFrameAt/45+i*20)%(std::max(1,bottom-top));disc(ctx,xx,top+dy,2,p.ink);}}
  }
  if(watchFace==34){
    for(int side:{-1,1}){int xx=side<0?m+6:w-m-6;for(int i=0;i<3;++i)line(ctx,xx,y(120+i*12),xx+side*5,y(120+i*12),0x2e6e94,3);}
  }
  if(watchFace==30){
    const int yy=l.cy+u/4,gap=2+int(5*sinf((watchFrameAt%1000)*.00314159f));
    rectangularText(ctx,"NO GHOSTS ALLOWED",{w/2-u/3,yy-u/10,u*2/3,22},rectangularFont(u,true),p.accent);
    for(int side:{-1,1}){int xx=w/2+side*(gap+u/9);line(ctx,xx,yy,xx-side*u/6,yy,0x71757a,5);for(int i=0;i<5;++i)line(ctx,xx-side*i*u/32,yy-2,xx-side*(i*u/32+4),yy+2,i%2?p.accent:0xd9dbdd,2);}
  }
}
static void rectangularBinaryTime(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,const dragon::Calendar& d,bool valid){
  const unsigned values[]={unsigned(dragon::hour12(d.hour)),unsigned(d.minute),unsigned(d.second)};
  const char* names[]={valid?(d.hour<12?"H / AM":"H / PM"):"HOUR","MIN","SEC"};
  const int gap=4,step=std::max(9,(l.date.y-l.time.y-12)/6),cell=step-gap,column=l.time.w/3;
  for(int bank=0;bank<3;++bank){const int x=l.time.x+bank*column+column/2-cell/2;
    rectangularText(ctx,names[bank],{l.time.x+bank*column,l.time.y-22,column,20},&lv_font_montserrat_14,p.ink);
    for(int bit=bank?0:2;bit<6;++bit){const bool lit=valid&&(values[bank]&(1u<<(5-bit)));const int y=l.time.y+bit*step;
      panelBox(ctx,x,y,cell,cell,lit?p.ink:p.bg,p.muted,2);
      char weight[4];snprintf(weight,sizeof(weight),"%d",1<<(5-bit));rectangularText(ctx,weight,{x+cell+2,y,22,cell},&lv_font_montserrat_14,p.muted);
    }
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
