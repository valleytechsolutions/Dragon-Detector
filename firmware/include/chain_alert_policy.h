#pragma once
#include "detection.h"
#include <stdint.h>

namespace dragon {
struct ChainPattern {
  const char* key;
  const char* label;
  uint16_t color;
  uint8_t priority;
  uint8_t rows[8];
};
inline const ChainPattern& chainPattern(Family family){
  // Indexed by Family; colors supplement the symbols rather than replacing them.
  static constexpr ChainPattern patterns[]={
    {"wifi","Off",0,0,{}},
    {"ble","Off",0,0,{}},
    {"flock","Red roadside camera",0xf800,2,{0x00,0x7c,0x46,0x46,0x7c,0x10,0x10,0x38}},
    {"axon","Red / blue police lights",0xf800,3,{0x00,0xe7,0xe7,0xe7,0xe7,0xe7,0xe7,0x00}},
    {"meta","Ice-blue glasses",0x7dff,2,{0x00,0x00,0x66,0xff,0x99,0x99,0x66,0x00}},
    {"pineapple","Yellow pineapple",0xffe0,1,{0x54,0x38,0x10,0x3c,0x56,0x6a,0x56,0x3c}},
    {"pwnagotchi","Mint face",0x67f2,1,{0x00,0x7e,0x81,0xa5,0x81,0x99,0x81,0x7e}},
    {"nyanbox","Pink cat",0xfbbf,1,{0x42,0x66,0x7e,0xa5,0x81,0x99,0x42,0x3c}},
    {"halehound","Orange hound",0xfb20,1,{0xc3,0xa5,0x99,0x81,0xa5,0x18,0x24,0x18}},
    {"tracker","Cyan location pin",0x07ff,1,{0x18,0x3c,0x66,0x66,0x3c,0x18,0x18,0x00}},
    {"skimmer","Magenta card",0xf81f,1,{0x00,0x7e,0x81,0xff,0x81,0xb1,0x81,0x7e}},
    {"flipper","Tangerine dolphin",0xfd20,1,{0x08,0x1c,0x3e,0x7f,0xc6,0x0c,0x18,0x30}},
    {"biscuit","Warm-white biscuit",0xff3a,1,{0x3c,0x42,0xa1,0x89,0x81,0x95,0x42,0x3c}},
    {"smarttag","Blue key tag",0x03ff,1,{0x18,0x24,0x42,0x81,0x99,0x81,0x42,0x3c}},
    {"raven","Amber sound waves",0xff20,1,{0x00,0x24,0x42,0x99,0x99,0x42,0x24,0x00}},
    {"google","Green compass",0x07e0,1,{0x18,0x3c,0x7e,0xdb,0xdb,0x7e,0x3c,0x18}},
    {"tile","Violet tile",0x901f,1,{0x7e,0x81,0xbd,0x99,0x99,0x99,0x81,0x7e}},
    {"ring","Azure doorbell",0x051f,2,{0x3c,0x42,0x5a,0x5a,0x42,0x5a,0x42,0x3c}},
    {"camera","Gold camera",0xfea0,2,{0x18,0x7e,0x81,0x99,0xa5,0x99,0x81,0x7e}},
    {"alpr","Scarlet license plate",0xf9a0,2,{0x00,0xff,0x81,0xad,0xb5,0x81,0xff,0x00}},
    {"drone","Lime quadcopter",0x87e0,1,{0x66,0x99,0x99,0x7e,0x7e,0x99,0x99,0x66}},
    {"ibeacon","Aqua beacon",0x05f6,1,{0x18,0x24,0x42,0x99,0x18,0x18,0x18,0x3c}},
    {"deauth","Coral broken link",0xfb08,1,{0x3c,0x42,0x91,0xa1,0x85,0x89,0x42,0x3c}},
    {"eviltwin","Fuchsia twin towers",0xd01f,1,{0x24,0x5a,0x24,0x24,0x24,0x24,0x66,0xff}},
    {"blespam","Periwinkle burst",0x8c9f,1,{0x18,0x5a,0x3c,0xe7,0xe7,0x3c,0x5a,0x18}},
    {"fox","Orange fox",0xfc00,1,{0xc3,0xe7,0xa5,0x81,0x42,0x24,0x18,0x00}},
    {"adult","Rose heart",0xf993,1,{0x00,0x66,0xff,0xff,0x7e,0x3c,0x18,0x00}},
  };
  static_assert(sizeof(patterns)/sizeof(patterns[0])==unsigned(Family::Count),"Every detection needs a Chain pattern");
  return patterns[unsigned(family)<unsigned(Family::Count)?unsigned(family):0];
}
struct ChainAlertPolicy {
  static constexpr uint32_t Duration=5000, Cooldown=15000, PolicePhase=350;
  uint32_t last[unsigned(Family::Count)]{},seen=0,at=0;
  Family active=Family::Count;
  void clear(){active=Family::Count;}
  void tick(uint32_t now,bool allowed){if(!allowed||uint32_t(now-at)>=Duration)clear();}
  bool offer(Family family,uint32_t now,bool allowed,bool preview=false){
    tick(now,allowed);
    if(!allowed||unsigned(family)>=unsigned(Family::Count))return false;
    const auto& next=chainPattern(family);if(!next.priority)return false;
    const uint32_t mask=1u<<unsigned(family);
    if(!preview&&((seen&mask)&&uint32_t(now-last[unsigned(family)])<Cooldown))return false;
    if(next.priority<chainPattern(active).priority)return false;
    if(!preview){seen|=mask;last[unsigned(family)]=now;}
    active=family;at=now;return true;
  }
  void frame(uint16_t (&pixels)[64],uint32_t now)const{
    const auto& pattern=chainPattern(active);
    const unsigned step=uint32_t(now-at)/125;
    const unsigned wave=step%16<8?step%16:15-step%16;
    auto dim=[](uint16_t c,unsigned level){return uint16_t(((((c>>11)&31)*level/255)<<11)|((((c>>5)&63)*level/255)<<5)|((c&31)*level/255));};
    const bool swap=(uint32_t(now-at)/PolicePhase)&1u;
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x){
      uint16_t color=dim(pattern.color,144+wave*15);
      if(active==Family::Axon)color=((x<4)!=swap)?0xf800:0x001f;
      pixels[y*8+x]=(pattern.rows[y]&(0x80>>x))?color:0;
    }
    if(active==Family::Count||active==Family::Axon)return;
    auto put=[&](int x,int y,uint16_t color){if(x>=0&&x<8&&y>=0&&y<8)pixels[y*8+x]=color;};
    auto trace=[&](unsigned x,unsigned y){if(pattern.rows[y]&(0x80>>x))put(x,y,0xffff);};
    static constexpr uint8_t ringX[8]={3,5,6,5,3,1,0,1},ringY[8]={0,1,3,5,6,5,3,1};
    switch(active){
      case Family::Flock:
        for(int y=1;y<=4;++y)trace(1+step%5,y);
        put(7,2+step%3,0xfc00);break;
      case Family::Meta:
        put(1+step%2,4,0xffff);put(5+step%2,4,0xffff);break;
      case Family::Pineapple:
        for(int y=0;y<3;++y)for(int x=0;x<8;++x)if(pattern.rows[y]&(0x80>>x))put(x,y,dim(0x07e0,160+wave*12));
        for(int y=3;y<8;++y)trace((step+y)%6+1,y);break;
      case Family::Pwnagotchi:
        if(step%12>=9){put(2,3,0);put(5,3,0);put(2,4,pattern.color);put(5,4,pattern.color);}
        else {put(2,3,0xffff);put(5,3,0xffff);}
        if(step%8>=4){put(3,5,0);put(4,5,0);put(2,5,pattern.color);put(5,5,pattern.color);}break;
      case Family::Nyanbox:{
        static constexpr uint16_t rainbow[6]={0xf800,0xfc00,0xffe0,0x07e0,0x051f,0x901f};
        for(unsigned x=0;x<8;++x)put(x,7,rainbow[(x+step)%6]);
        if(step%12>=10){put(2,3,0);put(5,3,0);}break;}
      case Family::Halehound:
        put(2,4,dim(0xf800,128+wave*18));put(5,4,dim(0xf800,128+wave*18));
        put(3+(step/2)%2,6,0xfea0);break;
      case Family::Tracker:
        put(ringX[(step/2)%8],ringY[(step/2)%8],0xffff);
        put(3,3,dim(0x07ff,100+wave*22));put(4,3,dim(0x07ff,100+wave*22));break;
      case Family::Skimmer:
        for(int x=1;x<7;++x)put(x,3+step%4,0xffff);break;
      case Family::Flipper:
        put(1,6,step%4<2?0xfd20:0);put(2,7,step%4<2?0:0xfd20);
        put(5,2,0xffff);put((step/2)%8,7,0x051f);break;
      case Family::Biscuit:{
        static constexpr uint8_t crumbX[4]={2,4,5,3},crumbY[4]={2,3,5,5};
        put(crumbX[(step/2)%4],crumbY[(step/2)%4],0x8200);
        put(ringX[(step/2)%8],ringY[(step/2)%8],0xffe0);break;}
      case Family::SmartTag:
        put(3,1,step%8<4?0xffff:0x03ff);put(4,1,step%8<4?0x03ff:0xffff);
        put(2+step%4,5,0x07ff);break;
      case Family::Raven:{
        const unsigned spread=step%4;
        for(int y=2;y<=5;++y){put(3-spread,y,0xffe0);put(4+spread,y,0xffe0);}break;}
      case Family::GoogleTag:{
        static constexpr int8_t dx[8]={0,1,1,1,0,-1,-1,-1},dy[8]={-1,-1,0,1,1,1,0,-1};
        const unsigned d=(step/2)%8;
        put(3+dx[d],3+dy[d],0xffff);put(3+2*dx[d],3+2*dy[d],0xffff);put(3,3,0xffe0);break;}
      case Family::Tile:{
        const unsigned edge=step%24;
        const int x=edge<6?1+edge:edge<12?7:edge<18?7-(edge-12):1;
        const int y=edge<6?0:edge<12?edge-6:edge<18?6:6-(edge-18);
        put(x,y,0xffff);break;}
      case Family::Ring:
        put(3,5,dim(0x07ff,100+wave*22));put(4,5,dim(0x07ff,100+wave*22));
        if(step%8<4){put(1,4,0x051f);put(6,4,0x051f);}else {put(0,4,0x051f);put(7,4,0x051f);}break;
      case Family::Camera:{
        static constexpr uint8_t x[4]={3,4,4,3},y[4]={3,3,4,4};
        put(x[step%4],y[step%4],0xffff);put(6,1,step%8<2?0xf800:0);break;}
      case Family::Alpr:
        for(int y=2;y<6;++y)put(1+step%6,y,0xffff);break;
      case Family::Drone:
        for(unsigned cy=1;cy<=6;cy+=5)for(unsigned cx=1;cx<=6;cx+=5){
          if(step%2){put(cx-1,cy,0xffff);put(cx+1,cy,0xffff);}
          else {put(cx,cy-1,0xffff);put(cx,cy+1,0xffff);}
        }put(3,3,0xf800);put(4,4,0x07ff);break;
      case Family::IBeacon:
        for(int x=0;x<8;++x)trace(x,3-step%4);break;
      case Family::Deauth:{
        const unsigned gap=(step/3)%2;
        uint16_t original[64];for(unsigned i=0;i<64;++i){original[i]=pixels[i];pixels[i]=0;}
        for(int y=0;y<8;++y)for(int x=0;x<8;++x)put(x+(x<4?-int(gap):int(gap)),y,original[y*8+x]);break;}
      case Family::EvilTwin:
        for(int y=0;y<8;++y)for(int x=0;x<8;++x)if(pattern.rows[y]&(0x80>>x))
          put(x,y,dim(x<4?0xf81f:0x07ff,((x<4)==(step%8<4))?255:90));break;
      case Family::BleSpam:
        put(ringX[step%8],ringY[step%8],0xffff);
        put(7-ringX[step%8],7-ringY[step%8],0xf81f);break;
      case Family::Fox:
        put(2,2,step%12<10?0xffff:0xfc00);put(5,2,step%12<10?0xffff:0xfc00);
        put(step%4<2?0:1,0,0xffe0);put(step%4<2?7:6,0,0xffe0);break;
      case Family::Adult:{
        const unsigned beat=step%12;
        const unsigned level=(beat<2||beat==4)?255:beat<6?180:100;
        for(unsigned i=0;i<64;++i)if(pixels[i])pixels[i]=dim(pattern.color,level);break;}
      default:break;
    }
  }
};
static_assert(unsigned(Family::Count)<32,"Chain cooldown mask capacity");
}
