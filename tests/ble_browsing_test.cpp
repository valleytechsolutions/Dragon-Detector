#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "contacts.h"
#include "ble_insights.h"

static Contact contact(unsigned address,const char* name,int rssi,uint8_t type=0){
  Contact c;c.used=c.ble=true;c.packets=1;c.mac[5]=address;c.addressType=type;c.rssi=rssi;c.seen=1000;
  std::strncpy(c.name,name,sizeof(c.name)-1);c.match.family=dragon::Family::Tracker;return c;
}
int main(){
  using Category=BleContactCategory;using Sort=BleContactSort;
  std::array<Contact,5> list={contact(3,"alpha",-40),contact(2,"ALPHA",-40),contact(1,"Zulu",-70),contact(4,"",-30),contact(2,"alpha",-40,1)};
  std::sort(list.begin(),list.end(),[](const Contact& a,const Contact& b){return bleContactBefore(a,b,Sort::Name);});
  assert(list[0].mac[5]==2&&list[0].addressType==0&&list[1].addressType==1&&list[2].mac[5]==3&&list[3].mac[5]==1&&list[4].mac[5]==4);
  std::reverse(list.begin(),list.end());
  std::sort(list.begin(),list.end(),[](const Contact& a,const Contact& b){return bleContactBefore(a,b,Sort::Signal);});
  assert(list[0].mac[5]==4&&list[1].mac[5]==2&&list[1].addressType==0&&list[2].addressType==1&&list[3].mac[5]==3&&list[4].mac[5]==1);
  for(const auto& a:list){assert(!bleContactBefore(a,a,Sort::Name));for(const auto& b:list)if(bleContactBefore(a,b,Sort::Name))assert(!bleContactBefore(b,a,Sort::Name));}
  auto c=contact(9,"test",-60);assert(bleContactVisible(c,Category::FindMy,true,60999));
  assert(!bleContactVisible(c,Category::FindMy,true,61000));assert(bleContactVisible(c,Category::FindMy,false,61000));
  assert(!bleContactVisible(c,Category::All,false,61000));assert(!bleContactVisible(c,Category::IBeacon,false,2000));
  c.match.family=dragon::Family::IBeacon;assert(bleContactVisible(c,Category::IBeacon,true,2000));assert(!bleContactVisible(c,Category::FindMy,false,2000));
  c.seen=UINT32_MAX-999;assert(bleContactVisible(c,Category::IBeacon,true,58999));assert(!bleContactVisible(c,Category::IBeacon,true,59000));
  c.ble=false;assert(!bleContactVisible(c,Category::IBeacon,false,100));c.ble=true;c.packets=0;assert(!bleContactVisible(c,Category::IBeacon,false,100));c.packets=1;c.used=false;assert(!bleContactVisible(c,Category::IBeacon,false,100));
  // Selection is a complete identity, never the slot that happened to draw it.
  ContactCache cache;const auto key=keyOf(list[1]);cache.remember(key,1);assert(cache.lookup(key,list.data())==1);
  list[1].addressType=3;assert(cache.lookup(key,list.data())==-1);assert(!(keyOf(list[1])==key));

  dragon::ibeacon::Identity identity;assert(dragon::ibeacon::parseUuid("00112233-4455-6677-8899-aabbccddeeff",identity.uuid));
  identity.major=65535;identity.minor=0;identity.power=-59;uint8_t encoded[30];assert(dragon::ibeacon::encode(encoded,sizeof(encoded),identity)==30);
  auto d=dragon::lab::inspectAdvertisement(encoded,30,30);assert(d.valid&&d.hasIBeacon&&d.beacon.major==65535&&d.beacon.minor==0&&d.beacon.power==-59);
  assert(!memcmp(d.beacon.uuid,identity.uuid,16));char description[240];dragon::lab::describeIBeacon(d,description,sizeof(description),false);
  assert(strstr(description,"00112233-4455-6677-8899-aabbccddeeff")&&strstr(description,"Major: 65535 / Minor: 0")&&strstr(description,"-59 dBm at 1 m"));
  dragon::lab::describeIBeacon(d,description,sizeof(description),true);assert(strstr(description,"hidden")&&!strstr(description,"00112233")&&!strstr(description,"65535"));
  char tiny[2]={'x','y'};dragon::lab::describeIBeacon(d,tiny,1,false);assert(tiny[0]==0&&tiny[1]=='y');
  // Complete fields in scan response and extended payloads remain inspectable.
  std::vector<uint8_t> extended={2,9,'X'};extended.insert(extended.end(),encoded,encoded+30);
  d=dragon::lab::inspectAdvertisement(extended.data(),extended.size(),3);assert(d.valid&&d.hasIBeacon);
  d=dragon::lab::inspectAdvertisement(extended.data(),extended.size(),extended.size());assert(d.valid&&d.hasIBeacon);
  d=dragon::lab::inspectAdvertisement(extended.data(),extended.size(),10);assert(!d.valid&&!d.hasIBeacon);
  d=dragon::lab::inspectAdvertisement(encoded,29,29);assert(!d.valid&&!d.hasIBeacon);
  extended.insert(extended.end(),encoded,encoded+30);d=dragon::lab::inspectAdvertisement(extended.data(),extended.size(),33);assert(d.valid&&!d.hasIBeacon);
  dragon::lab::describeIBeacon(d,description,sizeof(description),false);assert(!description[0]);
  encoded[7]=3;d=dragon::lab::inspectAdvertisement(encoded,30,30);assert(d.valid&&!d.hasIBeacon);
  puts("PASS BLE sort/filter boundaries, full address identity, passive iBeacon decoding, segmentation, duplicate rejection and privacy formatting");
}
