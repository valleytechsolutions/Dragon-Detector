"""Fault-inject the production radio, BLE Lab and USB put recovery paths.

The real radio.cpp, ble_lab.cpp and main.cpp bodies are compiled with fake
NimBLE, Wi-Fi, GATT peer and SD transports. No radio, serial port or card is used.
- Bluetooth that fails at boot or after a BLE Lab session leaves a Wi-Fi radar
  that follows mode changes and charges no BLE listening time, and nothing
  posts to the missing NimBLE host (wardrive, radar restart).
- A saved profile failing its CRC or layout check never reaches the workspace.
- A long GATT read ends at the value limit; Stop, or a peer silent for 30 s,
  ends the wait. A slow peer that keeps answering keeps its read.
- `lab forget` removes a bond given in either address form `lab inspect` takes.
- A USB put interrupted by a reset does not block the next put to that path.
"""
from pathlib import Path
import argparse
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
root = Path(__file__).resolve().parents[1]
work = root / '.work' / 'radio-ble-recovery'
work.mkdir(parents=True, exist_ok=True)
src = root / 'firmware/src'


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def build(name, source, extra=()):
    cpp, exe = work / (name + '.cpp'), work / (name + '.exe')
    cpp.write_text(source, encoding='utf-8')
    subprocess.run(compiler + ['-UNDEBUG', '-std=c++17', '-O1', '-Ifirmware/include', '-Ilib/opendroneid/src', str(cpp), *extra, '-o', str(exe)],
                   cwd=root, check=True)
    subprocess.run([str(exe)], cwd=root, check=True)


radio = (src / 'radio.cpp').read_text(encoding='utf-8')
scan = radio[radio.index('enum class ScanAction'):radio.index('#endif', radio.index('static bool scanCommand('))]
# Mosaico's native radioApplyMode and radioRebindBle come first; the shared ones follow its #else.
shared = radio[radio.index('#else', radio.index('bool radioRebindBle(){')):]
radio_source = r'''
#include "radio_schedule.h"
#include "recon_modes.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
constexpr int ESP_OK=0,WIFI_SECOND_CHAN_NONE=0,pdTRUE=1;constexpr uint32_t portMAX_DELAY=0xffffffff;
// FreeRTOS: a NULL handle trips configASSERT; an untaken give would block forever.
struct StaticSemaphore_t {int unused;};struct Semaphore {int count=0;};using SemaphoreHandle_t=Semaphore*;
Semaphore semaphoreStore;unsigned semaphoresCreated=0;
SemaphoreHandle_t xSemaphoreCreateBinaryStatic(StaticSemaphore_t*){++semaphoresCreated;return &semaphoreStore;}
int xSemaphoreTake(SemaphoreHandle_t s,uint32_t){assert(s&&"NULL semaphore");assert(s->count&&"blocks forever");s->count=0;return pdTRUE;}
int xSemaphoreGive(SemaphoreHandle_t s){s->count=1;return pdTRUE;}
// NimBLE: the default event queue exists only while the host task runs.
struct ble_npl_event {void(*fn)(ble_npl_event*)=nullptr;};struct ble_npl_eventq {bool live=false;} hostQueue;
ble_npl_eventq* nimble_port_get_dflt_eventq(){return &hostQueue;}
void ble_npl_event_init(ble_npl_event* e,void(*fn)(ble_npl_event*),void*){e->fn=fn;}
void ble_npl_eventq_put(ble_npl_eventq* q,ble_npl_event* e){assert(q->live&&"no NimBLE host");assert(e->fn);e->fn(e);}
struct NimBLEScan {
  bool scanning=false,active=false;unsigned starts=0;
  bool start(uint32_t,bool,bool){scanning=true;++starts;return true;}bool stop(){scanning=false;return true;}
  void clearResults(){}void setActiveScan(bool a){active=a;}void setMaxResults(int){}bool isScanning(){return scanning;}
  void setScanCallbacks(void*,bool){}void setInterval(int){}void setWindow(int){}
} scanObject;
struct NimBLEDevice {
  static bool initOk;
  static bool init(const char*){if(!initOk)return false;hostQueue.live=true;return true;}
  static NimBLEScan* getScan(){return &scanObject;}
};
bool NimBLEDevice::initOk=true;int bleCallbacks;
// nimble_callbacks.h outside the Mosaico build.
void setBleCallbacks(NimBLEScan* scan,int& callbacks,bool duplicates){scan->setScanCallbacks(&callbacks,duplicates);}
uint32_t now=1000;uint32_t millis(){return now;}
bool radioEnabled=true,blePhase=false,activeBle=false,fox=false,promiscuous=false;
static bool standby=false,surveyListen=false,wardriveTransition=false,wifiUp=true,configuredActive=false;
void* queue=(void*)1;NimBLEScan* scanner=nullptr;
static dragon::WifiSweep wifiSweep;static dragon::RadioSchedule schedule;
struct Contact {bool ble=false;} contacts[4];int trackedContact=-1;
uint8_t wifiChannel=1,channelLock=0;uint32_t lastHop=0,lastAccounting=0,bleListenMs=0,wifiListenMs=0,channelDwellMs[15]{};
unsigned hops=0;std::vector<std::string> alerts;std::atomic<bool> wardriveScanning{false};
dragon::ReconMode mode=dragon::ReconMode::Radar;
dragon::ReconMode reconMode(){return mode;}uint8_t reconRadio(){return dragon::reconModes[unsigned(mode)].radio;}
uint16_t reconHopDwell(){return 180;}uint8_t reconNextChannel(uint8_t c){return c%11+1;}
bool bleLabOwnsRadio(){return false;}bool reconOwnsRadio(){return false;}bool wardriveBusy(){return false;}
void setFoxTransmit(bool){}void discardQueued(){}void drain(bool){}
bool visitWifi=false,visitBle=false;void maintainVisits(bool wifi,bool ble,uint32_t){visitWifi=wifi;visitBle=ble;}
bool huntSweep(const Contact&,uint32_t){return false;}
void addAlert(const char* title,const char*){alerts.push_back(title);}
int esp_wifi_set_promiscuous(bool on){promiscuous=on;return ESP_OK;}
int esp_wifi_set_channel(uint8_t,int){++hops;return ESP_OK;}
struct {void tick(){}void listen(uint32_t,uint32_t){}} nearby;
namespace noderadio {bool owned=false;void loop(uint32_t){}}
''' + scan + '\n' + function(radio, 'void setRadio(bool enabled){') + '\n' + \
    function(radio, 'bool radioWardrive(bool enabled){') + '\n' + function(radio, 'void radioLoop(){') + '\n' + \
    function(radio, 'bool radioDriversUp(){return queue&&scanner;}') + '\n' + function(shared, 'void radioApplyMode(){') + '\n' + \
    function(shared, 'bool radioRebindBle(){') + r'''
void run(uint32_t ms){for(uint32_t t=0;t<ms;t+=100){now+=100;radioLoop();}}
int main(){
 // Boot: Wi-Fi started, NimBLEDevice::init failed. The radar promised Wi-Fi only.
 setRadio(true);
 assert(radioEnabled&&promiscuous&&!blePhase&&alerts.empty());
 unsigned before=hops;run(10000);
 assert(promiscuous&&!blePhase&&hops>=before+40&&wifiListenMs>=9900&&bleListenMs==0&&alerts.empty());
 // No BLE scan runs, so BLE visits are not charged listening time (and not closed as departed).
 assert(visitWifi&&!visitBle);
 // Wardrive scans Bluetooth too: refuse instead of posting to a NimBLE host that never started.
 // wardriveLoop then calls radioWardrive(false), which must restore this radar, not an older session's.
 channelLock=5;assert(!radioDriversUp()&&!radioWardrive(true)&&radioEnabled&&promiscuous&&!wardriveScanning);
 assert(radioWardrive(false)&&channelLock==5&&trackedContact==-1&&radioEnabled&&promiscuous&&!wardriveScanning);channelLock=0;
 // A Bluetooth-only mode without Bluetooth stays quiet; it does not capture Wi-Fi instead.
 mode=dragon::ReconMode::Ble;setRadio(true);assert(radioEnabled&&!promiscuous&&!blePhase);run(1000);assert(!promiscuous&&!visitWifi&&!visitBle);
 // Mode changes (recon mode, capture start/stop) reach the Wi-Fi radar through radioApplyMode.
 mode=dragon::ReconMode::Radar;radioApplyMode();assert(radioEnabled&&promiscuous&&!blePhase);
 before=hops;wifiListenMs=0;run(10000);assert(promiscuous&&hops>=before+40&&wifiListenMs>=9900&&alerts.empty());
 mode=dragon::ReconMode::Wifi;radioApplyMode();assert(promiscuous);run(1000);assert(promiscuous);
 mode=dragon::ReconMode::Ble;radioApplyMode();assert(radioEnabled&&!promiscuous);run(1000);assert(!promiscuous);
 mode=dragon::ReconMode::Radar;setRadio(false);assert(!radioEnabled&&!promiscuous);run(1000);assert(!promiscuous);
 // Wi-Fi itself failed: the radar stays off.
 wifiUp=false;radioEnabled=false;setRadio(true);assert(!radioEnabled&&!promiscuous);wifiUp=true;
 // A BLE Lab rebind on such a device brings Bluetooth up and creates the scan semaphore it needs.
 assert(radioRebindBle()&&scanner==&scanObject&&semaphoresCreated==1&&radioDriversUp());
 setRadio(true);assert(radioEnabled&&blePhase&&scanObject.scanning&&!promiscuous);
 run(100);assert(visitWifi&&visitBle);run(2400);assert(!blePhase&&promiscuous);run(10000);assert(scanObject.starts>=2&&alerts.empty());
 // The next lab session deinitialises NimBLE and the controller does not start again.
 setRadio(false);hostQueue.live=false;NimBLEDevice::initOk=false;
 assert(!radioRebindBle()&&!scanner&&!blePhase&&alerts.size()==1&&alerts[0]=="Bluetooth unavailable");
 setRadio(true);assert(radioEnabled&&promiscuous&&!blePhase);run(100);assert(visitWifi&&!visitBle);
 const unsigned starts=scanObject.starts;run(10000);assert(scanObject.starts==starts&&promiscuous&&alerts.size()==1);
 assert(!radioWardrive(true)&&semaphoresCreated==1);
 // A later successful restart reuses the existing semaphore.
 NimBLEDevice::initOk=true;assert(radioRebindBle()&&semaphoresCreated==1);setRadio(true);assert(blePhase&&!promiscuous);
 puts("PASS radio: Wi-Fi-only radar after BLE init/rebind failure follows mode changes, wardrive refusal, no post to a missing NimBLE host");
}
'''
build('radio', radio_source)

lab = (src / 'ble_lab.cpp').read_text(encoding='utf-8')
read_chunk = lab[lab.index('struct ReadContext'):lab.index('struct Advertisement')]
forget = next(line for line in lab.splitlines() if 'c.startsWith("lab forget ")' in line)
lab_source = r'''
#include "ble_profile.h"
#include "attack_frames.h"
#include <algorithm>
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
using namespace dragon::lab;
struct String:std::string {
  String(const char* s):std::string(s){}String(std::string s):std::string(std::move(s)){}
  bool startsWith(const char* p)const{return rfind(p,0)==0;}
};
std::map<std::string,std::vector<uint8_t>> files;
struct File {
  std::vector<uint8_t>* data=nullptr;size_t at=0;
  explicit operator bool()const{return data;}size_t size()const{return data?data->size():0;}
  size_t read(uint8_t* out,size_t n){size_t k=std::min(n,data->size()-at);memcpy(out,data->data()+at,k);at+=k;return k;}
  void close(){data=nullptr;}
};
struct {File open(const String& p){File f;auto i=files.find(p);if(i!=files.end())f.data=&i->second;return f;}} recon;
bool storeReady=true,owned=false;
void* ps_calloc(size_t n,size_t size){return calloc(n,size);}
''' + function(lab, 'String path(const char* name){') + '\n' + function(lab, 'bool readProfile(const char* name,Profile& p){') + r'''
// GATT transport. The peer model follows ble_gattc_read_long_rx_read_rsp in the
// bundled NimBLE 2.3.6: another Read Blob while each answer fills MTU-1 bytes,
// until a short answer, an error or a non-zero return from the application.
struct os_mbuf {std::vector<uint8_t> bytes;};
#define OS_MBUF_PKTLEN(om) ((om)->bytes.size())
int os_mbuf_copydata(const os_mbuf* om,int off,int len,void* out){memcpy(out,om->bytes.data()+off,len);return 0;}
struct ble_gatt_error {uint16_t status,att_handle;};struct ble_gatt_attr {uint16_t handle,offset;os_mbuf* om;};
using ble_gatt_attr_fn=int(uint16_t,const ble_gatt_error*,ble_gatt_attr*,void*);
constexpr int BLE_HS_ETIMEOUT=13,BLE_HS_EDONE=14,BLE_ATT_ERR_ATTR_NOT_LONG=0x0b,pdTRUE=1;
#define BLE_HS_ATT_ERR(x) (0x100+(x))
#define pdMS_TO_TICKS(ms) (ms)
constexpr uint32_t portMAX_DELAY=0xffffffff;
uint32_t now=0;uint32_t millis(){return now;}
struct Semaphore {int count=0;} done;using SemaphoreHandle_t=Semaphore*;SemaphoreHandle_t readDone=&done;
// A slow peer answers each Read Blob request `slowGap` ms after the previous answer.
// With slowStallAfter set it goes silent after that many answers.
ble_gatt_attr_fn* slowCb=nullptr;void* slowArg=nullptr;uint16_t slowOffset=0;uint32_t slowAt=0,slowGap=0;size_t slowLength=0;unsigned slowStallAfter=0;
void slowTick(){
  if(!slowCb||now<slowAt||(slowStallAfter&&slowOffset>=slowStallAfter*22u))return;
  size_t n=std::min<size_t>(22,slowLength>slowOffset?slowLength-slowOffset:0);os_mbuf om;om.bytes.assign(n,0x5a);
  ble_gatt_error ok{0,0};ble_gatt_attr attr{1,slowOffset,&om};
  if(slowCb(1,&ok,&attr,slowArg)){slowCb=nullptr;return;}
  if(n<22){ble_gatt_error end{BLE_HS_EDONE,0};slowCb(1,&end,nullptr,slowArg);slowCb=nullptr;return;}
  slowOffset+=n;slowAt=now+slowGap;
}
// A wait with nothing given lets fake time pass; an unbounded one would hang the worker.
int xSemaphoreTake(SemaphoreHandle_t s,uint32_t ticks){if(s->count){s->count=0;return pdTRUE;}assert(ticks!=portMAX_DELAY&&"waits forever");now+=ticks;slowTick();return 0;}
int xSemaphoreGive(SemaphoreHandle_t s){s->count=1;return pdTRUE;}
struct NimBLEClient {unsigned disconnects=0;uint16_t getConnHandle(){return 1;}int disconnect(){++disconnects;return 0;}} link;
NimBLEClient* client=&link;std::atomic<bool> cancelled{false};
enum class Peer {Value,Endless,Silent,Slow} peer=Peer::Value;size_t peerLength=0;unsigned responses=0;
ble_gatt_attr_fn* lateCallback=nullptr;void* lateArg=nullptr;
int ble_gattc_read_long(uint16_t conn,uint16_t handle,uint16_t,ble_gatt_attr_fn* cb,void* arg){
  if(peer==Peer::Silent){lateCallback=cb;lateArg=arg;return 0;}
  if(peer==Peer::Slow){slowCb=cb;slowArg=arg;slowOffset=0;slowAt=now+slowGap;slowLength=peerLength;return 0;}
  const uint16_t mtu=23;uint16_t offset=0;
  for(responses=1;responses<100000;++responses){
    size_t n=peer==Peer::Endless?mtu-1:std::min<size_t>(mtu-1,peerLength>offset?peerLength-offset:0);
    os_mbuf om;om.bytes.assign(n,uint8_t('A'+responses%26));ble_gatt_error ok{0,0};ble_gatt_attr attr{handle,offset,&om};
    if(cb(conn,&ok,&attr,arg))return 0;
    if(n<mtu-1u){ble_gatt_error end{BLE_HS_EDONE,0};cb(conn,&end,nullptr,arg);return 0;}
    offset+=n;
  }
  assert(!"read-long procedure never ended");return 0;
}
int ble_gattc_read(uint16_t,uint16_t,ble_gatt_attr_fn*,void*){assert(!"unexpected short read");return 1;}
''' + read_chunk + r'''
struct Serial_ {std::string last;void println(const char* s){last=s;}} Serial;
struct NimBLEAddress {
  uint8_t val[6]{};uint8_t type=0;
  NimBLEAddress()=default;
  // NimBLE-Arduino 2.3.6: a 6-byte raw string or the 17-character colon form; anything else is all zeros.
  NimBLEAddress(const std::string& a,uint8_t t){type=t;
    if(a.size()==6){std::reverse_copy(a.data(),a.data()+6,val);return;}
    if(a.size()==17){std::string m=a;m.erase(std::remove(m.begin(),m.end(),':'),m.end());uint64_t v=std::stoull(m,nullptr,16);memcpy(val,&v,6);return;}
    *this=NimBLEAddress{};}
  NimBLEAddress(const uint8_t a[6],uint8_t t){std::reverse_copy(a,a+6,val);type=t;}
};
std::vector<NimBLEAddress> bonds;
struct NimBLEDevice {static bool deleteBond(const NimBLEAddress& a){
  for(auto i=bonds.begin();i!=bonds.end();++i)if(!memcmp(i->val,a.val,6)&&i->type==a.type){bonds.erase(i);return true;}return false;}};
void forget(const String& c){if(false){}
''' + forget + r'''
}
static Profile live,before;
void store(const char* path,const Profile& p,bool breakCrc,int countOverride=-1){
  size_t n=bytes(p);std::vector<uint8_t> data((const uint8_t*)&p,(const uint8_t*)&p+n);uint32_t crc=checksum(data.data(),n);
  if(countOverride>=0){data[6]=uint8_t(countOverride);data[7]=uint8_t(countOverride>>8);if(!breakCrc)crc=checksum(data.data(),n);}
  else if(breakCrc)crc^=1;
  data.insert(data.end(),(const uint8_t*)&crc,(const uint8_t*)&crc+4);files[path]=data;
}
int main(){
  // C1: a saved profile that fails its CRC or layout check leaves the workspace as it was.
  static Profile saved;demo(saved);snprintf(saved.name,sizeof(saved.name),"Saved demo");
  store("/profiles/good.ddg",saved,false);store("/profiles/count.ddg",saved,true,0xffff);
  store("/profiles/layout.ddg",saved,false,1);store("/profiles/crc.ddg",saved,true);
  init(live,"Discovered");append(live,Service,0xffff,"180a",1);memcpy(&before,&live,sizeof(Profile));
  for(const char* name:{"count","layout","crc","missing"}){assert(!readProfile(name,live));assert(!memcmp(&live,&before,sizeof(Profile)));}
  files["/profiles/short.ddg"]=std::vector<uint8_t>(HeaderSize+2);assert(!readProfile("short",live)&&!memcmp(&live,&before,sizeof(Profile)));
  assert(readProfile("good",live)&&live.count==saved.count&&!strcmp(live.name,"Saved demo")&&valid(live,bytes(live)));
  // L10: a value at the 512-byte limit, a short value, and a peer that never ends a long read.
  static Attribute a,b;
  peer=Peer::Value;peerLength=30;assert(readAttribute(a)&&a.length==30&&!a.flags);
  peerLength=MaxValue;assert(readAttribute(a)&&a.length==MaxValue&&!a.flags);
  peer=Peer::Endless;assert(readAttribute(a)&&a.length==MaxValue&&a.flags==ValueTruncated&&responses<=24&&!done.count);
  assert(link.disconnects==0&&now==0);
  // A silent peer: the worker gives up after 30 s and drops the link instead of waiting forever.
  peer=Peer::Silent;assert(!readAttribute(a)&&(a.flags&ReadFailed)&&link.disconnects==1&&now>=30000&&now<31000);
  // Its late answer must not touch the next read's attribute or wake the next wait.
  peer=Peer::Value;peerLength=8;assert(readAttribute(b)&&b.length==8);
  os_mbuf om;om.bytes.assign(22,0xee);ble_gatt_error ok{0,0};ble_gatt_attr late{1,0,&om};
  assert(lateCallback(1,&ok,&late,lateArg)!=0&&b.length==8&&b.value[0]!=0xee&&a.value[0]!=0xee&&!done.count);
  // Stop/Home: a cancelled session ends the wait at once.
  peer=Peer::Silent;cancelled=true;uint32_t at=now;assert(!readAttribute(a)&&now-at<=50&&link.disconnects==2);cancelled=false;
  // A slow peer that keeps answering (2 s per Read Blob at MTU 23, 48 s in all) is not abandoned:
  // like NimBLE's ATT timeout, the 30 s limit runs from the last answer.
  peer=Peer::Slow;peerLength=MaxValue;slowGap=2000;at=now;
  assert(readAttribute(a)&&a.length==MaxValue&&!a.flags&&now-at>=46000&&link.disconnects==2&&!slowCb);
  // One that answers twice and then goes silent is given up 30 s after its last answer.
  peerLength=MaxValue;slowGap=1000;slowStallAfter=2;at=now;
  assert(!readAttribute(a)&&(a.flags&ReadFailed)&&a.length==44&&link.disconnects==3&&now-at>=32000&&now-at<32100);
  // Its next answer, after the give-up, ends that procedure without touching the attribute.
  slowStallAfter=0;slowTick();assert(!slowCb&&a.length==44&&!done.count);
  // M2: `lab forget` takes both address forms parseMac accepts.
  const uint8_t mac[6]={0xa4,0xc1,0x38,0,0,1};
  for(const char* command:{"lab forget A4C138000001 1","lab forget a4:c1:38:00:00:01 1"}){
    bonds={NimBLEAddress(mac,1)};forget(command);assert(Serial.last=="LAB_OK bond removed"&&bonds.empty());
  }
  bonds={NimBLEAddress(mac,1)};
  for(const char* command:{"lab forget A4C138000001 0","lab forget A4C13800000 1","lab forget A4C138000001 1 x","lab forget A4C138000001 4"}){
    forget(command);assert(Serial.last=="LAB_ERROR address/type/bond"&&bonds.size()==1);
  }
  puts("PASS BLE Lab: rejected profiles keep the workspace, long reads end at 512 bytes, Stop/timeout abort reads, both forget address forms");
}
'''
build('lab', lab_source, [str(src / 'attack_frames.cpp')])

main = (src / 'main.cpp').read_text(encoding='utf-8')
put = function(main, 'else if(c.startsWith("put ") && sdReady){')
put_source = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>
struct String {
  std::string s;String(const char* p=""):s(p){}String(std::string p):s(std::move(p)){}
  int lastIndexOf(char c)const{auto i=s.rfind(c);return i==std::string::npos?-1:int(i);}
  int indexOf(const char* p)const{auto i=s.find(p);return i==std::string::npos?-1:int(i);}
  String substring(int a)const{return s.substr(a);}String substring(int a,int b)const{return s.substr(a,b-a);}
  long toInt()const{return atol(s.c_str());}bool startsWith(const char* p)const{return s.rfind(p,0)==0;}
  String operator+(const char* p)const{return s+p;}
};
struct PowerLoss {};
uint32_t now=0;uint32_t millis(){return now;}void delay(uint32_t ms){now+=ms;}void radioTransferTick(){}
struct {
  std::string in,out;size_t lossAfter=SIZE_MAX;
  void println(const char* s){out+=s;out+="\n";}int available(){return int(in.size());}
  size_t readBytes(uint8_t* b,size_t n){if(!lossAfter)throw PowerLoss{};n=std::min({n,in.size(),lossAfter});memcpy(b,in.data(),n);in.erase(0,n);lossAfter-=n;return n;}
} Serial;
bool serialBytes(const uint8_t* d,size_t n){Serial.out.append((const char*)d,n);return true;}
std::map<std::string,std::string> card;
struct File {
  std::string path;explicit operator bool()const{return !path.empty();}
  size_t write(const uint8_t* b,size_t n){card[path].append((const char*)b,n);return n;}void close(){path.clear();}
};
#define FILE_WRITE "w"
struct {
  bool exists(const String& p){return card.count(p.s);}
  File open(const String& p,const char* mode){assert(!strcmp(mode,"w"));card[p.s].clear();File f;f.path=p.s;return f;}
  bool rename(const String& a,const String& b){if(!card.count(a.s)||card.count(b.s))return false;card[b.s]=card[a.s];card.erase(a.s);return true;}
  bool remove(const String& p){return card.erase(p.s);}
} CardFS;
void* sdMutex=nullptr;constexpr uint32_t portMAX_DELAY=0xffffffff;void xSemaphoreTake(void*,uint32_t){}void xSemaphoreGive(void*){}
enum class AudioMode {Idle,Recording,Playing};struct AudioStatus {AudioMode mode=AudioMode::Idle;};AudioStatus audioStatus(){return {};}
struct RadioTransfer {};bool sdReady=true;
void command(const String& c){if(false){}
''' + put + r'''
}
std::string put(const char* line,const char* data){Serial.out.clear();Serial.in=data;command(String(line));return Serial.out;}
size_t staged(const std::string& path){size_t n=0;for(auto& f:card)if(f.first!=path&&f.first.rfind(path,0)==0)++n;return n;}
int main(){
  // Power is lost 40% into an upload: the staging file stays on the card.
  Serial.lossAfter=4;bool lost=false;try{put("put /music/song.mp3 10","0123456789");}catch(PowerLoss&){lost=true;}
  assert(lost&&!card.count("/music/song.mp3")&&staged("/music/song.mp3")==1);Serial.lossAfter=SIZE_MAX;
  // After the reboot the same upload is accepted and replaces the stale staging copy.
  std::string reply=put("put /music/song.mp3 10","abcdefghij");
  assert(reply.find("PUT_OK")!=std::string::npos&&card.at("/music/song.mp3")=="abcdefghij"&&!staged("/music/song.mp3"));
  // A host that stalls still leaves nothing behind.
  reply=put("put /music/stall.mp3 10","abc");assert(reply.find("PUT_ERROR incomplete")!=std::string::npos&&!card.count("/music/stall.mp3")&&!staged("/music/stall.mp3"));
  // Another writer's staging (an SD record retained for recovery) and existing files stay untouched.
  card["/dragon/wardrive/wigle-1.csv.part"]="partial record";
  reply=put("put /dragon/wardrive/wigle-1.csv 4","abcd");
  assert(reply=="PUT_ERROR file exists or cannot open\n"&&card.at("/dragon/wardrive/wigle-1.csv.part")=="partial record"&&!card.count("/dragon/wardrive/wigle-1.csv"));
  reply=put("put /music/song.mp3 4","abcd");assert(reply=="PUT_ERROR file exists or cannot open\n"&&card.at("/music/song.mp3")=="abcdefghij");
  puts("PASS USB put: a reset mid-transfer does not block the next upload; other writers' .part files are kept");
}
'''
build('put', put_source)
