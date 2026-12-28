#pragma once
#include <stddef.h>
#include <stdint.h>

namespace dragon {
// Rates describe reports processed by this detector, not transmitted RF packets.
// Sampling has no radio side effects. A delayed UI uses the actual elapsed time
// rather than treating all accumulated reports as a one-second burst.
template<size_t Capacity=60> class BleRateHistory {
  static_assert(Capacity>0,"A history needs at least one sample");
  uint32_t rates_[Capacity]{};
  size_t next_=0,count_=0;
  uint32_t previousAt_=0,previousTotal_=0,lastWindow_=0;
  bool initialized_=false;
public:
  void clear(){next_=count_=0;previousAt_=previousTotal_=lastWindow_=0;initialized_=false;}
  bool sample(uint32_t now,uint32_t reports){
    if(!initialized_){previousAt_=now;previousTotal_=reports;initialized_=true;return false;}
    const uint32_t elapsed=now-previousAt_;
    if(elapsed<1000)return false;
    const uint32_t delta=reports-previousTotal_;
    const uint64_t rate=(uint64_t(delta)*1000+elapsed/2)/elapsed;
    rates_[next_]=rate>UINT32_MAX?UINT32_MAX:uint32_t(rate);
    next_=(next_+1)%Capacity;if(count_<Capacity)++count_;
    previousAt_=now;previousTotal_=reports;lastWindow_=elapsed;return true;
  }
  size_t count()const{return count_;}
  uint32_t value(size_t oldestIndex)const{
    return oldestIndex<count_?rates_[(next_+Capacity-count_+oldestIndex)%Capacity]:0;
  }
  uint32_t latest()const{return count_?value(count_-1):0;}
  uint32_t peak()const{uint32_t n=0;for(size_t i=0;i<count_;++i)if(value(i)>n)n=value(i);return n;}
  uint32_t lastWindowMs()const{return lastWindow_;}
};
}
