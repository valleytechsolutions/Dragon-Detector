// LockPickingDev: geometry based on the owner's supplied logo and wooden pick.
// Shared 360px design space; fixed-size geometry and no animation allocations.
static constexpr uint32_t LpdBlack=0x03090f,LpdBlue=0x087fc8,LpdTeal=0x50c7b7;
#if SCREEN_RES>=400
static const lv_font_t *LpdSmall=&lv_font_montserrat_14,*LpdTitle=&lv_font_montserrat_20;
#elif SCREEN_RES>=360
static const lv_font_t *LpdSmall=&lv_font_montserrat_10,*LpdTitle=&lv_font_montserrat_16;
#else
static const lv_font_t *LpdSmall=&lv_font_montserrat_8,*LpdTitle=&lv_font_montserrat_10;
#endif
static void lpdStroke(lv_draw_ctx_t* ctx,float x,float y,float xx,float yy,uint32_t ink,float width,int opa=255){
  lv_draw_line_dsc_t d;lv_draw_line_dsc_init(&d);d.color=color(ink);d.width=std::max(1,int(lroundf(width*SCREEN_RES/360.f)));d.opa=opa;d.round_start=d.round_end=1;
  lv_point_t p{lv_coord_t(lroundf(x*SCREEN_RES/360.f)),lv_coord_t(lroundf(y*SCREEN_RES/360.f))},q{lv_coord_t(lroundf(xx*SCREEN_RES/360.f)),lv_coord_t(lroundf(yy*SCREEN_RES/360.f))};lv_draw_line(ctx,&d,&p,&q);
}
static void lpdArc(lv_draw_ctx_t* ctx,float x,float y,float r,int first,int last,uint32_t ink,float width,int opa=255){
  first=(first%360+360)%360;last=(last%360+360)%360;
  lv_draw_arc_dsc_t d;lv_draw_arc_dsc_init(&d);d.color=color(ink);d.width=std::max(1,int(lroundf(width*SCREEN_RES/360.f)));d.opa=opa;d.rounded=1;
  lv_point_t p{lv_coord_t(lroundf(x*SCREEN_RES/360.f)),lv_coord_t(lroundf(y*SCREEN_RES/360.f))};lv_draw_arc(ctx,&d,&p,std::max(1,int(lroundf(r*SCREEN_RES/360.f))+d.width/2),first,last);
}
static void lpdLogo(lv_draw_ctx_t* ctx,float x,float y,float height,uint32_t now,int opa=255){
  const float k=height/240.f,breath=.5f+.5f*sinf((now%9000)*.0006981317f);
  auto arc=[&](float yy,float r,int a,int b,uint32_t c,float w,int alpha){lpdArc(ctx,x,y+yy*k,r*k,a,b,c,w*k,alpha*opa/255);};
  auto stroke=[&](float xx,float yy,float xxx,float yyy,uint32_t c,float w,int alpha){lpdStroke(ctx,x+xx*k,y+yy*k,x+xxx*k,y+yyy*k,c,w*k,alpha*opa/255);};
  // The open shackle and power-button body retain the supplied mark's silhouette.
  for(int pass=0;pass<3;++pass){
    const float w=pass==0?29:pass==1?23:18;const int alpha=pass==0?int(12+breath*9):pass==1?35:255;
    const uint32_t c=pass==2?LpdBlue:0x39bde8;
    arc(-68,45,180,360,c,w,alpha);stroke(-45,-68,-45,-35,c,w,alpha);stroke(45,-68,45,-35,c,w,alpha);
    arc(37,72,314,226,c,w,alpha);
    stroke(0,-12,0,42,pass==2?LpdTeal:0x8cefe2,w+3,alpha);
  }
  // A low-contrast reflection travels along the material, never across the text.
  const int start=320+int((now%11000)*205u/11000u);
  lpdArc(ctx,x,y+37*k,65*k,start%360,(start+36)%360,0xa7edff,1.8f*k,int(85*opa/255));
  arc(-68,38,212,277,0x82d8ff,1.5f,100);
  stroke(-3,-8,-3,37,0xc0fff0,1.5f,65+int(25*breath));
}
static void lpdRim(lv_draw_ctx_t* ctx,bool clock){
  lpdArc(ctx,180,180,177,0,359,0x152d40,2);lpdArc(ctx,180,180,174,0,359,0x2f718d,1);
  lpdArc(ctx,180,180,170,0,359,0x0b1f2e,1);
  for(int i=0;i<60;++i){const float a=i*.104719755f;const bool major=i%5==0;
    const int inner=major?153:163;const uint32_t ink=major?0xa4ccd5:0x375361;
    lpdStroke(ctx,180+sinf(a)*inner,180-cosf(a)*inner,180+sinf(a)*167,180-cosf(a)*167,ink,major?2:1,clock?255:140);
    if(major)lpdStroke(ctx,180+sinf(a)*153,180-cosf(a)*153,180+sinf(a)*156,180-cosf(a)*156,LpdTeal,2,clock?240:150);
  }
}
static void lpdPick(lv_draw_ctx_t* ctx,float turns,float length,bool hour=false){
  const float a=turns*6.28318530718f,dx=sinf(a),dy=-cosf(a),scale=SCREEN_RES/360.f;
  auto point=[&](float along,float across){return lv_point_t{lv_coord_t(lroundf(CENTER+(along*dx-across*dy)*length*scale)),lv_coord_t(lroundf(CENTER+(along*dy+across*dx)*length*scale))};};
  auto stroke=[&](float r,float side,float rr,float ss,uint32_t ink,float width){auto p=point(r,side),q=point(rr,ss);line(ctx,p.x,p.y,q.x,q.y,ink,std::max(1,int(lroundf(width*scale))));};
  struct Section{float r,left,right;};
  static constexpr Section shape[]={{-.25f,0,0},{-.14f,-.012f,.010f},{.00f,-.047f,.018f},{.12f,-.075f,.028f},{.22f,-.094f,.063f},{.31f,-.086f,.084f},{.39f,-.052f,.070f},{.44f,-.012f,.022f}};
  // Continuous stainless tang, a shallow polished hook and the pointed wooden butt.
  for(int pass=0;pass<3;++pass){const uint32_t ink=pass==0?0x010306:pass==1?0x65889c:0xe1f1f5;const float w=pass==0?6:pass==1?3.5f:1.8f;
    stroke(.39f,0,.87f,0,ink,w);stroke(.87f,0,.94f,-.020f,ink,w);stroke(.94f,-.020f,.985f,-.056f,ink,w);stroke(.985f,-.056f,1.f,-.078f,ink,w);
  }
  // Convex strips preserve the sculpted, asymmetric handle at every rotation.
  lv_draw_rect_dsc_t fill;lv_draw_rect_dsc_init(&fill);
  for(unsigned i=0;i+1<sizeof(shape)/sizeof(shape[0]);++i){
    const auto p=shape[i],q=shape[i+1];
    lv_point_t quad[]={point(p.r,p.left),point(q.r,q.left),point(q.r,q.right),point(p.r,p.right)};
    fill.bg_color=color(i%2?(hour?0x4b2f28:0x563a2c):(hour?0x392923:0x48332a));lv_draw_polygon(ctx,&fill,quad,4);
    stroke(p.r,p.left,q.r,q.left,0x89a3aa,1);stroke(p.r,p.right,q.r,q.right,0x201b1b,1.6f);
  }
  // Longitudinal grain, restrained blue reflections and two flush brass rivets.
  for(int grain=0;grain<4;++grain){float s=-.045f+grain*.022f;
    stroke(.07f,s*.4f,.22f,s,grain%2?0x795643:0x2d282a,.8f);stroke(.22f,s,.36f,s*.7f,grain%2?0x6d4a37:0x29272a,.8f);
  }
  stroke(-.10f,-.010f,.19f,-.057f,0x45788a,.8f);stroke(.19f,-.057f,.34f,-.055f,0x82aab1,.8f);
  for(float r:{.16f,.35f}){auto p=point(r,0);const int radius=std::max(1,int(lroundf((hour?1.6f:2.f)*scale)));
    disc(ctx,p.x,p.y,radius+std::max(1,S(1)),0x252020);disc(ctx,p.x,p.y,radius,0xd6ad61);disc(ctx,p.x-1,p.y-1,std::max(1,radius/2),0xffdf97);
  }
}
static void lpdRadarField(lv_draw_ctx_t* ctx){
  disc(ctx,CENTER,CENTER,S(180),LpdBlack);lpdRim(ctx,false);
  for(int r:{50,100,145})lpdArc(ctx,180,180,r,0,359,0x102536,1,130);
  for(int i=0;i<4;++i){float a=i*1.570796327f+.785398163f;lpdStroke(ctx,180+cosf(a)*113,180+sinf(a)*113,180+cosf(a)*145,180+sinf(a)*145,0x173549,1,100);}
}
static void lpdRadarSweep(lv_draw_ctx_t* ctx,float turns,uint32_t now){
  // The field is cached; only the compact emblem and pick animate over it.
  lpdLogo(ctx,180,178,202,now);
  const float a=turns*6.28318530718f;
  lpdArc(ctx,180,180,171,int(turns*360-19)%360,int(turns*360)%360,0x317b8c,1,110);
  lpdPick(ctx,turns,151);
  disc(ctx,CENTER,CENTER,S(6),0x07121a);disc(ctx,CENTER,CENTER,S(4),0x82c2d4);disc(ctx,CENTER,CENTER,S(2),LpdTeal);
  disc(ctx,CENTER+lroundf(S(171)*sinf(a)),CENTER-lroundf(S(171)*cosf(a)),std::max(1,S(2)),0xa7efe3);
}
static void lpdWatch(lv_draw_ctx_t* ctx,const dragon::Calendar& d,bool valid,uint32_t now){
  disc(ctx,CENTER,CENTER,S(180),LpdBlack);lpdRim(ctx,true);
  lpdArc(ctx,180,180,146,0,359,0x163240,1);lpdArc(ctx,180,180,143,0,359,0x08151f,1);
  capsuleText(ctx,"XII",153,30,54,LpdTitle,0xc0dbe0);capsuleText(ctx,"III",307,169,32,LpdTitle,0xc0dbe0);
  capsuleText(ctx,"VI",161,304,38,LpdTitle,0xc0dbe0);capsuleText(ctx,"IX",22,169,32,LpdTitle,0xc0dbe0);
  lpdLogo(ctx,180,103,70,now);capsuleText(ctx,"LOCKPICKINGDEV",101,263,158,LpdSmall,0x8fbdcc);
  if(valid){const float minutes=d.minute+d.second/60.f;
    lpdPick(ctx,(d.hour%12+minutes/60.f)/12.f,105,true);lpdPick(ctx,minutes/60.f,141);
    const float a=d.second*.104719755f;lpdArc(ctx,180,180,174,d.second*6-2,d.second*6+2,LpdTeal,2);
    disc(ctx,CENTER+lroundf(S(174)*sinf(a)),CENTER-lroundf(S(174)*cosf(a)),std::max(1,S(2)),0xd2fff0);
  }else capsuleText(ctx,"SET TIME",110,223,140,LpdSmall,0x93c5cd);
  disc(ctx,CENTER,CENTER,S(7),0x061019);disc(ctx,CENTER,CENTER,S(5),0x86bac5);disc(ctx,CENTER,CENTER,S(3),0x0c4260);disc(ctx,CENTER,CENTER,std::max(1,S(1)),LpdTeal);
}
static void lpdTimerHeader(lv_draw_ctx_t* ctx){
  lpdLogo(ctx,180,45,49,0);capsuleText(ctx,"LOCKSPORT TIMER",64,79,232,LpdTitle,0xb6e6e3);
  lpdStroke(ctx,111,71,146,71,0x1f596f,1);lpdStroke(ctx,214,71,249,71,0x1f596f,1);
}
