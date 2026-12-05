#pragma once
#include "detection.h"
#include <stdint.h>

namespace dragon {
enum class ChainSymbol : uint8_t { None, Camera, Tracker, Alert };
struct ChainVisual { ChainSymbol symbol; uint16_t color; uint8_t priority; };
inline ChainVisual chainVisual(Family family){
  switch(family){
    case Family::Axon:return {ChainSymbol::Camera,0xfaa0,3};
    case Family::Flock:case Family::Alpr:case Family::Camera:case Family::Ring:case Family::Meta:
      return {ChainSymbol::Camera,0xfd20,2};
    case Family::Tracker:case Family::SmartTag:case Family::GoogleTag:case Family::Tile:case Family::IBeacon:
      return {ChainSymbol::Tracker,0x07ff,1};
    case Family::Wifi:case Family::Ble:case Family::Adult:case Family::Count:
      return {ChainSymbol::None,0,0};
    default:return {ChainSymbol::Alert,0xf81f,1};
  }
}
struct ChainAlertPolicy {
  static constexpr uint32_t Duration=5000, Cooldown=15000;
  uint32_t last[unsigned(Family::Count)]{},seen=0,at=0;
  ChainVisual active{ChainSymbol::None,0,0};
  void clear(){active={ChainSymbol::None,0,0};}
  void tick(uint32_t now,bool allowed){if(!allowed||uint32_t(now-at)>=Duration)clear();}
  bool offer(Family family,uint32_t now,bool allowed,bool preview=false){
    tick(now,allowed);
    if(!allowed||unsigned(family)>=unsigned(Family::Count))return false;
    auto next=chainVisual(family);if(next.symbol==ChainSymbol::None)return false;
    const uint32_t mask=1u<<unsigned(family);
    if(!preview&&((seen&mask)&&uint32_t(now-last[unsigned(family)])<Cooldown))return false;
    if(next.priority<active.priority)return false;
    if(!preview){seen|=mask;last[unsigned(family)]=now;}
    active=next;at=now;return true;
  }
  void frame(uint16_t (&pixels)[64])const{
    static constexpr uint8_t camera[8]={0x00,0x18,0x7e,0x42,0x5a,0x5a,0x42,0x7e};
    static constexpr uint8_t tracker[8]={0x18,0x3c,0x66,0x66,0x3c,0x18,0x18,0x00};
    static constexpr uint8_t alert[8]={0x18,0x3c,0x3c,0x7e,0x66,0xff,0xe7,0x00};
    const auto* icon=active.symbol==ChainSymbol::Camera?camera:active.symbol==ChainSymbol::Tracker?tracker:alert;
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)
      pixels[y*8+x]=active.symbol!=ChainSymbol::None&&(icon[y]&(0x80>>x))?active.color:0;
  }
};
static_assert(unsigned(Family::Count)<32,"Chain cooldown mask capacity");
}
