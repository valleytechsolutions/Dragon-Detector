#include "chain_alert_policy.h"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstring>
using namespace dragon;
int main(){
  ChainAlertPolicy p;uint16_t pixels[64];
  assert(!p.offer(Family::Wifi,0,true));assert(!p.offer(Family::Ble,0,true));
  assert(!p.offer(Family::Axon,0,false));
  assert(p.offer(Family::Axon,1,true));p.frame(pixels,1);
  assert(std::count(pixels,pixels+64,uint16_t(0))<64);
  assert(pixels[16]==0xf800&&pixels[23]==0x001f);
  p.frame(pixels,1+ChainAlertPolicy::PolicePhase);
  assert(pixels[16]==0x001f&&pixels[23]==0xf800);
  p.frame(pixels,1+2*ChainAlertPolicy::PolicePhase);
  assert(pixels[16]==0xf800&&pixels[23]==0x001f);
  assert(!p.offer(Family::Camera,2,true));assert(p.active==Family::Axon);
  assert(!p.offer(Family::Axon,4000,true));
  p.tick(5001,true);p.frame(pixels,5001);assert(std::count(pixels,pixels+64,uint16_t(0))==64);
  assert(!p.offer(Family::Axon,15000,true));assert(p.offer(Family::Axon,15001,true));
  p.tick(15002,false);assert(p.active==Family::Count);
  assert(!p.offer(Family::Count,20000,true));assert(!p.offer(Family(255),20000,true));
  ChainAlertPolicy wrap;assert(wrap.offer(Family::Axon,0xfffffff0u,true));
  wrap.tick(0x20,true);assert(wrap.active==Family::Axon);
  wrap.frame(pixels,0x20);assert(pixels[16]==0xf800&&pixels[23]==0x001f);
  wrap.frame(pixels,0x160);assert(pixels[16]==0x001f&&pixels[23]==0xf800);
  wrap.tick(5000,true);assert(wrap.active==Family::Count);
  assert(!wrap.offer(Family::Axon,10000,true));assert(wrap.offer(Family::Axon,15000,true));
  unsigned patterns=0;
  for(unsigned i=0;i<unsigned(Family::Count);++i){
    ChainAlertPolicy all;all.offer(Family(i),1,true);all.frame(pixels,1);
    const auto& pattern=chainPattern(Family(i));
    if(pattern.priority){
      ++patterns;assert(std::count(pixels,pixels+64,uint16_t(0))<64);
      bool moved=false;
      for(unsigned step=1;step<32;++step){uint16_t animated[64];all.frame(animated,1+step*125);moved|=memcmp(pixels,animated,sizeof(pixels))!=0;}
      assert(moved);
      for(unsigned j=2;j<i;++j){
        const auto& other=chainPattern(Family(j));
        assert(strcmp(pattern.key,other.key)!=0);
        assert(memcmp(pattern.rows,other.rows,8)!=0);
        ChainAlertPolicy compare;compare.offer(Family(j),1,true);uint16_t previous[64];compare.frame(previous,1);
        assert(memcmp(pixels,previous,sizeof(pixels))!=0);
      }
    }
    all.tick(2,false);all.frame(pixels,2);assert(std::count(pixels,pixels+64,uint16_t(0))==64);
  }
  assert(patterns==25);
  puts("PASS 25 distinct animated Chain symbols, red/blue Axon lights, priority, quiet/standby, cooldowns, expiry and timer wrap");
}
