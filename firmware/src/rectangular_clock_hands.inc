// Rectangular transforms of the existing themed clock hands.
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
