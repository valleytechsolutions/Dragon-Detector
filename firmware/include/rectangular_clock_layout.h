#pragma once
#include "rectangular_layout.h"

namespace dragon {
struct RectangularClockLayout {
  int width,height,unit,margin,cx,cy,halfWidth,halfHeight;
  bool landscape,compact;
  PanelBox artwork,time,date,status;
};
inline RectangularClockLayout rectangularClockLayout(int width,int height,bool analog){
  const int unit=std::min(width,height),margin=std::max(10,unit/24);
  const bool landscape=width>height,compact=unit<360;
  RectangularClockLayout l{width,height,unit,margin,width/2,height/2,
    width/2-margin,height/2-margin,landscape,compact,{},{},{},{}};
  const int footer=compact?26:36;
  l.status={margin,height-footer,width-2*margin,footer-8};
  l.date={margin,height-footer-(compact?26:34),width-2*margin,compact?20:28};
  if(analog){
    l.artwork={width/2-unit/5,height/2-unit*36/100,unit*2/5,unit*27/100};
    l.time={};
    const int labelHeight=compact?18:22;
    l.date={width/2-unit/3,height/2+unit*30/100,unit*2/3,labelHeight};
    l.status={};
  }else if(landscape){
    l.artwork={margin*2,margin*3,width*43/100,height-margin*6};
    const int x=width*52/100;
    l.time={x,height*32/100,width-x-margin*2,compact?48:86};
    l.date={x,height*63/100,width-x-margin*2,compact?20:28};
    l.status={x,height*76/100,width-x-margin*2,compact?20:28};
  }else{
    l.artwork={margin*2,margin*2,width-margin*4,height*(compact?42:46)/100};
    l.time={margin,height*(compact?52:56)/100,width-2*margin,compact?44:100};
    l.time.h=std::min(l.time.h,l.date.y-l.time.y-(compact?32:42));
  }
  return l;
}
inline PanelBox fitPanelArtwork(PanelBox box,int width,int height){
  if(width<=0||height<=0||box.w<=0||box.h<=0)return {box.x,box.y,0,0};
  const float scale=std::min(float(box.w)/width,float(box.h)/height);
  const int w=std::max(1,int(width*scale)),h=std::max(1,int(height*scale));
  return {box.x+(box.w-w)/2,box.y+(box.h-h)/2,w,h};
}
}
