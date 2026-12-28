#pragma once
#include "monitor.h"
#include "tracking.h"

struct Contact {
#ifdef BOARD_WAVESHARE_P4_KNOB
  uint8_t apSecurity=0;
  bool connectable=false;
#endif
  bool used=false,ble=false; uint8_t addressType=0,advChannel=0,mac[6]{}; char name[64]{};
  int16_t rssi=-100; uint8_t channel=0,rxChannel=0; uint32_t seen=0,firstSeen=0,packets=0,lastLog=0;
  dragon::Match match{dragon::Family::Wifi,dragon::Confidence::None,""};
  dragon::SignalTrack signal; uint32_t matchedAt=0,matchSince=0; uint16_t matchHits=0; bool signatureAlerted=false; uint16_t alertRevision=0; // alert decision made for this evidence run
  uint32_t wifiAlerts=0,lastWifiAlert=0;
  dragon::Family trafficFamily=dragon::Family::Deauth;
  char trafficEvidence[128]{};
  float radarX=0,radarY=0,plotRadius=0;
  uint16_t radarColor=0;
  dragon::Family radarColorFamily=dragon::Family::Count;
  dragon::DroneInfo drone;dragon::SignalHistory trace;
  uint32_t historyAt=0;dragon::Family historyFamily=dragon::Family::Count;
};
#ifdef BOARD_M5DIAL
constexpr size_t MAX_CONTACTS=32;
#else
constexpr size_t MAX_CONTACTS=384;
#endif
// Full profiles use PSRAM; Dial keeps a bounded 32-contact internal pool.
// This leaves internal RAM for radio,
// USB, LVGL and DMA. Constructed during setup after PSRAM is initialized.
struct ContactStore {
  Contact* data=nullptr;
  Contact* begin(){return data;}
  Contact* end(){return data?data+MAX_CONTACTS:data;}
  Contact& operator[](size_t index){return data[index];}
};
inline dragon::DeviceKey keyOf(const Contact& c){dragon::DeviceKey k;memcpy(k.mac,c.mac,6);k.radio=c.ble;k.addressType=c.ble?c.addressType:0;return k;}
inline uint32_t contactHash(const dragon::DeviceKey& key){uint32_t hash=2166136261u;for(uint8_t b:key.mac)hash=(hash^b)*16777619u;return ((hash^key.radio)*16777619u^key.addressType)*16777619u;}
// A collision is a cache miss, never a merged identity. Slot reuse is checked
// against the complete key before returning cached results.
struct ContactCache {
  uint16_t slots[1024]{};
  int lookup(const dragon::DeviceKey& key,const Contact* entries)const {
    uint16_t value=slots[contactHash(key)%1024];
    return value && entries[value-1].used && keyOf(entries[value-1])==key?value-1:-1;
  }
  void remember(const dragon::DeviceKey& key,size_t index){slots[contactHash(key)%1024]=index+1;}
};
inline bool trafficFresh(const Contact& c,uint32_t now){return c.wifiAlerts && uint32_t(now-c.lastWifiAlert)<30000;}
// Visibility is deliberately independent of audible-alert confidence and the
// repeat-evidence gate. A fleeting, valid observation still deserves a dot.
inline bool candidateVisible(const Contact& c,uint32_t now,const dragon::DetectorSettings& settings,bool all,bool ignore,bool watch){
  if(c.match.family==dragon::Family::Adult&&!settings.enabled(dragon::Family::Adult))return false;
  if(!c.used || !c.packets || ignore || uint32_t(now-c.seen)>=30000)return false;
  bool signature=c.match.confidence!=dragon::Confidence::None && c.matchHits && uint32_t(now-c.matchedAt)<30000;
  return watch || (settings.enabled(c.match.family)&&(all||signature)) || (trafficFresh(c,now)&&settings.enabled(c.trafficFamily));
}
// Retain an intermittent, previously classified signal as an explicitly stale
// marker. This never refreshes evidence or qualifies it for alerts/hunt audio.
inline bool recentCandidateVisible(const Contact& c,uint32_t now,const dragon::DetectorSettings& settings,bool ignore,bool watch){
  if(c.match.family==dragon::Family::Adult&&!settings.enabled(dragon::Family::Adult))return false;
  const uint32_t age=uint32_t(now-c.seen);
  if(!c.used||!c.packets||ignore||age<30000||age>=120000)return false;
  return watch || (settings.enabled(c.match.family)&&c.match.confidence!=dragon::Confidence::None&&c.matchHits&&uint32_t(now-c.matchedAt)<120000);
}
inline dragon::Family visibleFamily(const Contact& c,uint32_t now,uint32_t families=0xffffffffu){return trafficFresh(c,now)&&(families&(1u<<unsigned(c.trafficFamily)))?c.trafficFamily:c.match.family;}
// A DSSS beacon is often decoded one or two channels away from where it was
// sent, so the receive channel is a poor Hunt lock. Prefer the channel the
// frame itself states (DS Parameter Set). Only an AP's beacon/probe response
// is remembered: a probing station names each channel it visits. The receive
// channel is kept for diagnostics and RSSI samples are not rejected. An AP
// that moves to channel 12-14 is forgotten, so the lock follows where its
// frames are still received instead of the channel it left.
inline bool radarChannel(uint8_t channel){return channel>=1&&channel<=11;}
inline void noteChannel(Contact& c,uint8_t received,uint8_t advertised,bool remember){
  c.rxChannel=received;if(remember&&advertised>=12&&advertised<=14)c.advChannel=0;
  if(!radarChannel(advertised))advertised=0;
  if(advertised&&remember)c.advChannel=advertised;
  c.channel=advertised?advertised:c.advChannel?c.advChannel:received;
}
// Replacement order for a full table; the highest score goes first and 0 is
// protected. Long-silent contacts, then unwatched ones, then unclassified
// contacts the radar is not showing, then lower family priority, then age.
// Without the third term a crowd of anonymous addresses and a classified
// low-priority contact (a tracker) were ranked by family alone.
inline uint32_t evictionScore(const Contact& c,uint32_t now,bool watched,bool visible,dragon::Family incoming){
  uint32_t age=std::min<uint32_t>(uint32_t(now-c.seen),3600000);
  // New tracker addresses cannot evict a live higher-priority detection.
  if(age<30000&&dragon::familyPriority(c.match.family)>dragon::familyPriority(incoming))return 0;
  bool classified=c.match.confidence!=dragon::Confidence::None&&c.matchHits;
  return 1 + age + (age>=30000?200000000u:0) + (!watched?100000000u:0) + (!classified&&!visible?50000000u:0) + (100-dragon::familyPriority(c.match.family))*100000u;
}
inline bool huntSweep(const Contact& c,uint32_t now){return !c.ble && (!c.packets || uint32_t(now-c.seen)>=12000);}
inline bool preferContact(const Contact& a,const Contact& b,uint32_t now){
  bool staleA=uint32_t(now-a.seen)>=30000,staleB=uint32_t(now-b.seen)>=30000;
  if(staleA!=staleB)return !staleA;
  unsigned pa=dragon::familyPriority(a.match.family),pb=dragon::familyPriority(b.match.family);
  if(pa!=pb)return pa>pb;
  if(trafficFresh(a,now)!=trafficFresh(b,now))return trafficFresh(a,now);
  if(a.match.confidence!=b.match.confidence)return a.match.confidence>b.match.confidence;
  if(a.rssi!=b.rssi)return a.rssi>b.rssi;
  return contactHash(keyOf(a))<contactHash(keyOf(b));
}
// Explicit BLE browsing never changes radar priorities or alert eligibility.
enum class BleContactSort:uint8_t { Signal,Name };
enum class BleContactCategory:uint8_t { All,FindMy,IBeacon };
inline bool bleContactVisible(const Contact& c,BleContactCategory category,bool recentOnly,uint32_t now){
  if(!c.used||!c.ble||!c.packets)return false;
  if((category==BleContactCategory::All||recentOnly)&&uint32_t(now-c.seen)>=60000)return false;
  return category==BleContactCategory::All ||
    (category==BleContactCategory::FindMy&&c.match.family==dragon::Family::Tracker) ||
    (category==BleContactCategory::IBeacon&&c.match.family==dragon::Family::IBeacon);
}
inline bool bleContactBefore(const Contact& a,const Contact& b,BleContactSort sort){
  if(sort==BleContactSort::Signal){if(a.rssi!=b.rssi)return a.rssi>b.rssi;}
  else {
    // ASCII folding is deterministic on every board; missing names sort last.
    if(bool(a.name[0])!=bool(b.name[0]))return a.name[0]!=0;
    for(size_t i=0;i<sizeof(a.name);++i){
      auto fold=[](unsigned char c){return c>='A'&&c<='Z'?unsigned(c-'A'+'a'):unsigned(c);};
      unsigned ca=fold(a.name[i]),cb=fold(b.name[i]);
      if(ca!=cb)return ca<cb;if(!ca)break;
    }
  }
  int mac=memcmp(a.mac,b.mac,sizeof(a.mac));if(mac)return mac<0;
  if(a.ble!=b.ble)return a.ble<b.ble;
  return a.addressType<b.addressType;
}
