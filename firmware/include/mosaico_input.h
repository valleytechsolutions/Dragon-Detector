#pragma once
#include <cstdint>

namespace dragon {
// Quiet CST9220 polls are not lifts. Faults cancel a gesture and require a
// positively decoded lift before a held finger can acquire another control.
class MosaicoPointer {
 public:
  enum class Sample { Report, Idle, Fault };
  struct State { bool down=false,cancel=false; uint16_t x=0,y=0; };
  State update(Sample sample,bool pressed,uint16_t x,uint16_t y,uint32_t now) {
    if(sample==Sample::Report && pressed && (x>=480 || y>=480))sample=Sample::Fault;
    if(sample==Sample::Fault){
      ++errors;
      if(!faulting){faulting=true;faultAt=now;}
      if(uint32_t(now-faultAt)>=120)cancel(true);
    }else if(sample==Sample::Report){
      faulting=false;
      if(!pressed){down=false;waitForLift=false;}
      else if(!waitForLift){down=true;lastX=x;lastY=y;}
    }
    const State state{down,pendingCancel,lastX,lastY};pendingCancel=false;return state;
  }
  void cancel(bool requireLift) {
    if(!waitForLift){pendingCancel=true;++cancellations;}
    waitForLift=waitForLift||requireLift||down;down=false;
  }
  void viewChanged(){cancel(down);}
  bool awaitingLift()const{return waitForLift;}
  bool held()const{return down;}
  bool sustainedFault(uint32_t now)const{return faulting&&uint32_t(now-faultAt)>=120;}
  uint32_t errors=0,cancellations=0;
 private:
  bool down=false,waitForLift=false,pendingCancel=false,faulting=false;
  uint16_t lastX=0,lastY=0;
  uint32_t faultAt=0;
};
}
