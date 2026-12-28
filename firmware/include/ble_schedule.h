#pragma once
#include <stdint.h>

namespace dragon::bleads {
// Ordinary advertising cadence from Marauder develop ab440257. The detector
// retains its shared, nonconnectable BLE stack: no stack teardown or random
// connectability. Zero requests that stack's controller interval defaults.
enum class Format : uint8_t {SwiftPair,FastPair,Samsung,Flipper,AppleJuice,SourApple,Mixed,Configured};
enum class Action : uint8_t {None,Prepare,Start,Stop};
struct Timing {uint16_t setupMs,dwellMs,recoveryMs,intervalUnits;};
inline constexpr bool fixed(Format f){return f!=Format::Configured;}
inline constexpr Timing timing(Format f,uint16_t rate=10){
 switch(f){
 case Format::AppleJuice:return {10,500,10,32};
 case Format::SourApple:return {40,60,0,0};
 case Format::Configured:return {0,uint16_t(1000/(rate<1?1:rate>10?10:rate)),0,160};
 default:return {0,10,0,0};
 }
}
inline const char* description(Format f){
 switch(f){
 case Format::AppleJuice:return "10 ms setup / 500 ms dwell / 10 ms pause";
 case Format::SourApple:return "40 ms refresh setup / 60 ms dwell";
 case Format::Mixed:return "Sequential Google / Samsung / Swift / Sour / Juice / Flipper";
 case Format::Configured:return "Configurable payload refresh / 100 ms controller interval";
 default:return "10 ms advertising dwell / controller defaults";
 }
}
struct Step {
 Action action=Action::None;Format format=Format::Configured;
 uint64_t generation=0;uint16_t intervalUnits=0,durationMs=0;
 bool rebuild=false;
};
class Schedule {
 enum class Phase : uint8_t {Idle,Prepare,Setup,Advertising,Recovery};
 Phase phase_=Phase::Idle;Format mode_=Format::Configured,format_=Format::Configured;
 Timing timing_{};uint16_t rate_=10;unsigned mixed_=0;
 uint32_t since_=0,entry_=0,sourEpoch_=0;
 bool rebuild_=false,sourReady_=false,sourEpochSet_=false,sourRefresh_=false;
 uint64_t generation_=0;
 Step event(Action action)const{return {action,format_,generation_,timing_.intervalUnits,
   uint16_t(timing_.dwellMs+(format_==Format::Configured?20:0)),rebuild_};}
 Format nextFormat()const{
  constexpr Format order[]={Format::FastPair,Format::Samsung,Format::SwiftPair,
    Format::SourApple,Format::AppleJuice,Format::Flipper};
  return mode_==Format::Mixed?order[mixed_]:mode_;
 }
public:
 void begin(Format mode,uint32_t now,uint16_t rate=10){
  ++generation_;mode_=mode;rate_=rate;mixed_=0;since_=now;phase_=Phase::Prepare;
  sourReady_=sourEpochSet_=sourRefresh_=false;sourEpoch_=0;
 }
 void cancel(){++generation_;phase_=Phase::Idle;sourReady_=sourEpochSet_=sourRefresh_=false;}
 bool active()const{return phase_!=Phase::Idle;}
 bool accepts(const Step& step)const{return active()&&step.action!=Action::None&&step.generation==generation_;}
 // Controller calls can take time. Waiting starts when the successful call
 // returns, so preparation/start/stop latency never consumes the next phase.
 void completed(const Step& step,uint32_t now){
  if(!accepts(step))return;
  if((step.action==Action::Prepare&&phase_==Phase::Setup)||
     (step.action==Action::Start&&phase_==Phase::Advertising)||
     (step.action==Action::Stop&&phase_==Phase::Recovery))since_=now;
 }
 Step poll(uint32_t now){
  if(phase_==Phase::Idle)return {};
  if(phase_==Phase::Recovery){
   if(uint32_t(now-since_)<timing_.recoveryMs)return {};
   if(mode_==Format::Mixed)mixed_=(mixed_+1)%6;
   phase_=Phase::Prepare;
  }
  if(phase_==Phase::Prepare){
   format_=nextFormat();timing_=timing(format_,rate_);entry_=since_=now;rebuild_=true;
   if(format_==Format::SourApple){
    sourRefresh_=!sourEpochSet_||uint32_t(now-sourEpoch_)>1000;
    rebuild_=!sourReady_||sourRefresh_;sourReady_=true;
    if(!rebuild_)timing_.setupMs=0;
   }else{
    // Another format replaced the shared controller data. Never reuse a stale
    // Sour initialization flag across a mixed-format switch.
    sourReady_=false;sourRefresh_=false;
   }
   phase_=Phase::Setup;return event(Action::Prepare);
  }
  if(phase_==Phase::Setup){
   if(uint32_t(now-since_)<timing_.setupMs)return {};
   since_=now;phase_=Phase::Advertising;return event(Action::Start);
  }
  if(phase_==Phase::Advertising){
   if(uint32_t(now-since_)<timing_.dwellMs)return {};
   since_=now;phase_=Phase::Recovery;
   if(format_==Format::SourApple&&sourRefresh_){sourEpoch_=entry_;sourEpochSet_=true;sourReady_=false;}
   return event(Action::Stop);
  }
  return {};
 }
};
}
