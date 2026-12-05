#include "chain_alert_policy.h"
#include <cassert>
#include <algorithm>
#include <cstdio>
using namespace dragon;
int main(){
  ChainAlertPolicy p;uint16_t pixels[64];
  assert(!p.offer(Family::Wifi,0,true));assert(!p.offer(Family::Ble,0,true));
  assert(!p.offer(Family::Axon,0,false));
  assert(p.offer(Family::Axon,1,true));p.frame(pixels);
  assert(std::count(pixels,pixels+64,uint16_t(0))<64);
  assert(!p.offer(Family::Camera,2,true));assert(p.active.priority==3);
  assert(!p.offer(Family::Axon,4000,true));
  p.tick(5001,true);p.frame(pixels);assert(std::count(pixels,pixels+64,uint16_t(0))==64);
  assert(!p.offer(Family::Axon,15000,true));assert(p.offer(Family::Axon,15001,true));
  p.tick(15002,false);assert(p.active.symbol==ChainSymbol::None);
  assert(!p.offer(Family::Count,20000,true));assert(!p.offer(Family(255),20000,true));
  ChainAlertPolicy wrap;assert(wrap.offer(Family::Axon,0xfffffff0u,true));
  wrap.tick(0x20,true);assert(wrap.active.priority==3);
  wrap.tick(5000,true);assert(wrap.active.symbol==ChainSymbol::None);
  assert(!wrap.offer(Family::Axon,10000,true));assert(wrap.offer(Family::Axon,15000,true));
  for(unsigned i=0;i<unsigned(Family::Count);++i){
    ChainAlertPolicy all;all.offer(Family(i),1,true);all.frame(pixels);
    if(chainVisual(Family(i)).symbol!=ChainSymbol::None)assert(std::count(pixels,pixels+64,uint16_t(0))<64);
    all.tick(2,false);all.frame(pixels);assert(std::count(pixels,pixels+64,uint16_t(0))==64);
  }
  puts("PASS Chain alert symbols, Axon priority, quiet/standby clearing, family cooldowns, expiry and timer wrap");
}
