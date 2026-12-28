#include "attack_frames.h"
#include "packet_helpers.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <vector>

using dragon::tx::AttackMode;
using Entropy=std::array<uint8_t,96>;
struct Advertisement {std::array<uint8_t,31> bytes{};size_t size=0;};

static Advertisement build(AttackMode mode,const Entropy& entropy){
 std::array<uint8_t,33> guarded;guarded.fill(0xa5);
 const size_t size=dragon::tx::buildBleAttack(guarded.data()+1,31,mode,entropy.data());
 assert(size>0&&size<=31&&guarded.front()==0xa5&&guarded.back()==0xa5);
 for(size_t i=1+size;i<guarded.size();++i)assert(guarded[i]==0xa5);
 assert(dragon::tx::validLegacyAdvert(guarded.data()+1,size));
 // Independently walk every length/type/value field, consuming all bytes.
 size_t offset=1;
 while(offset<1+size){const unsigned length=guarded[offset];assert(length>=1&&length<=size-offset);offset+=1+length;}
 assert(offset==1+size);
 Advertisement result;result.size=size;std::copy_n(guarded.data()+1,size,result.bytes.begin());
 guarded.fill(0xa5);
 assert(dragon::tx::buildBleAttack(guarded.data()+1,size-1,mode,entropy.data())==0);
 for(uint8_t byte:guarded)assert(byte==0xa5);
 return result;
}
static std::vector<unsigned> fieldTypes(const Advertisement& advertisement){
 std::vector<unsigned> types;
 for(size_t offset=0;offset<advertisement.size;offset+=advertisement.bytes[offset]+1)types.push_back(advertisement.bytes[offset+1]);
 return types;
}
static void swiftPair(){
 std::set<size_t> lengths;std::set<uint8_t> alphabet;
 for(unsigned selector=0;selector<256;++selector)for(unsigned letter=0;letter<52;++letter){
  Entropy entropy{};entropy.fill(uint8_t(letter));entropy[0]=uint8_t(selector);
  const auto advertisement=build(AttackMode::SwiftPair,entropy);const auto& b=advertisement.bytes;
  assert(advertisement.size>=8&&advertisement.size<=17&&b[0]+1==advertisement.size);
  assert((fieldTypes(advertisement)==std::vector<unsigned>{0xff}));
  const uint8_t header[]={0xff,6,0,3,0,0x80};assert(!std::memcmp(b.data()+1,header,sizeof(header)));
  lengths.insert(advertisement.size-7);
  for(size_t i=7;i<advertisement.size;++i){assert((b[i]>='a'&&b[i]<='z')||(b[i]>='A'&&b[i]<='Z'));alphabet.insert(b[i]);}
 }
 assert(lengths.size()==10&&*lengths.begin()==1&&*lengths.rbegin()==10&&alphabet.size()==52);
}
static void google(){
 std::set<int> powers;
 const uint8_t fixed[]={3,3,0x2c,0xfe,6,0x16,0x2c,0xfe,0,0xb7,0x27,2,0x0a};
 for(unsigned selector=0;selector<256;++selector){
  Entropy entropy{};entropy[0]=uint8_t(selector);const auto a=build(AttackMode::FastPair,entropy);
  assert(a.size==14&&!std::memcmp(a.bytes.data(),fixed,sizeof(fixed)));
  assert((fieldTypes(a)==std::vector<unsigned>{3,0x16,0x0a}));
  const int power=a.bytes[13]<128?a.bytes[13]:int(a.bytes[13])-256;
  assert(power>=-100&&power<=19);powers.insert(power);
 }
 assert(powers.size()==120&&*powers.begin()==-100&&*powers.rbegin()==19);
}
static void samsung(){
 const std::set<uint8_t> expected={0x1a,0x02,0x03,0x06,0x07,0x08,0x09,0x0b,0x0c,0x11,0x12,0x14,0x16,0x17,0x1c,0x1d,0x20};
 const uint8_t fixed[]={14,0xff,0x75,0,1,0,2,0,1,1,0xff,0,0,0x43};
 std::set<uint8_t> seen;
 for(unsigned selector=0;selector<256;++selector){
  Entropy entropy{};entropy[0]=uint8_t(selector);const auto a=build(AttackMode::Samsung,entropy);
  assert(a.size==15&&!std::memcmp(a.bytes.data(),fixed,sizeof(fixed))&&expected.count(a.bytes[14]));
  seen.insert(a.bytes[14]);
 }
 assert(seen==expected);
}
static void flipper(){
 std::set<uint8_t> services,initials,rest;
 for(unsigned selector=0;selector<256;++selector){
  Entropy entropy{};entropy.fill(uint8_t(selector));const auto a=build(AttackMode::Flipper,entropy);const auto& b=a.bytes;
  assert(a.size==27&&(fieldTypes(a)==std::vector<unsigned>{1,9,2,0x0a,0xff}));
  assert(b[2]==6&&b[3]==6&&b[5]>='A'&&b[5]<='Z');initials.insert(b[5]);
  for(unsigned i=6;i<10;++i){assert(b[i]>='a'&&b[i]<='z');rest.insert(b[i]);}
  assert(b[12]>=0x81&&b[12]<=0x83&&b[13]==0x30&&b[16]==0);services.insert(b[12]);
  // The upstream five-byte field length is deliberately not copied. All nine
  // manufacturer type/data bytes belong to this one complete AD structure.
  assert(b[17]==9);const uint8_t manufacturer[]={0xff,0xba,0x0f,0x4c,0x75,0x67,0x26,0xe1,0x80};
  assert(!std::memcmp(b.data()+18,manufacturer,sizeof(manufacturer)));
 }
 assert(services.size()==3&&initials.size()==26&&rest.size()==26);
}
static void apple(){
 const std::set<uint16_t> models={0x0220,0x0f20,0x1320,0x1420,0x0e20,0x0a20,0x0055,0x0c20,0x1120,0x0520,0x1020,0x0920,0x1720,0x1220,0x1620};
 const std::set<uint8_t> actions={0x27,9,2,0x1e,0x2b,0x2f,1,6,0x20};
 std::set<uint16_t> seenModels;std::set<uint8_t> seenActions;
 // Exercise ten explicit selector classes, not a statistical probability
 // claim about a finite or nonuniform entropy sample.
 for(unsigned branch=0;branch<10;++branch)for(unsigned selector=0;selector<256;++selector){
  Entropy entropy{};entropy[0]=uint8_t(branch);entropy[1]=uint8_t(selector);
  for(unsigned i=2;i<7;++i)entropy[i]=uint8_t(selector+i);
  const auto a=build(AttackMode::AppleJuice,entropy),other=build(AttackMode::SourApple,entropy);
  assert(a.size==other.size&&a.bytes==other.bytes);const auto& b=a.bytes;
  assert((fieldTypes(a)==std::vector<unsigned>{0xff})&&b[2]==0x4c&&b[3]==0);
  if(branch==0){
   assert(a.size==21&&b[4]==7&&b[5]==15&&b[6]==0&&b[20]==0);
   const uint16_t model=(uint16_t(b[7])<<8)|b[8];assert(models.count(model));seenModels.insert(model);
   const uint8_t fixed[]={0xac,0x90,0x85,0x75,0x94,0x65};assert(!std::memcmp(b.data()+9,fixed,sizeof(fixed)));
   assert(!std::memcmp(b.data()+15,entropy.data()+2,5));
  }else{
   assert(a.size==11&&b[4]==0x0f&&b[5]==5&&b[6]==0xc0&&actions.count(b[7]));seenActions.insert(b[7]);
   assert(!std::memcmp(b.data()+8,entropy.data()+2,3));
  }
 }
 assert(seenModels==models&&seenActions==actions&&seenModels.count(0x0055));
}
int main(){
 swiftPair();google();samsung();flipper();apple();
 // Deterministic, varied input also exercises the existing mixed dispatcher
 // and values beyond the explicit catalog indices, without any radio worker.
 uint32_t state=12345;Entropy entropy{};
 for(unsigned sample=0;sample<1000;++sample){
  for(auto& byte:entropy){state=state*1664525+1013904223;byte=uint8_t(state>>24);}
  for(auto mode:{AttackMode::SwiftPair,AttackMode::FastPair,AttackMode::Samsung,AttackMode::Flipper,AttackMode::AppleJuice,AttackMode::SourApple,AttackMode::BleMix})build(mode,entropy);
 }
 uint8_t output[31]{};
 assert(!dragon::tx::buildBleAttack(nullptr,sizeof(output),AttackMode::SwiftPair,entropy.data()));
 assert(!dragon::tx::buildBleAttack(output,sizeof(output),AttackMode::SwiftPair,nullptr));
 std::puts("PASS ordinary BLE catalogs, names, ranges, shared Apple forms, complete AD framing and output bounds; no device I/O");
}
