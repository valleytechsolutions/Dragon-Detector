// Rectangular transforms of the existing themed clock hands.
static bool rectangularOriginalHand(lv_draw_ctx_t* ctx,const dragon::RectangularClockLayout& l,const WatchPalette& p,float turns,bool minute){
  WatchArtworkViewport viewport(ctx,l.width,l.height,true);
  if(watchFace==12||watchFace==29||watchFace==31||watchFace==dragon::VladWatch){
    if(minute)watchPick(ctx,turns,pickMcTickler,pickMcTicklerTriangles,true,1.f,watchFace==dragon::VladWatch);
    else watchPick(ctx,turns,pickShortHook,pickShortHookTriangles,false,1.f,watchFace==dragon::VladWatch);
    return true;
  }
  if(watchFace==24){dmacPick(ctx,turns,minute);return true;}
  if(watchFace==22){sasquachArm(ctx,turns,minute?117:82,minute);return true;}
  if(watchFace==14){watchOrnateHand(ctx,turns,minute?117:83,minute?p.accent:p.ink,p.bg);return true;}
  if(watchFace==26||watchFace==49){const auto& k=watchFace==49?DagDark:DagLight;watchDauphine(ctx,turns,minute?122:86,minute?6:9,minute?k.minuteLight:k.hourLight,minute?k.minuteShade:k.hourShade);return true;}
  uint32_t light=0,shade=0;
  switch(watchFace){
    case 1:light=minute?0xf3f6f7:0xf5d996;shade=minute?0x87959d:0x9d773b;break;
    case 9:light=minute?0x78626b:0xcf1434;shade=minute?0x351922:0x8c162c;break;
    case 11:light=minute?0xf4e9ed:0xf24e6d;shade=minute?0x95858f:0x9f1e38;break;
    case 13:light=minute?0xffffff:0xffb8fa;shade=minute?0x46d7e4:0xb53ce5;break;
    case 15:light=minute?0xe9fcff:0xec87f0;shade=minute?0x32a9bc:0x7a246e;break;
    case 16:light=minute?0xffffff:0xe3b9ff;shade=minute?0x92909f:0x73508c;break;
    case 17:light=minute?0xffffff:0xffe5a3;shade=minute?0x9b9ca1:0x9e7735;break;
    case 18:light=minute?0xffffff:0xffd0ea;shade=minute?0x9d67ca:0xb34287;break;
    case 19:light=minute?0xffffff:0xd8f79c;shade=minute?0x8eaaa1:0x63862d;break;
    case 20:light=minute?0xffffff:0x92ddff;shade=minute?0x99abb7:0x287cac;break;
    case 23:light=minute?0xe0f8ff:0xffb2e7;shade=minute?0x208fca:0xb94094;break;
    case 25:light=minute?0xffffff:0xc3e966;shade=minute?0x719b9f:0x648a2c;break;
    case 30:light=minute?0xff6155:0xffffff;shade=minute?0x8f1822:0x73777b;break;
    default:return false;
  }
  watchDauphine(ctx,turns,minute?121:90,minute?6:9,light,shade);return true;
}
static void rectSasquachArm(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,bool minute){
  auto scale=[&](int v){return std::max(1,v*unit/360);};
  auto stroke=[&](float a,float b,float c,float d,uint32_t ink,int width){panelStroke(ctx,ray.at(a,b),ray.at(c,d),ink,scale(width));};
  stroke(0,0,.82f,0,0x150e08,20);stroke(0,0,.82f,0,minute?0xa47b46:0x77502c,15);
  stroke(.12f,-.03f,.78f,-.02f,minute?0xd1ac71:0xb18b53,3);
  for(int i=0;i<4;++i)stroke(.16f+i*.14f,.05f,.20f+i*.14f,.02f,0x50361e,1);
  auto palm=ray.at(.88f,0);disc(ctx,palm.x,palm.y,scale(9),0x17120c);disc(ctx,palm.x,palm.y,scale(7),0xffedcb);
  for(int i=0;i<2;++i){stroke(i?.82f:.90f,i?-.05f:-.02f,i?.94f:1.04f,i?-.11f:-.02f,0x17120c,9);stroke(i?.82f:.90f,i?-.05f:-.02f,i?.94f:1.04f,i?-.11f:-.02f,0xffedcb,5);}
}
static void rectArgylePick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,bool dimple,bool minute=false){
  auto scale=[&](int n){return std::max(1,int(n*unit/360.f));};
  auto p=[&](float r,float side){return ray.at(r/float(length),side/float(length));};
  auto stroke=[&](float r,float s,float rr,float ss,uint32_t c,int w){panelStroke(ctx,p(r,s),p(rr,ss),c,scale(w));};

  // White edging keeps the tool legible while it crosses the black emblem.
  stroke(-14,0,43,0,0xffffff,dimple?19:17);
  stroke(-14,0,43,0,0x111417,dimple?14:12);
  stroke(-11,-3,40,-3,dimple?0x727b82:minute?0xd3dce1:0x818d96,3);
  if(dimple){
    // Cylindrical, banded grip; slim round shaft and short sideways flag.
    for(int r=0;r<=32;r+=8)stroke(r,-5,r,5,0x9aa4ab,1);
    stroke(38,-5,38,5,0xd6dce0,2);
    stroke(44,0,length-4,0,0xffffff,7);stroke(44,0,length-4,0,0x252b30,4);stroke(45,-1,length-4,-1,0xb4c4cf,1);
    stroke(length-4,0,length,3,0xffffff,8);stroke(length,3,length,10,0xffffff,8);
    stroke(length-4,0,length,3,0x252b30,4);stroke(length,3,length,10,0x252b30,5);
    stroke(length-1,3,length-1,9,0xc2d0d8,2);
  }else{
    // Flat handles and a short hook, with two lengths for hour/minute reading.
    stroke(-8,0,3,0,0xd8e1e6,3);
    for(int r:{14,24,34})stroke(r,-3,r+3,2,0xd8e1e6,2);
    for(int pass=0;pass<3;++pass){uint32_t ink=pass==0?0xffffff:pass==1?0x171d21:minute?0xc2d0d8:0x758793;int w=pass==0?9:pass==1?5:2;
      stroke(43,0,length-12,0,ink,w);stroke(length-12,0,length-5,-3,ink,w);stroke(length-5,-3,length,-9,ink,w);
    }
  }
}
static void rectMokiPick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,bool akab,bool minute=false){
  auto scale=[&](int n){return std::max(1,int(n*unit/360.f));};
  auto p=[&](float r,float side){return ray.at(r/float(length),side/float(length));};
  auto stroke=[&](float r,float s,float rr,float ss,uint32_t c,int w){panelStroke(ctx,p(r,s),p(rr,ss),c,scale(w));};

  // Thick screw-on scales, a recessed spine and three visible fasteners.
  stroke(-19,0,54,0,0x000000,21);stroke(-18,0,53,0,0x83c47a,17);stroke(-17,0,52,0,minute?0x22ce0b:0x113c19,13);
  stroke(-11,-3,46,-3,minute?0x89ff65:0x3ad81c,2);stroke(-10,2,46,2,0x06250b,2);
  for(int r:{-10,20,46}){auto at=p(r,0);disc(ctx,at.x,at.y,scale(4),0x000000);disc(ctx,at.x,at.y,scale(3),0xd7e5df);stroke(r-2,1,r+2,-1,0x263a2c,1);}
  if(akab){
    // AKAB's broad tapered shoulder ends in a straight shaft and square flag.
    lv_point_t q[]={p(54,-6),p(83,-2),p(83,2),p(54,6)};lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=color(0xd9e5e0);lv_draw_polygon(ctx,&d,q,4);
    for(int pass=0;pass<2;++pass){uint32_t c=pass?0xe3eee9:0x000000;int w=pass?4:8;
      stroke(80,0,length,0,c,w);stroke(length,0,length,-12,c,w);
    }
    stroke(81,-1,length-1,-1,0x96a99f,1);
  }else{
    for(int pass=0;pass<2;++pass){uint32_t c=pass?0xe3eee9:0x000000;int w=pass?3:7;
      stroke(54,0,length-13,0,c,w);stroke(length-13,0,length-5,-3,c,w);stroke(length-5,-3,length,-(minute?11:7),c,w);
    }
  }
}
static void rectDelta44Pick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,bool minute){
  const int tip=minute?143:103;
  auto scale=[&](int n){return std::max(1,int(n*unit/360.f));};
  auto p=[&](float r,float side){return ray.at(r/float(tip),side/float(tip));};
  auto stroke=[&](float r,float s,float rr,float ss,uint32_t c,int w){panelStroke(ctx,p(r,s),p(rr,ss),c,scale(w));};

  // Distinct long slender hook and shorter deep hook, with machined handle scales.
  stroke(-20,0,46,0,0x000000,16);stroke(-19,0,45,0,0x9dc9ce,12);
  stroke(-18,0,44,0,minute?0x00c9d3:0x095c68,9);
  stroke(-13,-2,39,-2,minute?0xaffcff:0x32c4d1,1);
  for(int r:{-12,34}){auto q=p(r,0);disc(ctx,q.x,q.y,std::max(1,scale(3)),0x061216);disc(ctx,q.x,q.y,std::max(1,scale(1)),0xebffff);}
  for(int pass=0;pass<2;++pass){uint32_t c=pass?0xe8f4f7:0x000000;int w=pass?3:7;
    stroke(45,0,tip-16,0,c,w);stroke(tip-16,0,tip-6,-3,c,w);stroke(tip-6,-3,tip,-(minute?9:13),c,w);
  }
  stroke(48,-1,tip-18,-1,0x93abb5,1);
}

static void rectVpPick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,bool nessie){
  // Two full tools, with the laminated PRO handle, three slotted grips, a
  // narrow shank and distinct tips. Nessie's three waves and hooked end are
  // deliberately larger than true scale so its profile reads on a watch.
  auto scale=[&](float n){return int(lroundf(n*unit/360.f));};
  auto p=[&](float r,float side){return ray.at(r/length,side/length);};
  auto stroke=[&](float r,float s,float rr,float ss,uint32_t ink,int w){auto x=p(r,s),y=p(rr,ss);line(ctx,x.x,x.y,y.x,y.y,ink,std::max(1,scale(w)));};
  uint32_t steel=nessie?0xf4f7fa:0x91e3f0;
  stroke(-17,0,42,0,0x020509,17);stroke(-16,0,41,0,0x526a78,13);
  stroke(-15,-2,40,-2,steel,8);stroke(-11,0,-6,0,0x152631,4);
  stroke(-2,0,10,0,0x152631,3);
  for(int r:{18,26,34})stroke(r,-3,r+3,2,0x152631,2);
  stroke(42,0,length-(nessie?28:11),0,0x020509,7);
  stroke(42,0,length-(nessie?28:11),0,steel,3);
  // Outline each tip before its bright steel edge for contrast on the lock.
  for(int pass=0;pass<2;++pass){uint32_t ink=pass?steel:0x020509;int w=pass?3:7;
    if(nessie){
      const lv_point_t tip[]={{-28,0},{-24,-4},{-20,0},{-16,-4},{-12,0},{-8,-4},{-4,-3},{0,4}};
      for(unsigned i=1;i<sizeof(tip)/sizeof(tip[0]);++i)stroke(length+tip[i-1].x,tip[i-1].y,length+tip[i].x,tip[i].y,ink,w);
    }else{stroke(length-11,0,length-5,-4,ink,w);stroke(length-5,-4,length,-11,ink,w);}
  }
  stroke(-15,-2,-10,-2,nessie?0xf1384e:0x42cfe8,3);
}
static void rectLltPick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,bool gem){
  auto scale=[&](float n){return int(lroundf(n*unit/360.f));};
  auto p=[&](float r,float side){return ray.at(r/length,side/length);};
  auto stroke=[&](float r,float s,float rr,float ss,uint32_t ink,int w){auto x=p(r,s),y=p(rr,ss);line(ctx,x.x,x.y,y.x,y.y,ink,std::max(1,scale(w)));};
  // Ronin PRO: laminated steel handle, oval opening, long slot, three diagonal
  // grip openings, taper to a slender hook. No generic arrow-shaped hands.
  stroke(-18,0,48,0,0xffffff,20);stroke(-18,0,48,0,0x074567,16);stroke(-17,-1,47,-1,0xb8c9d4,12);stroke(-16,-4,46,-4,0xf8fcff,2);
  stroke(-10,0,-7,0,0x074567,4);stroke(0,0,13,0,0x074567,3);
  for(int r:{23,32,41})stroke(r,-3,r+3,3,0x074567,2);
  for(int pass=0;pass<3;++pass){uint32_t c=pass==0?0xffffff:pass==1?0x074567:0xb7d9eb;int w=pass==0?8:pass==1?5:2;
    stroke(49,0,length-15,0,c,w);stroke(length-15,0,length-7,-4,c,w);
    stroke(length-7,-4,length,-(gem?13:8),c,w);
    if(gem)stroke(length,-13,length+3,-10,c,w);
  }
}
static void rectSparrowsPick(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,bool hook){
  auto scale=[&](float n){return int(lroundf(n*unit/360.f));};
  auto p=[&](float r,float side=0){return ray.at(r/length,side/length);};
  auto stroke=[&](int r,int s,int rr,int ss,uint32_t c,int w){auto x=p(r,s),y=p(rr,ss);line(ctx,x.x,x.y,y.x,y.y,c,std::max(1,scale(w)));};
  stroke(-15,0,37,0,0xc3c8cc,9);stroke(-15,0,37,0,0x131519,6);
  for(int r=-6;r<31;r+=7)stroke(r,-2,r+2,2,0x7c8187,1);
  stroke(-13,0,-7,0,0xdf354a,3);stroke(37,0,length-6,0,0xcbd1d6,3);
  stroke(length-6,0,length,hook?-8:5,0xf1f3f5,3);
  if(!hook)stroke(length,5,length+4,0,0xf1f3f5,2);
}
static void rectCrowFeather(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,int width,uint32_t ink){
  auto scale=[&](float n){return int(lroundf(n*unit/360.f));};
  auto point=[&](float along,float side=0){side+=sinf(along/length*3.14159265f)*4;return ray.at(along/length,side/length);};
  auto stroke=[&](lv_point_t a,lv_point_t b,uint32_t c,int w){line(ctx,a.x,a.y,b.x,b.y,c,std::max(1,scale(w)));};
  lv_draw_rect_dsc_t vane;lv_draw_rect_dsc_init(&vane);vane.bg_color=color(0x1a232e);
  for(int side:{-1,1})for(int r=18;r<length-5;r+=5){
    float spread=sinf((r-12.f)/(length-12)*3.14159265f)*width*(side<0?.8f:1.f);
    float next=sinf((r-7.f)/(length-12)*3.14159265f)*width*(side<0?.8f:1.f);
    lv_point_t triangle[]={point(12),point(r,spread*side),point(std::min(length,r+5),next*side)};lv_draw_triangle(ctx,&vane,triangle);
    stroke(point(r,spread*side),point(std::min(length,r+11),0),side<0?0x566777:ink,1);
  }
  for(int r=-12;r<length;r+=5)stroke(point(r),point(std::min(length,r+5)),0x04070b,4);
  for(int r=-12;r<length;r+=5)stroke(point(r),point(std::min(length,r+5)),ink,1);
}

static void rectHandPoly(lv_draw_ctx_t* ctx,const lv_point_t* points,unsigned count,uint32_t ink){lv_draw_rect_dsc_t fill;lv_draw_rect_dsc_init(&fill);fill.bg_color=color(ink);lv_draw_polygon(ctx,&fill,points,count);}
static void rectOggKnife(lv_draw_ctx_t* ctx,const PanelInstrument& ray,int unit,int length,int width,bool minute){
  // Distinct short/broad hour knife and long/slim minute knife. Each blade is
  // two convex facets, so LVGL can draw the bevel without a temporary bitmap.
  auto scale=[&](int n){return std::max(1,n*unit/360);};
  auto p=[&](int r,int side){return ray.at(float(r)/length,float(side)/length);};
  auto stroke=[&](int r,int side,int rr,int ss,uint32_t ink,int weight=1){panelStroke(ctx,p(r,side),p(rr,ss),ink,scale(weight));};
  lv_point_t blade[]={p(16,-width),p(length-22,-width),p(length,0),p(length-18,width),p(16,width)};
  rectHandPoly(ctx,blade,5,0x020b04);
  lv_point_t spine[]={p(19,-width+2),p(length-23,-width+2),p(length-3,0),p(19,0)};
  rectHandPoly(ctx,spine,4,minute?0xc9e1cb:0x75ba80);
  lv_point_t bevel[]={p(19,0),p(length-3,0),p(length-20,width-2),p(19,width-2)};
  rectHandPoly(ctx,bevel,4,minute?0x86a98c:0x3a7345);
  stroke(20,-width+2,length-23,-width+2,0xe4f7e6);
  stroke(24,1,length-24,1,0x24442c);
  stroke(-24,0,14,0,0x020702,width*2+3);
  stroke(-23,0,13,0,0x22492b,width*2-1);
  for(int r:{-18,-10,-2,6})stroke(r,-width+1,r+2,width-1,0x0a170e,2);
  stroke(15,-width-4,15,width+4,0x080f09,5);
  stroke(15,-width-4,15,width+4,0x8ec896,2);
  for(int r:{-18,7}){auto at=p(r,0);disc(ctx,at.x,at.y,std::max(1,scale(2)),0xa4e2ac);}
}
