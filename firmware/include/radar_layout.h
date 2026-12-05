#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include "detection.h"

namespace dragon {
constexpr unsigned RadarLabelLimit=6;
constexpr unsigned LiteRadarLabelLimit=4;
struct RadarPoint {int x,y;};
// All contacts are plotted. Only automatic callouts are bounded by panel area.
struct RadarLabelCandidate {Family family;bool stale=false,selected=false;};
// Find My/AirTag candidates and iBeacons can overwhelm busy venues. Keep
// those as dots by default; an explicit tap can still reveal their evidence.
inline bool automaticRadarLabel(Family family){return family!=Family::Tracker&&family!=Family::IBeacon&&family<Family::Count;}
inline unsigned selectRadarLabels(const RadarLabelCandidate* candidates,unsigned count,unsigned* labels,unsigned limit,bool automatic=true){
  unsigned used=0;
  auto add=[&](unsigned i){if(used>=limit)return;for(unsigned j=0;j<used;++j)if(labels[j]==i)return;labels[used++]=i;};
  // ALPR/Flock, then Axon, then cameras. Reserve space for the tapped contact.
  if(automatic){int best=-1;for(unsigned i=0;i<count;++i)if(!candidates[i].stale&&automaticRadarLabel(candidates[i].family)&&(best<0||familyPriority(candidates[i].family)>familyPriority(candidates[best].family)))best=i;if(best>=0)add(best);}
  for(unsigned i=0;i<count;++i)if(candidates[i].selected)add(i);
  if(automatic)while(used<limit){
    int best=-1;
    for(unsigned i=0;i<count;++i){
      if(candidates[i].stale||!automaticRadarLabel(candidates[i].family))continue;
      bool chosen=false;for(unsigned j=0;j<used;++j)if(labels[j]==i)chosen=true;
      if(!chosen&&(best<0||familyPriority(candidates[i].family)>familyPriority(candidates[best].family)))best=i;
    }
    if(best<0)break;add(unsigned(best));
  }
  return used;
}
// Keep markers clear of the logo/status and bottom controls. Only the
// decorative angle changes; radius still represents exactly the same RSSI.
// An outer ring has two legal arcs, left and right. The hash angle is spread
// evenly over its side's arc: clamping y instead stacked most weak contacts
// on the two limit rows. Inside radius 62 the angle is unchanged.
constexpr float RadarPlotAbove=76,RadarPlotBelow=62;
inline RadarPoint radarPlotPoint(float radius,float unitX,float unitY){
  const float quarter=1.57079633f,up=radius>RadarPlotAbove?asinf(RadarPlotAbove/radius):quarter,down=radius>RadarPlotBelow?asinf(RadarPlotBelow/radius):quarter;
  const float angle=(asinf(unitY<-1?-1:unitY>1?1:unitY)+quarter)*(up+down)/(2*quarter)-up;
  float x=radius*cosf(angle),y=radius*sinf(angle);if(unitX<0)x=-x;
  return {180+int(lroundf(x)),180+int(lroundf(y))};
}
// RSSI stays monotonic along each decorative ray in the rectangular field.
inline RadarPoint radarPlotRectangle(float radius,float unitX,float unitY,int cx,int cy,int halfWidth,int halfHeight){
  const float x=fabsf(unitX),y=fabsf(unitY);
  const float dominant=x>y?x:y;
  if(dominant<=0)return {cx,cy};
  const float fraction=radius/(158.f*dominant);
  return {cx+int(lroundf(halfWidth*unitX*fraction)),cy+int(lroundf(halfHeight*unitY*fraction))};
}
struct RadarLabelBox {int x,y,w=94,h=32;};
inline RadarLabelBox radarLabelSlot(unsigned slot,bool lite=false){
  if(lite)return {30+int(slot%2)*160,105+int(slot/2)*59,140,46};
  return {30+int(slot%3)*103,102+int(slot/3)*40,94,32};
}
// Fixed, non-overlapping slots keep every plotted target labeled on a small
// round display. Prefer short leaders and avoid covering any target marker.
// Coordinates are logical 360px units; the renderer scales both resolutions.
inline void placeRadarLabels(const RadarPoint* points,unsigned count,uint8_t* slots,const uint8_t* preferred=nullptr,bool lite=false){
  uint16_t used=0;
  const unsigned limit=lite?LiteRadarLabelLimit:RadarLabelLimit,slotCount=lite?4:6;
  for(unsigned i=0;i<count&&i<limit;++i){int best=0;int64_t bestCost=INT64_MAX;
    for(unsigned slot=0;slot<slotCount;++slot){if(used&(1u<<slot))continue;auto b=radarLabelSlot(slot,lite);
      int edgeX=points[i].x<b.x?b.x:points[i].x>b.x+b.w?b.x+b.w:points[i].x;
      int edgeY=points[i].y<b.y?b.y:points[i].y>b.y+b.h?b.y+b.h:points[i].y;
      int dx=points[i].x-edgeX,dy=points[i].y-edgeY;int64_t cost=dx*dx+dy*dy;
      if(preferred&&preferred[i]==slot)cost-=lite?25000:800; // resist RSSI-driven label jitter
      for(unsigned j=0;j<count&&j<limit;++j)if(points[j].x>=b.x-9&&points[j].x<=b.x+b.w+9&&points[j].y>=b.y-9&&points[j].y<=b.y+b.h+9)cost+=1000000;
      // Keep the center cursor visible whenever another slot is available.
      if(180>=b.x&&180<=b.x+b.w&&180>=b.y-7&&180<=b.y+b.h+7)cost+=500000;
      if(cost<bestCost){bestCost=cost;best=slot;}
    }
    slots[i]=best;used|=1u<<best;
  }
}
}
