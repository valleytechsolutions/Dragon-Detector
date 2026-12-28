static void reset(){
 bleSchedule.cancel();status={};advertiser={};now=1000;fail=Failure::None;persistentFailure=false;
 prepareLatency=startLatency=stopLatency=0;
 radioEnabled=resumeRadio=true;channelLock=previousLock=9;restores=0;
}
static void begin(AttackMode mode,uint16_t rate=10,uint16_t seconds=0){
 assert(!status.active);status={};status.active=true;status.attack=mode;
 status.started=now;status.durationSeconds=seconds;resumeRadio=radioEnabled;
 previousLock=channelLock;radioEnabled=false;channelLock=6;
 bleSchedule.begin(bleFormat(mode),now,rate);
}
static void advance(uint32_t at){
 now=at;if(advertiser.active&&int32_t(now-advertiser.expires)>=0)advertiser.active=false;
 if(sessionRunning(now))tickBle(now);
}
static void restored(){assert(!status.active&&!bleSchedule.active()&&!advertiser.active&&radioEnabled&&channelLock==9&&!status.stopUnconfirmed);}
static void shortDwell(){
 for(auto mode:{AttackMode::SwiftPair,AttackMode::FastPair,AttackMode::Samsung,AttackMode::Flipper}){
  reset();begin(mode);advance(1000);assert(advertiser.starts.size()==1&&status.accepted==1);
  assert(advertiser.starts[0].duration==10&&advertiser.starts[0].interval==0&&advertiser.starts[0].mode==mode);
  advance(1009);assert(advertiser.active&&advertiser.starts.size()==1);
  advance(1010);assert(!advertiser.active&&advertiser.starts.size()==1);
  advance(1011);assert(advertiser.starts.size()==2);stop();restored();
 }
}
static void appleDwell(){
 reset();begin(AttackMode::AppleJuice);advance(1000);advance(1009);assert(advertiser.starts.empty());
 advance(1010);assert(advertiser.starts.size()==1&&advertiser.starts[0].duration==500&&advertiser.starts[0].interval==32);
 advance(1509);assert(advertiser.active);advance(1510);assert(!advertiser.active);
 advance(1519);assert(advertiser.starts.size()==1);advance(1520);assert(advertiser.starts.size()==1);
 advance(1529);assert(advertiser.starts.size()==1);advance(1530);assert(advertiser.starts.size()==2);
 stop();restored();
}
static void sourRefresh(){
 reset();begin(AttackMode::SourApple);advance(1000);advance(1039);assert(advertiser.starts.empty());
 advance(1040);assert(advertiser.starts.size()==1&&advertiser.starts[0].duration==60&&advertiser.writes==1);
 advance(1100);advance(1101);assert(advertiser.starts.size()==1&&advertiser.writes==2);
 advance(1140);assert(advertiser.starts.size()==1);advance(1141);assert(advertiser.starts.size()==2);
 advance(1201);advance(1202);assert(advertiser.starts.size()==3&&advertiser.writes==2);stop();restored();
 for(uint32_t base:{0u,0xfffffe00u}){
  bleads::Schedule schedule;schedule.begin(bleads::Format::SourApple,base);
  assert(schedule.poll(base).rebuild);assert(schedule.poll(base+39).action==bleads::Action::None);
  assert(schedule.poll(base+40).action==bleads::Action::Start);assert(schedule.poll(base+100).action==bleads::Action::Stop);
  assert(schedule.poll(base+100).rebuild);assert(schedule.poll(base+140).action==bleads::Action::Start);
  assert(schedule.poll(base+200).action==bleads::Action::Stop);
  auto same=schedule.poll(base+1000);assert(same.action==bleads::Action::Prepare&&!same.rebuild);
  assert(schedule.poll(base+1000).action==bleads::Action::Start);assert(schedule.poll(base+1060).action==bleads::Action::Stop);
  auto refresh=schedule.poll(base+1061);assert(refresh.action==bleads::Action::Prepare&&refresh.rebuild);
  assert(schedule.poll(base+1100).action==bleads::Action::None);assert(schedule.poll(base+1101).action==bleads::Action::Start);
 }
}
static void mixedOrder(){
 reset();begin(AttackMode::BleMix);
 for(uint32_t at=1000;advertiser.starts.size()<12&&at<4000;++at)advance(at);
 const AttackMode expected[]={AttackMode::FastPair,AttackMode::Samsung,AttackMode::SwiftPair,
  AttackMode::SourApple,AttackMode::AppleJuice,AttackMode::Flipper};
 assert(advertiser.starts.size()==12);
 for(unsigned i=0;i<12;++i){const auto& event=advertiser.starts[i];assert(event.mode==expected[i%6]);
  assert(event.duration==(i%6==3?60:i%6==4?500:10));assert(event.interval==(i%6==4?32:0));}
 assert(advertiser.writes==12);stop();restored();
}
static void configurableRates(){
 for(auto mode:{AttackMode::IBeacon,AttackMode::EddystoneUid,AttackMode::EddystoneTlm,AttackMode::BTHome,AttackMode::CustomBle})
 for(uint16_t rate:{uint16_t(1),uint16_t(2),uint16_t(5),uint16_t(10),uint16_t(100)}){
  reset();begin(mode,rate);advance(1000);const unsigned dwell=1000/std::min<unsigned>(rate,10);
  assert(advertiser.starts.size()==1&&advertiser.starts[0].duration==dwell+20&&advertiser.starts[0].interval==160);
  advance(1000+dwell-1);assert(advertiser.starts.size()==1);advance(1000+dwell);assert(!advertiser.active);
  advance(1001+dwell);assert(advertiser.starts.size()==2);stop();restored();
 }
}
static void cancellationAndGeneration(){
 for(unsigned phase=0;phase<4;++phase){
  reset();begin(AttackMode::AppleJuice);
  if(phase>=1)advance(1000);
  if(phase>=2)advance(1010);
  if(phase>=3)advance(1510);
  const auto starts=advertiser.starts.size();stop();restored();advance(5000);assert(advertiser.starts.size()==starts);
  const auto priorRestores=restores;stop();assert(restores==priorRestores);
 }
 bleads::Schedule schedule;schedule.begin(bleads::Format::SwiftPair,0);
 auto prepared=schedule.poll(0);auto delayedStart=schedule.poll(0);assert(schedule.accepts(prepared)&&schedule.accepts(delayedStart));
 schedule.cancel();assert(!schedule.accepts(prepared)&&!schedule.accepts(delayedStart));
 schedule.begin(bleads::Format::SwiftPair,1);assert(!schedule.accepts(delayedStart));
 // A late main loop never issues multiple catch-up starts.
 reset();begin(AttackMode::FastPair);advance(1000);advance(10000);
 assert(advertiser.starts.size()==1&&!advertiser.active);stop();restored();
}
static void failuresAndLifetime(){
 for(auto failure:{Failure::Stop,Failure::Reset,Failure::Mode,Failure::Address,Failure::DataBytes,Failure::Data,Failure::Start}){
  reset();begin(AttackMode::FastPair);fail=failure;advance(1000);restored();
  assert(status.errors==1&&status.accepted==0&&status.error==ESP_FAIL);advance(2000);assert(advertiser.starts.empty());
 }
 reset();begin(AttackMode::AppleJuice);advance(1000);fail=Failure::Start;advance(1010);restored();assert(status.errors==1);
 for(auto mode:{AttackMode::AppleJuice,AttackMode::SourApple,AttackMode::BleMix})for(uint32_t base:{0u,0xffffff00u}){
  reset();now=base;begin(mode,10,1);
  for(uint32_t elapsed=0;elapsed<1000;++elapsed)advance(base+elapsed);
  assert(status.active);advance(base+1000);restored();auto count=advertiser.starts.size();advance(base+5000);assert(advertiser.starts.size()==count);
 }
 reset();begin(AttackMode::AppleJuice,10,0);advance(1000);advance(1010);advance(3601000);assert(status.active);stop();restored();
 reset();radioEnabled=false;begin(AttackMode::FastPair);advance(1000);stop();assert(!radioEnabled&&!status.active&&!bleSchedule.active());
}
static void failedActiveStop(){
 for(auto mode:{AttackMode::FastPair,AttackMode::AppleJuice,AttackMode::IBeacon}){
  reset();begin(mode,1);advance(1000);if(mode==AttackMode::AppleJuice)advance(1010);
  assert(advertiser.active&&status.accepted==1);
  const auto resets=advertiser.resets,stops=advertiser.stops;
  fail=Failure::Stop;persistentFailure=true;stop();
  assert(!status.active&&!bleSchedule.active()&&radioEnabled&&channelLock==9);
  assert(advertiser.active&&advertiser.resets==resets&&advertiser.stops==stops+1);
  assert(status.stopUnconfirmed&&status.error==ESP_FAIL&&status.errors==1);
  assert(std::strstr(status.message,"cleanup unconfirmed"));
  // Cancellation is final even when the controller cannot confirm Stop. There
  // is no retry loop; the last positive-duration controller request expires.
  stop();advance(advertiser.expires-1);assert(advertiser.active&&status.accepted==1);
  advance(advertiser.expires);assert(!advertiser.active);
  advance(now+10000);assert(advertiser.starts.size()==1&&advertiser.stops==stops+1);
 }
 // A rejected scheduled Stop gets one bounded cleanup attempt, then cancels.
 reset();begin(AttackMode::IBeacon,1);advance(1000);fail=Failure::Stop;advance(2000);
 restored();assert(status.errors==1&&status.accepted==1&&advertiser.starts.size()==1);
}
static void operationLatency(){
 for(uint32_t base:{1000u,0xfffffff0u}){
  reset();now=base;prepareLatency=15;startLatency=7;begin(AttackMode::FastPair);
  advance(base);assert(advertiser.starts.size()==1&&advertiser.starts[0].at==base+15&&now==base+22);
  const auto stops=advertiser.stops;advance(base+31);assert(advertiser.stops==stops&&advertiser.starts.size()==1);
  advance(base+32);assert(advertiser.stops==stops+1&&advertiser.starts.size()==1);stop();restored();
  reset();now=base;prepareLatency=15;startLatency=7;stopLatency=3;begin(AttackMode::AppleJuice);
  advance(base);const auto prepared=now;assert(prepared==base+18);
  advance(prepared+9);assert(advertiser.starts.empty());advance(prepared+10);
  const auto started=now;assert(advertiser.starts.size()==1&&advertiser.starts[0].at==prepared+10);
  advance(started+499);assert(advertiser.stops==1);
  advance(started+500);const auto stopped=now;assert(advertiser.stops==2&&stopped==started+503);
  advance(stopped+9);assert(advertiser.writes==1);advance(stopped+10);
  assert(advertiser.writes==2&&advertiser.starts.size()==1);const auto preparedAgain=now;
  advance(preparedAgain+9);assert(advertiser.starts.size()==1);advance(preparedAgain+10);
  assert(advertiser.starts.size()==2);stop();restored();
 }
 bleads::Schedule schedule;schedule.begin(bleads::Format::AppleJuice,100);
 auto old=schedule.poll(100);schedule.cancel();schedule.begin(bleads::Format::AppleJuice,200);
 schedule.poll(200);schedule.completed(old,10000);
 assert(schedule.poll(210).action==bleads::Action::Start);
}
int main(){shortDwell();appleDwell();sourRefresh();mixedOrder();configurableRates();cancellationAndGeneration();failuresAndLifetime();failedActiveStop();operationLatency();
 puts("PASS BLE mode waits, controller intervals/durations, mixed order, Sour refresh/reuse, configured rates, rollover, stale-generation rejection, cancellation, errors, timed/continuous lifetime and radio restoration");}
