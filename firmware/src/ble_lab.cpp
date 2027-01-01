// Dragon BLE Lab. Original MIT implementation; no third-party firmware code.
#include "ble_lab.h"
#include "background_radio.h"
#include "recon.h"
#include "missions.h"
#include "ble_insights.h"
#include "hid_decoder.h"
#include "tracker_sound.h"
#include "beeper_session.h"
#include "flash_budget.h"
#include "recon_storage.h"
#ifndef BOARD_ESP_MOSAICO
#include "attack_frames.h"
#endif
#if defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_ESP_MOSAICO)
#include "app.h"
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_gatt.h"
#endif
#include <lvgl.h>
namespace {
ReconFS store;
bool mounted=false;
}
void bleLabBegin() {
    mounted=store.select();
#ifdef BOARD_WAVESHARE_P4_KNOB
    if (mounted) {
        store.mkdir("/profiles");
        store.mkdir("/events");
    }
#endif
}
bool bleLabStorageOnCard() { return mounted && store.onCard(); }
const char* bleLabStorageName() { return mounted?store.medium():"unavailable"; }
fs::FS* bleLabStorage() { return mounted?&store:nullptr; }
bool bleLabStorageSpace(size_t bytes) { return mounted && store.fits(bytes); }
#ifdef BOARD_ESP_MOSAICO
bool bleLabCommand(const String&) { return false; }
bool bleLabOwnsRadio() { return false; }
void bleLabStop() {}
#else
bool bleLabCommand(const String& c) {
    if (!c.startsWith("lab ")) return false;
    if(c=="lab status"){
        p4GattPrintStatus();
        Serial.println("LAB_END");
    }else if(c=="lab inventory"){
        p4GattPrintInventory(detector.privacy);
    }else if(c=="lab stop"){
        p4GattCancel();
        Serial.println("LAB_OK stopping");
    }else if(c.startsWith("lab inspect ")){
        char address[18],separator[2],tail;
        unsigned type;
        uint8_t mac[6];
        if(sscanf(c.c_str(),"lab inspect %17[0123456789abcdefABCDEF:]%1[ \t] %u %c",address,separator,&type,&tail)!=3 ||
           type>3 || !dragon::tx::parseMac(address,mac,false)){
            Serial.println("LAB_ERROR expected address and address type");
        }else if(const char* reason=p4GattUnavailable(mac,type)){
            Serial.printf("LAB_ERROR %s\n",reason);
        }else{
            Serial.println(p4GattStart(mac,type)?"LAB_OK connecting":"LAB_ERROR cannot start discovery");
        }
    }else{
        Serial.println("LAB_ERROR supported commands: inspect, inventory, status, stop");
    }
    return true;
}
bool bleLabOwnsRadio() { return p4GattBusy(); }
void bleLabStop() { p4GattCancel(); }
#endif
void bleLabLoop() {}
void bleLabObserve(const uint8_t*,uint8_t,int,const uint8_t*,size_t,size_t,uint32_t) {}
void bleLabBeeperPage() {}
void bleLabViewLoop() {}
void bleLabSelect(const uint8_t*,uint8_t,const char*) {}
bool bleLabOpenDevice(const uint8_t*,uint8_t,const char*,bool) { return false; }
void bleLabView(void* parent) {
    if (!parent) return;
    lv_obj_t* label=lv_label_create(static_cast<lv_obj_t*>(parent));
    lv_label_set_text(label,"Passive Bluetooth discovery runs on the radar.");
    lv_obj_set_width(label,lv_pct(75));
    lv_obj_center(label);
}
#elif !defined(BOARD_RADAR_LITE)
#include "app.h"
#include "ui_theme.h"
#include <NimBLEDevice.h>
#include <LittleFS.h>
#include <esp_partition.h>
#include <atomic>
#include <lvgl.h>
#include "lab_ui_scale.h"

using namespace dragon::lab;
bool radioDriversUp();
namespace {
using namespace dragon::labui;
enum State:uint8_t {Idle,Working,Monitoring,Emulating,Bridging,Failed};
enum Job:uint8_t {None,Discover,Clone,Stop,Subscribe,Read,Unsubscribe,Write,WriteNr,Mtu,Secure,Replay,Bridge,BridgeWrite,Sound};
std::atomic<State> state{Idle};std::atomic<bool> owned{false},cancelled{false},finished{false};
std::atomic<uint32_t> revision{1},eventDrops{0};
bool resumeRadio=true,rebind=false,storeReady=false;
std::atomic<bool> bridgeActive{false};uint32_t bridgeStarted=0;std::atomic<uint32_t> bridgeWrites{0},bridgeErrors{0};
bool replayActive=false,replayIdentity=false;uint32_t replayStarted=0;
uint8_t writeData[MaxValue]{};size_t writeLength=0;bool subscriptions[MaxAttributes]{};uint16_t requestedMtu=247;
std::atomic<dragon::tracker::Protocol> soundProtocol{dragon::tracker::Protocol::AirTag};
std::atomic<dragon::tracker::Response> soundResponse{dragon::tracker::Response::None};
std::atomic<uint16_t> soundResponseStatus{0};
std::atomic<bool> soundActive{false};
bool soundTemporary=false;
dragon::tracker::BeeperSession<MAX_CONTACTS> beeps;
std::atomic<dragon::tracker::AttemptResult> soundResult{dragon::tracker::AttemptResult::Unavailable};
Job job=None;unsigned jobIndex=0;TaskHandle_t workerTask=nullptr;
StaticSemaphore_t jobControl;SemaphoreHandle_t jobReady=nullptr;
Profile* profile=nullptr;
dragon::hid::Map* hidMap=nullptr;
ReconFS recon;
char message[120]="Select an owned BLE peripheral to inspect",selectedName[48]{};
uint8_t selectedMac[6]{},selectedType=0;
NimBLEClient* client=nullptr;
bool pairingEnabled=false,pairingMitm=true,pairingBond=false;
std::atomic<unsigned> pairRequest{0};std::atomic<uint32_t> pairCode{0},pairAt{0};
std::atomic<bool> encrypted{false},authenticated{false},bonded{false};
std::atomic<int> disconnectReason{0};std::atomic<bool> pairingRequested{false};
class ClientCallbacks:public NimBLEClientCallbacks {
 void onDisconnect(NimBLEClient*,int reason) override{disconnectReason=reason;pairRequest=0;}
 // User-controlled pairing. Never accept an unseen numeric comparison or default PIN.
 void onPassKeyEntry(NimBLEConnInfo&) override{pairingRequested=true;if(!pairingEnabled||soundActive){if(client)client->disconnect();return;}pairAt=millis();pairRequest=1;++revision;}
 void onConfirmPasskey(NimBLEConnInfo& info,uint32_t pin) override{pairingRequested=true;if(!pairingEnabled||soundActive){NimBLEDevice::injectConfirmPasskey(info,false);if(client)client->disconnect();return;}pairCode=pin;pairAt=millis();pairRequest=2;++revision;}
 void onAuthenticationComplete(NimBLEConnInfo& info) override{encrypted=info.isEncrypted();authenticated=info.isAuthenticated();bonded=info.isBonded();pairRequest=0;++revision;}
} clientCallbacks;
NimBLERemoteCharacteristic* remote[MaxAttributes]{};
NimBLECharacteristic* local[MaxAttributes]{};
StaticSemaphore_t readControl;SemaphoreHandle_t readDone=nullptr;
struct ReadContext {Attribute* attribute=nullptr;int status=0;bool longRead=true;} readContext;
std::atomic<uint32_t> readGeneration{0},readHeard{0};
int onRead(uint16_t,const ble_gatt_error* error,ble_gatt_attr* data,void* arg){
 // A read given up on (timeout, Stop) ends at its next response and never touches a later read.
 if(uint32_t(uintptr_t(arg))!=readGeneration.load())return BLE_HS_EDONE;
 readHeard=millis();auto& a=*readContext.attribute;
 if(error->status){readContext.status=error->status;xSemaphoreGive(readDone);return 0;}
 if(data&&data->om){size_t n=OS_MBUF_PKTLEN(data->om),offset=data->offset;if(offset<MaxValue){size_t take=std::min<size_t>(n,MaxValue-offset);os_mbuf_copydata(data->om,0,take,a.value+offset);a.length=std::max<size_t>(a.length,offset+take);}if(offset+n>MaxValue)a.flags|=ValueTruncated;
  // NimBLE requests another blob while each answer fills the MTU. Nothing past MaxValue is kept: end the read there.
  if(readContext.longRead&&offset+n>=MaxValue){xSemaphoreGive(readDone);return BLE_HS_EDONE;}}
 if(!data||!readContext.longRead)xSemaphoreGive(readDone);return 0;
}
// Stop/Home, or a peer silent for 30 s since its last answer (NimBLE's per-request ATT timeout), ends the
// wait. A slow peer still answering keeps its read. Dropping the link fails pending GATT work fast.
bool readWait(){readHeard=millis();while(xSemaphoreTake(readDone,pdMS_TO_TICKS(50))!=pdTRUE){uint32_t heard=readHeard.load();if(cancelled||int32_t(millis()-heard)>=30000){++readGeneration;readContext.status=BLE_HS_ETIMEOUT;if(client)client->disconnect();return false;}}return true;}
bool readAttribute(Attribute& a){
 a.length=0;a.flags=0;memset(a.value,0,sizeof(a.value));readContext={&a,0};xSemaphoreTake(readDone,0);
 int rc=ble_gattc_read_long(client->getConnHandle(),a.handle,0,onRead,(void*)uintptr_t(readGeneration.load()));
 if(!rc){readWait();rc=readContext.status;}
 if(rc==BLE_HS_ATT_ERR(BLE_ATT_ERR_ATTR_NOT_LONG)){a.length=0;readContext.status=0;readContext.longRead=false;rc=ble_gattc_read(client->getConnHandle(),a.handle,onRead,(void*)uintptr_t(readGeneration.load()));if(!rc){readWait();rc=readContext.status;}}
 bool ok=rc==0||rc==BLE_HS_EDONE;if(!ok)a.flags|=ReadFailed;return ok;
}
struct Advertisement {bool used;uint8_t mac[6],type;int8_t rssi;uint16_t length,boundary;uint32_t at;uint8_t data[MaxAdvertisement];};
Advertisement* advertisements=nullptr;
constexpr unsigned CacheCount=64;
struct Event {uint32_t at;uint16_t index,length;uint8_t kind;uint8_t data[MaxValue];};
QueueHandle_t eventQueue=nullptr;StaticQueue_t eventControl;uint8_t* eventMemory=nullptr;
QueueHandle_t bridgeQueue=nullptr;StaticQueue_t bridgeControl;uint8_t* bridgeMemory=nullptr;
Event* events=nullptr;unsigned eventCount=0,eventHead=0;
uint32_t loggedBytes=0;bool logEnabled=false;
ble_gap_event_listener notifyListener{};bool notifyListenerActive=false;
void say(const char* s){strlcpy(message,s,sizeof(message));++revision;}
void queueEvent(unsigned index,const uint8_t* data,size_t length,uint8_t kind){Event e{};e.at=millis();e.index=index;e.length=std::min<size_t>(length,MaxValue);e.kind=kind;if(e.length)memcpy(e.data,data,e.length);if(!eventQueue||xQueueSend(eventQueue,&e,0)!=pdTRUE)++eventDrops;}
int onGap(ble_gap_event* event,void*){if(event->type==BLE_GAP_EVENT_NOTIFY_RX&&client&&event->notify_rx.conn_handle==client->getConnHandle()){for(unsigned i=0;i<profile->count;++i){const auto& a=profile->attributes[i];if(a.kind!=Characteristic||a.handle!=event->notify_rx.attr_handle)continue;uint8_t data[MaxValue];size_t n=std::min<size_t>(MaxValue,OS_MBUF_PKTLEN(event->notify_rx.om));os_mbuf_copydata(event->notify_rx.om,0,n,data);queueEvent(i,data,n,event->notify_rx.indication?1:0);break;}}return 0;}
int onSubscribe(uint16_t,const ble_gatt_error* error,ble_gatt_attr*,void*){readContext.status=error->status;xSemaphoreGive(readDone);return 0;}
bool subscribe(NimBLERemoteCharacteristic* c,bool enable=true){
 uint16_t handle=0;for(unsigned i=0;i<profile->count;++i){const auto& a=profile->attributes[i];if(a.kind==Descriptor&&a.parent==jobIndex&&!strcmp(a.uuid,"2902")){handle=a.handle;break;}}if(!handle)return false;
 if(!notifyListenerActive){if(ble_gap_event_listener_register(&notifyListener,onGap,nullptr))return false;notifyListenerActive=true;}
 uint8_t value[2]={uint8_t(enable?(c->canNotify()?1:2):0),0};readContext.status=0;xSemaphoreTake(readDone,0);
 int rc=ble_gattc_write_flat(client->getConnHandle(),handle,value,sizeof(value),onSubscribe,nullptr);if(!rc){xSemaphoreTake(readDone,portMAX_DELAY);rc=readContext.status;}return rc==0;
}
class CloneCallbacks:public NimBLECharacteristicCallbacks {void onWrite(NimBLECharacteristic* c,NimBLEConnInfo&) override{for(unsigned i=0;i<MaxAttributes;++i)if(local[i]==c){auto v=c->getValue();queueEvent(i,v.data(),v.size(),2);break;}}} cloneCallbacks;
class ServerCallbacks:public NimBLEServerCallbacks {void onConnect(NimBLEServer*,NimBLEConnInfo&) override{queueEvent(0,nullptr,0,3);}void onDisconnect(NimBLEServer*,NimBLEConnInfo&,int) override{queueEvent(0,nullptr,0,4);}} serverCallbacks;
bool working(){return state.load()==Working;}
bool memoryOkay(){return ESP.getFreeHeap()>26000&&!cancelled.load();}
void value(Attribute& a,const NimBLEAttValue& v,bool okay){a.length=std::min<size_t>(MaxValue,v.size());if(a.length)memcpy(a.value,v.data(),a.length);a.flags=okay?0:ReadFailed;if(v.size()>MaxValue)a.flags|=ValueTruncated;}
void disconnect(){pairRequest=0;pairCode=0;encrypted=false;authenticated=false;bonded=false;memset(subscriptions,0,sizeof(subscriptions));if(notifyListenerActive){ble_gap_event_listener_unregister(&notifyListener);notifyListenerActive=false;}if(client){if(client->isConnected())client->disconnect();else client->cancelConnect();uint32_t at=millis();while(client->isConnected()&&millis()-at<2500)delay(10);}}
void stopWorker(){bridgeActive=false;if(bridgeQueue)xQueueReset(bridgeQueue);replayActive=false;disconnect();if(rebind){auto* server=NimBLEDevice::getServer();NimBLEDevice::getAdvertising()->stop();if(server){server->advertiseOnDisconnect(false);for(auto h:server->getPeerDevices())server->disconnect(h);uint32_t at=millis();while(server->getConnectedCount()&&millis()-at<2500)delay(10);}NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC);NimBLEDevice::deinit(true);client=nullptr;memset(remote,0,sizeof(remote));memset(local,0,sizeof(local));}finished=true;}
void discover(){
 init(*profile,selectedName);memcpy(profile->mac,selectedMac,6);profile->addressType=selectedType;
 for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(a.used&&a.type==selectedType&&!memcmp(a.mac,selectedMac,6)){profile->advertisementLength=a.length;profile->scanBoundary=a.boundary;memcpy(profile->advertisement,a.data,a.length);break;}}
 char mac[18];macText(selectedMac,mac);client=NimBLEDevice::createClient();if(!client){say("Cannot allocate BLE client");stopWorker();return;}rebind=true;
 disconnectReason=0;pairingRequested=false;pairRequest=0;encrypted=false;authenticated=false;bonded=false;NimBLEDevice::setSecurityAuth(pairingBond,pairingMitm,true);NimBLEDevice::setSecurityIOCap(pairingEnabled?BLE_HS_IO_KEYBOARD_DISPLAY:BLE_HS_IO_NO_INPUT_OUTPUT);client->setClientCallbacks(&clientCallbacks,false);
 client->setConnectTimeout(7000);client->setConnectionParams(24,40,0,200);
 // A peer may negotiate MTU first. NimBLE 2.3.6 otherwise reports EALREADY
 // as a failed connection. Discovery and long reads also work at MTU 23.
 if(!client->connect(NimBLEAddress(std::string(mac),selectedType),true,false,false)){snprintf(message,sizeof(message),"Connection failed (%d). Device may not be connectable.",client->getLastError());++revision;stopWorker();return;}
 if(pairingEnabled&&!client->secureConnection()){say("Pairing rejected or timed out; radar resumed");stopWorker();return;}
 say("Discovering services and readable values...");
 unsigned services=0,chars=0;uint32_t began=millis();
 for(auto* s:client->getServices(true)){
  if(!memoryOkay()||++services>16||millis()-began>60000){profile->flags|=1;break;}
  unsigned si=profile->count;if(!append(*profile,Service,0xffff,s->getUUID().toString().c_str(),s->getStartHandle()))break;
  for(auto* c:s->getCharacteristics(true)){
   if(!memoryOkay()||++chars>64||millis()-began>60000){profile->flags|=1;break;}
   unsigned ci=profile->count;auto* a=append(*profile,Characteristic,si,c->getUUID().toString().c_str(),c->getHandle());if(!a)break;
   a->properties=(c->canBroadcast()?1:0)|(c->canRead()?2:0)|(c->canWriteNoResponse()?4:0)|(c->canWrite()?8:0)|(c->canNotify()?16:0)|(c->canIndicate()?32:0)|(c->canWriteSigned()?64:0);
   remote[ci]=c;a->flags=NotRead;if(c->canRead())readAttribute(*a);
   for(auto* d:c->getDescriptors(true)){
    // NimBLE's discovery range can extend to the end of the service. A new
    // characteristic declaration ends THIS characteristic's descriptors.
    if(d->getUUID()==NimBLEUUID(uint16_t(0x2803)))break;
    if(!memoryOkay()||millis()-began>60000){profile->flags|=1;break;}
    auto* da=append(*profile,Descriptor,ci,d->getUUID().toString().c_str(),d->getHandle());if(!da)break;
    readAttribute(*da);
   }
   c->deleteDescriptors(); // do not retain overlapping discovery vectors
  }
 }
 if(cancelled||!client->isConnected()){if(pairingRequested)say("Pairing requires user input; partial snapshot retained. Radar resumed.");else{snprintf(message,sizeof(message),"Disconnected (%d). Partial snapshot retained; radar resumed.",disconnectReason.load());++revision;}profile->flags|=1;stopWorker();return;}
 snprintf(message,sizeof(message),"Connected / %u attributes%s",profile->count,profile->flags?" / PARTIAL":"");++revision;state=Monitoring;
}
uint32_t properties(uint8_t p){return (p&1?NIMBLE_PROPERTY::BROADCAST:0)|(p&2?NIMBLE_PROPERTY::READ:0)|(p&4?NIMBLE_PROPERTY::WRITE_NR:0)|(p&8?NIMBLE_PROPERTY::WRITE:0)|(p&16?NIMBLE_PROPERTY::NOTIFY:0)|(p&32?NIMBLE_PROPERTY::INDICATE:0);}
void clone(){
 if(!profile->count||profile->flags||!valid(*profile,bytes(*profile))){say("Emulation needs a complete, valid GATT profile");finished=true;return;}
 auto* server=NimBLEDevice::createServer();if(!server){say("Could not allocate GATT server");finished=true;return;}rebind=true;server->setCallbacks(&serverCallbacks,false);server->advertiseOnDisconnect(!bridgeActive);
 NimBLEService* services[MaxAttributes]{};unsigned cloned=0,skipped=0;
 for(unsigned i=0;i<profile->count;++i){auto& a=profile->attributes[i];NimBLEUUID uuid(a.uuid);
  if(!memoryOkay()){say("Emulation stopped: memory reserve reached");stopWorker();return;}
  if(a.kind==Service){if(uuid==NimBLEUUID(uint16_t(0x1800))||uuid==NimBLEUUID(uint16_t(0x1801))){++skipped;continue;}services[i]=server->createService(uuid);}
  else if(a.kind==Characteristic){if(!services[a.parent])continue;local[i]=services[a.parent]->createCharacteristic(uuid,properties(a.properties),MaxValue);if(!local[i]){say("Characteristic allocation failed");stopWorker();return;}local[i]->setValue(a.value,a.length);local[i]->setCallbacks(&cloneCallbacks);++cloned;}
  else{if(!local[a.parent]||uuid==NimBLEUUID(uint16_t(0x2902)))continue;auto* d=local[a.parent]->createDescriptor(uuid,NIMBLE_PROPERTY::READ,MaxValue);if(d)d->setValue(a.value,a.length);}
 }
 if(!cloned){say("No application characteristics in this profile");stopWorker();return;}
 for(auto* s:services)if(s&&!s->start()){say("GATT service registration failed");stopWorker();return;}
 NimBLEDevice::setDeviceName(profile->name);server->start();for(auto* s:services)if(s&&s->getHandle()==0xffff){say("GATT server could not start; radar restored");stopWorker();return;}auto* adv=NimBLEDevice::getAdvertising();adv->reset();adv->setConnectableMode(BLE_GAP_CONN_MODE_UND);adv->setDiscoverableMode(BLE_GAP_DISC_MODE_GEN);
 NimBLEAdvertisementData data,scan;bool captured=profile->scanBoundary>0&&profile->scanBoundary<=31&&profile->advertisementLength-profile->scanBoundary<=31;
 if(captured){data.addData(profile->advertisement,profile->scanBoundary);scan.addData(profile->advertisement+profile->scanBoundary,profile->advertisementLength-profile->scanBoundary);}
 else{data.setFlags(6);scan.setName(std::string(profile->name).substr(0,29));for(auto* s:services)if(s){data.addServiceUUID(s->getUUID());break;}}
 adv->setAdvertisementData(data);adv->setScanResponseData(scan);adv->enableScanResponse(true);
 if(!adv->start()){say("Advertising failed; radar restored");stopWorker();return;}
 snprintf(message,sizeof(message),"Emulating %u characteristics / %s adverts",cloned,captured?"captured":"generated");++revision;state=bridgeActive?Working:Emulating;
}
void bridge(){
 if(!client||!client->isConnected()||!profile->count||profile->flags||!valid(*profile,bytes(*profile))){say("Bridge needs a connected, complete profile");state=Monitoring;return;}
 // NimBLE cannot change its GATT database while any connection exists.
 // Disconnect without deleting remote objects, register the local server,
 // then reconnect using the existing discovered handles.
 disconnect();if(client->isConnected()){say("Could not suspend connection for bridge");stopWorker();return;}
 bridgeActive=true;bridgeStarted=millis();bridgeWrites=0;bridgeErrors=0;if(bridgeQueue)xQueueReset(bridgeQueue);clone();if(finished||!bridgeActive)return;
 char mac[18];macText(selectedMac,mac);
 if(!client->connect(NimBLEAddress(std::string(mac),selectedType),false,false,false)){say("Bridge peer reconnection failed; radar restored");stopWorker();return;}
 if(pairingEnabled&&!client->secureConnection()){say("Bridge pairing rejected; radar restored");stopWorker();return;}
 unsigned subscribed=0,failed=0;for(unsigned i=0;i<profile->count&&!cancelled;++i)if(local[i]&&remote[i]&&(remote[i]->canNotify()||remote[i]->canIndicate())){jobIndex=i;if(subscriptions[i]||subscribe(remote[i])){subscriptions[i]=true;++subscribed;}else ++failed;}
 if(cancelled||!client->isConnected()){stopWorker();return;}snprintf(message,sizeof(message),"Bridge / cached reads / %u subscriptions / %u rejected / 10 min limit",subscribed,failed);++revision;state=Bridging;
}
void replay(){
 Advertisement* found=nullptr;for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(a.used&&a.type==selectedType&&!memcmp(a.mac,selectedMac,6)&&millis()-a.at<30000){found=&a;break;}}
 if(!found||!found->boundary||found->boundary>31||found->length-found->boundary>31||(replayIdentity&&(!(found->type&1)||(found->mac[0]&0xc0)!=0xc0))){say("Replay needs a fresh legacy advert; identity requires random-static address");finished=true;return;}
 auto* a=NimBLEDevice::getAdvertising();a->stop();a->reset();a->setConnectableMode(BLE_GAP_CONN_MODE_NON);a->setAdvertisingInterval(160);rebind=true;
 if(replayIdentity&&!NimBLEDevice::setOwnAddr(NimBLEAddress(found->mac,BLE_ADDR_RANDOM))){say("Replay address rejected");stopWorker();return;}
 if(replayIdentity)NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM);
 NimBLEAdvertisementData adv,response;bool ok=adv.addData(found->data,found->boundary)&&a->setAdvertisementData(adv);size_t size=found->length-found->boundary;
 if(size){ok=ok&&response.addData(found->data+found->boundary,size)&&a->setScanResponseData(response);a->enableScanResponse(true);}else a->enableScanResponse(false);
 if(!ok||!a->start()){say("Replay advertising failed");stopWorker();return;}replayActive=true;replayStarted=millis();say(replayIdentity?"Replaying captured random-static identity / 30s maximum":"Replaying advertisement with detector address / 30s maximum");state=Emulating;
}
bool start(Job next,unsigned index);
Advertisement* selectedAdvert(){for(unsigned i=0;advertisements&&i<CacheCount;++i){auto& a=advertisements[i];if(a.used&&a.type==selectedType&&!memcmp(a.mac,selectedMac,6)&&millis()-a.at<30000)return &a;}return nullptr;}
bool prepareBeacon(){auto* a=selectedAdvert();dragon::ibeacon::Identity value;if(owned||!a||a->boundary>a->length)return false;bool found=dragon::ibeacon::decode(a->data,a->boundary,value)||dragon::ibeacon::decode(a->data+a->boundary,a->length-a->boundary,value);return found&&reconSetIBeacon(value);}
void soundNotify(NimBLERemoteCharacteristic*,uint8_t* data,size_t length,bool){
 if(!soundActive)return;uint16_t code=0;auto result=dragon::tracker::response(soundProtocol.load(),data,length,code);
 if(result!=dragon::tracker::Response::None){soundResponseStatus=code;soundResponse=result;}queueEvent(0xffff,data,length,7);
}
void soundRequest(){
 using namespace dragon::tracker;
 soundResponse=Response::None;soundResponseStatus=0;soundActive=true;soundResult=AttemptResult::Unavailable;
 auto finish=[](const char* text){soundActive=false;say(text);if(soundTemporary)stopWorker();else state=Monitoring;};
 if(soundTemporary){
  char mac[18];macText(selectedMac,mac);client=NimBLEDevice::createClient();
  if(!client){finish("Sound: BLE client allocation failed");return;}rebind=true;client->setClientCallbacks(&clientCallbacks,false);client->setConnectTimeout(7000);client->setConnectionParams(24,40,0,200);
  NimBLEDevice::setSecurityAuth(false,false,true);NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  if(!client->connect(NimBLEAddress(std::string(mac),selectedType),true,false,false)){finish("Sound: connection failed; refresh the tracker and retry");return;}
 }
 if(cancelled){finish("Sound request cancelled");return;}
 const dragon::tracker::Sound* spec=nullptr;NimBLERemoteCharacteristic* characteristic=nullptr;
 for(const auto& candidate:sounds){if(cancelled||!client||!client->isConnected())break;auto* service=client->getService(candidate.service);if(!service)continue;auto* ch=service->getCharacteristic(candidate.characteristic);if(ch&&ch->canWrite()){spec=&candidate;characteristic=ch;break;}}
 if(cancelled){finish("Sound request cancelled");return;}
 if(!spec){if(client&&client->isConnected())soundResult=AttemptResult::Unsupported;finish("Sound: no supported writable AirTag / Find My / DULT service");return;}
 soundProtocol=spec->protocol;bool subscribed=false,restoreSubscription=false;
 for(unsigned i=0;!soundTemporary&&i<profile->count;++i)if(remote[i]==characteristic&&subscriptions[i])restoreSubscription=true;
 auto restore=[&](){if(subscribed&&client->isConnected()){if(restoreSubscription)characteristic->subscribe(characteristic->canNotify(),nullptr,true);else characteristic->unsubscribe();}};
 if(spec->responses){
  if(!(characteristic->canIndicate()||characteristic->canNotify())||!characteristic->subscribe(!characteristic->canIndicate(),soundNotify,true)){finish("Sound: tracker response subscription failed");return;}subscribed=true;
 }
 // Use one ATT write without NimBLE's automatic security escalation/retry.
 readContext.status=0;xSemaphoreTake(readDone,0);int rc=BLE_HS_ENOTCONN;
 if(!cancelled&&client->isConnected()){rc=ble_gattc_write_flat(client->getConnHandle(),characteristic->getHandle(),spec->command,spec->length,onSubscribe,nullptr);if(!rc){xSemaphoreTake(readDone,portMAX_DELAY);rc=readContext.status;}}
 if(rc){restore();char result[120];snprintf(result,sizeof(result),"%s sound write failed (BLE code %d); tracker policy or link may prevent sound",spec->name,rc);finish(cancelled?"Sound request cancelled":result);return;}
 uint32_t at=millis();while(spec->responses&&!cancelled&&client->isConnected()&&millis()-at<3000){if(soundResponse==Response::Rejected||soundResponse==Response::Completed)break;delay(10);}
 restore();
 auto response=soundResponse.load();char result[120];
 soundResult=cancelled?AttemptResult::Cancelled:response==Response::Rejected?AttemptResult::Rejected:AttemptResult::Acknowledged;
 if(response==Response::Rejected)snprintf(result,sizeof(result),"%s sound rejected by tracker (status %u)",spec->name,soundResponseStatus.load());
 else if(response==Response::Completed)snprintf(result,sizeof(result),"%s reported sound completed; audibility not measured",spec->name);
 else snprintf(result,sizeof(result),"%s sound write acknowledged%s; listen for sound",spec->name,response==Response::Accepted?" / start accepted":response==Response::Received?" / response received":"");
 finish(cancelled?"Sound request cancelled after write; the tracker may still sound":result);
}
bool tagSound(){
 if(beeps.active||working()||finished||soundActive||reconOwnsRadio())return false;
 soundTemporary=state==Idle;
 if(soundTemporary){if(!selectedAdvert())return false;}
 else if(state!=Monitoring||!client||!client->isConnected())return false;
 return start(Sound,0);
}
bool freshSoundTarget(const dragon::DeviceKey& key){
 int i=findContact(key);return i>=0&&contacts[i].ble&&uint32_t(millis()-contacts[i].seen)<30000;
}
bool beginBeeps(bool all){
 if(beeps.active||owned||working()||finished||!radioEnabled||!radioDriversUp()||radioStandby()||reconOwnsRadio()||reconStorageBusy()||!profile||!workerTask)return false;
 uint32_t now=millis();beeps.reset(all,now);
 if(all){
  for(const auto& c:contacts)if(c.used&&c.ble&&uint32_t(now-c.seen)<30000&&
      (c.match.family==dragon::Family::Tracker||c.match.family==dragon::Family::GoogleTag))
    beeps.add(contactKey(c),now);
 }else{
  dragon::DeviceKey key{};key.radio=1;key.addressType=selectedType;memcpy(key.mac,selectedMac,6);
  if(freshSoundTarget(key))beeps.add(key,now);
 }
 if(!beeps.begin()){say("No fresh tracker candidates. Keep scanning and try again.");return false;}
 say(all?"Beep All started / repeat until Stop":"Repeating selected tracker / Stop or Home ends requests");return true;
}
void tickBeeps(){
 if(!beeps.active||owned||working()||finished)return;
 if(!radioEnabled||radioStandby()||reconOwnsRadio()||reconStorageBusy()){beeps.stop();say("Beeper stopped: another radio or storage task started");return;}
 int next=beeps.ready(millis(),freshSoundTarget);if(next<0)return;
 auto& key=beeps.targets[next].key;int i=findContact(key);if(i<0)return;
 bleLabSelect(key.mac,key.addressType,contacts[i].name);soundTemporary=true;
 if(start(Sound,0))beeps.started(unsigned(next));
}
void worker(void*){for(;;){xSemaphoreTake(jobReady,portMAX_DELAY);Job run=job;
 // NimBLE uses this task's notification slot internally. Jobs must use a
 // separate semaphore, otherwise a late GATT completion replays the last job.
 ulTaskNotifyTake(pdTRUE,0);
 if(run==Stop)stopWorker();else if(run==Discover)discover();else if(run==Sound)soundRequest();else if(run==Clone)clone();else if(run==Replay)replay();else if(run==Bridge)bridge();
 else if(run==Secure&&client&&client->isConnected()&&pairingEnabled){bool ok=client->secureConnection();say(ok?"Link encrypted; inspect security status":"Pairing failed");state=Monitoring;}
 else if(run==Mtu&&client&&client->isConnected()){NimBLEDevice::setMTU(requestedMtu);bool ok=client->exchangeMTU();say(ok?"MTU exchange complete":"MTU exchange rejected");state=Monitoring;}
 else if((run==Read||run==Subscribe||run==Unsubscribe||run==Write||run==WriteNr||run==BridgeWrite)&&client&&client->isConnected()&&jobIndex<profile->count){
  auto* c=remote[jobIndex];auto& a=profile->attributes[jobIndex];bool ok=false;
  if(run==Read){ok=readAttribute(a);}
  else if((run==Write||run==WriteNr||run==BridgeWrite)&&c&&((run==Write&&c->canWrite())||(run==WriteNr&&c->canWriteNoResponse())||(run==BridgeWrite&&(c->canWrite()||c->canWriteNoResponse())))){ok=c->writeValue(writeData,writeLength,run==Write||(run==BridgeWrite&&c->canWrite()));if(ok){memcpy(a.value,writeData,writeLength);a.length=writeLength;a.flags=0;queueEvent(jobIndex,writeData,writeLength,5);}}
  else if((run==Subscribe||run==Unsubscribe)&&c&&(c->canNotify()||c->canIndicate())){ok=subscribe(c,run!=Unsubscribe);if(ok)subscriptions[jobIndex]=run!=Unsubscribe;}
  if(run==BridgeWrite){if(ok)++bridgeWrites;else{++bridgeErrors;queueEvent(jobIndex,nullptr,0,6);}state=Bridging;continue;}
  say(ok?(run==Read?"Value refreshed":run==Write?"Write acknowledged by peer":run==WriteNr?"Write command queued; no peer acknowledgement":run==Unsubscribe?"Unsubscribed":"Subscribed; notifications appear in Events"):"Operation rejected / may require pairing or permission");state=Monitoring;
 }else if(run!=None){say("Connection no longer available");stopWorker();}
 }}
bool start(Job next,unsigned index=0){
#if BOARD_RADIO_AP_SURVEY_ONLY
 if(next!=Stop){say("Bluetooth is unavailable on this P4 build");return false;}
#endif
 if((radioStandby()&&next!=Stop)||!profile||!workerTask||working()||finished||reconOwnsRadio())return false;
 if(next==Discover||next==Clone||next==Replay||(next==Sound&&soundTemporary)){if(owned||reconStorageBusy())return false;if(!radioDriversUp()){say("Bluetooth unavailable; restart the device");return false;}missionStop();reconStop();resumeRadio=radioEnabled;setRadio(false);owned=true;cancelled=false;eventCount=eventHead=0;eventDrops=0;}
 else if(next==BridgeWrite){if(state!=Bridging)return false;}else if(next!=Stop&&state!=Monitoring)return false;
 job=next;jobIndex=index;state=Working;say(next==Discover?"Connecting...":next==Clone?"Building local GATT peripheral...":next==Stop?"Stopping lab / restoring radar...":"Request pending...");xSemaphoreGive(jobReady);return true;}
String path(const char* name){return String("/profiles/")+name+".ddg";}
bool save(const char* name){if(!storeReady||working()||!safeName(name)||!valid(*profile,bytes(*profile))||!profile->count)return false;String p=path(name);if(recon.exists(p)){say("Name exists. Choose a new name in the web lab.");return false;}
 size_t length=bytes(*profile);if(!recon.fits(length+16384))return false;recon.remove(p+".part");File f=recon.open(p+".part",FILE_WRITE);if(!f)return false;uint32_t crc=checksum((uint8_t*)profile,length);bool ok=f.write((uint8_t*)profile,length)==length&&f.write((uint8_t*)&crc,4)==4;f.flush();f.close();if(ok)ok=recon.rename(p+".part",p);if(!ok)recon.remove(p+".part");say(ok?"Profile saved to recon storage":"Profile save failed");return ok;}
// Reads into scratch: a file failing its CRC or layout check never reaches the caller's profile.
bool readProfile(const char* name,Profile& p){if(!storeReady||!safeName(name))return false;File f=recon.open(path(name));size_t n=f?f.size():0;if(n<HeaderSize+4||n>sizeof(Profile)+4){f.close();return false;}
 auto* t=(Profile*)ps_calloc(1,sizeof(Profile));if(!t){f.close();return false;}uint32_t crc=0;bool ok=f.read((uint8_t*)t,n-4)==n-4&&f.read((uint8_t*)&crc,4)==4;f.close();
 ok=ok&&checksum((uint8_t*)t,n-4)==crc&&valid(*t,n-4);if(ok)memcpy(&p,t,sizeof(Profile));free(t);return ok;}
bool hidEvent(const Event& e,char* output,size_t capacity){
 if(!hidMap||working()||e.index>=profile->count||e.kind>2)return false;const auto& a=profile->attributes[e.index];
 if(a.kind!=Characteristic||!uuidEqual(a.uuid,"2a4d"))return false;
 unsigned id=0,kind=0;bool reference=false;for(unsigned i=0;i<profile->count;++i){auto& d=profile->attributes[i];if(d.kind==Descriptor&&d.parent==e.index&&uuidEqual(d.uuid,"2908")&&d.length==2&&!d.flags&&d.value[1]>=1&&d.value[1]<=3){id=d.value[0];kind=d.value[1]-1;reference=true;break;}}
 if(!reference){snprintf(output,capacity,"Raw only: missing Report Reference");return true;}
 for(unsigned i=0;i<profile->count;++i){auto& map=profile->attributes[i];if(map.kind==Characteristic&&map.parent==a.parent&&uuidEqual(map.uuid,"2a4b")){
  if(map.flags){snprintf(output,capacity,"Raw only: incomplete Report Map");return true;}
  dragon::hid::parse(*hidMap,map.value,map.length);dragon::hid::decode(*hidMap,id,kind,e.data,e.length,output,capacity);return true;
 }}snprintf(output,capacity,"Raw only: missing Report Map");return true;
}
void fileList(){Serial.println("LAB_PROFILES");if(storeReady){File d=recon.open("/profiles");for(File f=d.openNextFile();f;f=d.openNextFile()){if(!f.isDirectory()&&String(f.name()).endsWith(".ddg"))Serial.printf("LAB_PROFILE %s %u\n",f.name(),unsigned(f.size()));f.close();}d.close();}Serial.println("LAB_END");}
bool serialWrite(const uint8_t* p,size_t n){RadioTransfer transfer;uint32_t at=millis();while(n){size_t k=std::min<size_t>(128,std::min(n,size_t(Serial.availableForWrite())));if(k){k=Serial.write(p,k);p+=k;n-=k;at=millis();}else if(millis()-at>5000)return false;radioTransferTick();delay(1);}return true;}
void exportLog(bool previous){File f=storeReady?recon.open(previous?"/events/previous.csv":"/events/current.csv"):File();if(!f){Serial.println("LAB_ERROR no saved log");return;}RadioTransfer transfer;Serial.printf("LAB_LOG_BEGIN %u\n",unsigned(f.size()));Serial.println("uptime_ms,kind,attribute,length,hex");uint8_t b[256];bool ok=true;while(f.available()&&ok){size_t n=f.read(b,sizeof(b));ok=n&&serialWrite(b,n);}f.close();Serial.println(ok?"LAB_LOG_END":"LAB_ERROR log transfer");}
void exportProfile(){if(working()||!profile->count){Serial.println("LAB_ERROR no stable profile");return;}size_t n=bytes(*profile);uint32_t crc=checksum((uint8_t*)profile,n);RadioTransfer transfer;Serial.printf("LAB_FILE %u %08lx\n",unsigned(n),crc);bool ok=true;char line[540];
 for(size_t off=0;off<n&&ok;off+=256){size_t count=std::min<size_t>(256,n-off);int pos=snprintf(line,sizeof(line),"LAB_DATA %u ",unsigned(off));for(size_t i=0;i<count;++i)pos+=snprintf(line+pos,sizeof(line)-pos,"%02x",((uint8_t*)profile)[off+i]);line[pos++]='\n';ok=serialWrite((uint8_t*)line,pos);}Serial.println(ok?"LAB_FILE_END":"LAB_ERROR transfer");}
void importProfile(const String& command){unsigned n=0;unsigned long crc=0;char extra;if(owned||reconStorageBusy()||sscanf(command.c_str(),"lab import %u %lx %c",&n,&crc,&extra)!=2||n<HeaderSize||n>sizeof(Profile)){Serial.println("LAB_ERROR import length or busy");return;}
 auto* temp=(Profile*)ps_calloc(1,sizeof(Profile));if(!temp){Serial.println("LAB_ERROR memory");return;}RadioTransfer transfer;Serial.println("LAB_READY");size_t received=0;uint32_t at=millis(),ack=at;
 while(received<n&&millis()-at<5000){size_t k=std::min<size_t>(256,std::min<size_t>(Serial.available(),n-received));if(k){k=Serial.readBytes((uint8_t*)temp+received,k);received+=k;at=ack=millis();Serial.printf("LAB_ACK %u\n\n",unsigned(received));}else{if(millis()-ack>250){Serial.printf("LAB_ACK %u\n\n",unsigned(received));ack=millis();}}radioTransferTick();delay(1);}
 bool ok=received==n&&checksum((uint8_t*)temp,n)==crc&&valid(*temp,n);if(ok){memcpy(profile,temp,sizeof(Profile));say("Imported profile / review before emulating");}free(temp);Serial.println(ok?"LAB_OK imported":"LAB_ERROR invalid profile or CRC");}
String hex(const uint8_t* p,size_t n,size_t limit=32){String s;char b[4];for(size_t i=0;i<std::min(n,limit);++i){snprintf(b,sizeof(b),"%02x",p[i]);s+=b;if(i+1<std::min(n,limit))s+=' ';}if(n>limit)s+=" ...";return s;}
const char* stateName(){switch(state.load()){case Working:return "BUSY";case Monitoring:return "CONNECTED";case Emulating:return "EMULATING";case Bridging:return "BRIDGING";case Failed:return "ERROR";default:return "IDLE";}}
}
bool bleLabOwnsRadio(){return owned.load();}
bool bleLabStorageOnCard(){return storeReady&&recon.onCard();}
const char* bleLabStorageName(){return storeReady?recon.medium():"unavailable";}
fs::FS* bleLabStorage(){return storeReady&&!owned?&recon:nullptr;}
bool bleLabStorageSpace(size_t n){return storeReady&&!owned&&recon.fits(n);}
void bleLabSelect(const uint8_t* mac,uint8_t type,const char* name){if(owned)return;memcpy(selectedMac,mac,6);selectedType=type;strlcpy(selectedName,name,sizeof(selectedName));++revision;}
void bleLabObserve(const uint8_t* mac,uint8_t type,int rssi,const uint8_t* data,size_t len,size_t boundary,uint32_t at){if(!advertisements||owned||len>MaxAdvertisement||boundary>len)return;
 if(!advertisementValid(data,boundary)||!advertisementValid(data+boundary,len-boundary))return;
 unsigned slot=0;uint32_t age=0;for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(!a.used||(a.type==type&&!memcmp(a.mac,mac,6))){slot=i;break;}if(uint32_t(at-a.at)>=age){age=at-a.at;slot=i;}}
 auto& a=advertisements[slot];a.used=true;memcpy(a.mac,mac,6);a.type=type;a.rssi=rssi;a.at=at;a.length=len;a.boundary=boundary;memcpy(a.data,data,len);
}
void bleLabBegin(){
 hidMap=(dragon::hid::Map*)ps_calloc(1,sizeof(dragon::hid::Map));profile=(Profile*)ps_calloc(1,sizeof(Profile));advertisements=(Advertisement*)ps_calloc(CacheCount,sizeof(Advertisement));events=(Event*)ps_calloc(64,sizeof(Event));eventMemory=(uint8_t*)ps_malloc(16*sizeof(Event));
 if(!hidMap||!profile||!advertisements||!events||!eventMemory){say("BLE Lab memory unavailable");return;}
 bridgeMemory=(uint8_t*)ps_malloc(16*sizeof(Event));bridgeQueue=bridgeMemory?xQueueCreateStatic(16,sizeof(Event),bridgeMemory,&bridgeControl):nullptr;if(!bridgeQueue){say("Bridge queue memory unavailable");return;}
 init(*profile,"");eventQueue=xQueueCreateStatic(16,sizeof(Event),eventMemory,&eventControl);readDone=xSemaphoreCreateBinaryStatic(&readControl);jobReady=xSemaphoreCreateBinaryStatic(&jobControl);
 if(xTaskCreatePinnedToCore(worker,"ble-lab",8192,nullptr,1,&workerTask,0)!=pdPASS){workerTask=nullptr;say("BLE Lab worker unavailable");return;}
 #ifdef BOARD_AMOLED_175C
 auto* p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"recon");
 if(p&&p->address==0x1000000&&p->size==0x1000000&&ESP.getFlashChipSize()>=0x2000000)storeReady=recon.begin(false,"/recon",4,"recon");
#else
 // Reuse the already-mounted badge filesystem. Never format or repartition.
 storeReady=recon.select();
#endif
 if(storeReady){recon.mkdir("/profiles");recon.mkdir("/events");}
 Serial.printf("LAB_MEDIUM %s\n",recon.medium());
 Serial.printf("LAB_STORAGE ready=%u total=%llu used=%llu profile_bytes=%u\n",storeReady,static_cast<unsigned long long>(storeReady?recon.totalBytes():0),static_cast<unsigned long long>(storeReady?recon.usedBytes():0),unsigned(sizeof(Profile)));
}
void bleLabStop(){bool wasRepeating=beeps.active;beeps.stop();if(!owned){if(wasRepeating)say("Beeper stopped. Radar listening.");return;}cancelled=true;if(!working())start(Stop);}
void bleLabLoop(){
 if(bridgeActive&&millis()-bridgeStarted>=600000)bleLabStop();
 if(replayActive&&millis()-replayStarted>=30000)bleLabStop();
 if(pairRequest&&millis()-pairAt.load()>30000){pairRequest=0;cancelled=true;if(client)client->disconnect();say("Pairing prompt timed out; request cancelled");}
 if(finished.exchange(false)){bool bleBack=true;if(rebind){bleBack=radioRebindBle();rebind=false;}if(beeps.current>=0)beeps.complete(cancelled?dragon::tracker::AttemptResult::Cancelled:soundResult.load(),millis());if(!bleBack)beeps.stop();owned=false;cancelled=false;state=Idle;setRadio(resumeRadio);if(!bleBack)say("Bluetooth did not restart; Wi-Fi radar only until restart");else if(!strcmp(message,"Stopping lab / restoring radar..."))say("Lab stopped. Radar restored; workspace retained.");++revision;}
 if(cancelled&&owned&&!working())start(Stop);
 if((state==Monitoring||state==Bridging)&&client&&!client->isConnected()){say("Peripheral disconnected; returning radio to radar");start(Stop);}
 // Batch queued events into one append/close per application loop.
 String eventBatch;if(logEnabled)eventBatch.reserve(8192);
 Event e;for(unsigned i=0;eventQueue&&i<8&&xQueueReceive(eventQueue,&e,0)==pdTRUE;++i){if(bridgeActive){if(e.kind==4)cancelled=true;else if(e.kind<=2&&xQueueSend(bridgeQueue,&e,0)!=pdTRUE)++bridgeErrors;}
  events[eventHead]=e;eventHead=(eventHead+1)%64;eventCount=std::min(64u,eventCount+1);++revision;
  if(logEnabled&&storeReady)eventBatch+=String(e.at)+","+e.kind+","+e.index+","+e.length+","+hex(e.data,e.length,MaxValue)+"\n";
 }
 if(eventBatch.length()){
  File f=recon.open("/events/current.csv",FILE_APPEND);
  const size_t limit=recon.onCard()?16*1024*1024:1024*1024;
  if(f&&f.size()+eventBatch.length()>limit){f.close();if(recon.exists("/events/previous.csv"))recon.remove("/events/previous.csv");if(!recon.rename("/events/current.csv","/events/previous.csv"))logEnabled=false;else f=recon.open("/events/current.csv",FILE_WRITE);}
  if(logEnabled&&f&&recon.fits(eventBatch.length()+32768)){size_t n=f.print(eventBatch);loggedBytes+=n;if(n!=eventBatch.length())logEnabled=false;}else logEnabled=false;
  f.close();if(!logEnabled){++eventDrops;say("Event log stopped: storage write or reserve failure");}
 }
 if(bridgeActive&&state==Bridging&&!cancelled){Event pending;for(unsigned i=0;i<8&&state==Bridging&&xQueueReceive(bridgeQueue,&pending,0)==pdTRUE;++i){if(pending.index>=profile->count||!local[pending.index])continue;if(pending.kind==2){memcpy(writeData,pending.data,pending.length);writeLength=pending.length;if(!start(BridgeWrite,pending.index))++bridgeErrors;}else{auto& a=profile->attributes[pending.index];memcpy(a.value,pending.data,pending.length);a.length=pending.length;a.flags=0;local[pending.index]->setValue(pending.data,pending.length);if(a.properties&16)local[pending.index]->notify();else if(a.properties&32)local[pending.index]->indicate();}}}
 tickBeeps();
}
bool bleLabCommand(const String& c){if(!c.startsWith("lab "))return false;if(!profile||!workerTask){Serial.println("LAB_ERROR unavailable");return true;}
 if(beeps.active&&c!="lab stop"&&c!="lab status"&&c!="lab beeper status"&&c!="lab events"){Serial.println("LAB_ERROR stop the repeating beeper first");return true;}
 if(c=="lab beeper status"){
  Serial.printf("LAB_BEEPER active=%u all=%u targets=%u attempts=%u acknowledged=%u skipped=%u current=%d\n",beeps.active,beeps.all,beeps.count,beeps.attempts,beeps.acknowledged,beeps.skipped,beeps.current);
  for(unsigned i=0;i<beeps.count;++i){auto& t=beeps.targets[i];char mac[18];macText(t.key.mac,mac);Serial.printf("LAB_BEEP_TARGET %s %u attempts=%u result=%s\n",mac,t.key.addressType,t.attempts,dragon::tracker::resultName(t.result));}
  Serial.println("LAB_END");return true;
 }
 if(c=="lab sound repeat"||c=="lab sound all"){Serial.println(beginBeeps(c.endsWith("all"))?"LAB_OK repeating until lab stop":"LAB_ERROR no fresh targets or radio busy");return true;}
 if(c=="lab status"){Serial.printf("LAB_STATUS state=%s owned=%u storage=%u total=%llu used=%llu attributes=%u partial=%u events=%u drops=%lu logging=%u logged=%lu heap=%u\n",stateName(),owned.load(),storeReady,static_cast<unsigned long long>(storeReady?recon.totalBytes():0),static_cast<unsigned long long>(storeReady?recon.usedBytes():0),working()?0:profile->count,working()?0:profile->flags,eventCount,eventDrops.load(),logEnabled,loggedBytes,ESP.getFreeHeap());Serial.printf("LAB_MESSAGE %s\nLAB_END\n",working()?(soundActive?"Requesting tracker sound":"BLE operation in progress"):message);}
 else if(c=="lab stop"){bleLabStop();Serial.println("LAB_OK stopping");}
 else if(c=="lab demo"&&!owned){demo(*profile);selectedName[0]=0;say("Demo loaded: battery + read/write/notify loopback");Serial.println("LAB_OK demo");}
 else if(c=="lab bridge"){Serial.println(start(Bridge)?"LAB_OK bridge starting / cached reads / local write acknowledgements":"LAB_ERROR connect and discover first");}
 else if(c=="lab bridge status"){Serial.printf("LAB_BRIDGE active=%u writes=%lu errors=%lu queued=%u\nLAB_END\n",bridgeActive.load(),bridgeWrites.load(),bridgeErrors.load(),bridgeQueue?uxQueueMessagesWaiting(bridgeQueue):0);}
 else if(c=="lab clone"){Serial.println(start(Clone)?"LAB_OK starting":"LAB_ERROR busy");}
 else if(c.startsWith("lab inspect ")){char mac[18];unsigned t;char tail;unsigned m[6];if(sscanf(c.c_str(),"lab inspect %17s %u %c",mac,&t,&tail)==2&&strlen(mac)==17&&t<=3&&sscanf(mac,"%2x:%2x:%2x:%2x:%2x:%2x",m,m+1,m+2,m+3,m+4,m+5)==6&&!owned){uint8_t b[6];for(int i=0;i<6;++i)b[i]=m[i];bleLabSelect(b,t,mac);Serial.println(start(Discover)?"LAB_OK connecting":"LAB_ERROR busy");}else Serial.println("LAB_ERROR address/type or busy");}
 else if(c=="lab security"){Serial.printf("LAB_SECURITY enabled=%u mitm=%u bond=%u encrypted=%u authenticated=%u bonded=%u prompt=%u code=%06lu mtu=%u\n",pairingEnabled,pairingMitm,pairingBond,encrypted.load(),authenticated.load(),bonded.load(),pairRequest.load(),pairCode.load(),client&&owned&&client->isConnected()?client->getMTU():0);Serial.println("LAB_END");}
 else if(c.startsWith("lab pairing ")&&!owned){unsigned enabled,mitm,bond;char tail;bool ok=sscanf(c.c_str(),"lab pairing %u %u %u %c",&enabled,&mitm,&bond,&tail)==3&&enabled<2&&mitm<2&&bond<2;if(ok){pairingEnabled=enabled;pairingMitm=mitm;pairingBond=bond;}Serial.println(ok?"LAB_OK pairing configured for next connection":"LAB_ERROR pairing flags");}
 else if(c=="lab secure")Serial.println(pairingEnabled&&start(Secure)?"LAB_OK pending":"LAB_ERROR enable pairing before connecting");
 else if(c=="lab confirm yes"||c=="lab confirm no"){bool ok=pairRequest==2&&client&&client->isConnected();if(ok){ok=NimBLEDevice::injectConfirmPasskey(client->getConnInfo(),c.endsWith("yes"));pairRequest=0;}Serial.println(ok?"LAB_OK comparison submitted":"LAB_ERROR no numeric comparison");}
 else if(c.startsWith("lab passkey ")){String pin=c.substring(12);bool ok=pin.length()==6&&pairRequest==1&&client&&client->isConnected();for(unsigned i=0;ok&&i<6;++i)ok=isDigit(pin[i]);if(ok){ok=NimBLEDevice::injectPassKey(client->getConnInfo(),pin.toInt());pairRequest=0;}Serial.println(ok?"LAB_OK passkey submitted":"LAB_ERROR six digits / no prompt");}
 else if(c=="lab bonds"&&!owned){for(int i=0;i<NimBLEDevice::getNumBonds();++i){auto a=NimBLEDevice::getBondedAddress(i);Serial.printf("LAB_BOND %s %u\n",a.toString().c_str(),a.getType());}Serial.println("LAB_END");}
 else if(c.startsWith("lab forget ")&&!owned){char address[18],extra;unsigned type;uint8_t mac[6];bool ok=sscanf(c.c_str(),"lab forget %17s %u %c",address,&type,&extra)==2&&type<=3&&dragon::tx::parseMac(address,mac,false)&&NimBLEDevice::deleteBond(NimBLEAddress(mac,uint8_t(type)));Serial.println(ok?"LAB_OK bond removed":"LAB_ERROR address/type/bond");}
 else if(c.startsWith("lab select ")&&!owned){char mac[18],tail;unsigned type;uint8_t bytes[6];bool ok=sscanf(c.c_str(),"lab select %17s %u %c",mac,&type,&tail)==2&&type<=3&&dragon::tx::parseMac(mac,bytes,false);bool found=false;if(ok)for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(a.used&&a.type==type&&!memcmp(a.mac,bytes,6)&&millis()-a.at<30000){bleLabSelect(bytes,type,mac);found=true;break;}}Serial.println(found?"LAB_OK selected":"LAB_ERROR select a fresh observed address/type");}
 else if(c=="lab replay"||c=="lab replay identity"){if(!owned){replayIdentity=c.endsWith("identity");Serial.println(start(Replay)?"LAB_OK starting":"LAB_ERROR busy");}else Serial.println("LAB_ERROR busy");}
 else if(c=="lab ibeacon"){Serial.println(prepareBeacon()?"LAB_OK iBeacon identity copied; start Spoof iBeacon in Radio tools":"LAB_ERROR select a fresh iBeacon advertisement while idle");}
 else if(c=="lab sound")Serial.println(tagSound()?"LAB_OK sound request pending; audibility unverified":"LAB_ERROR select a fresh tracker or connect it first; stop other tools");
 else if(c=="lab subscriptions"&&!working()){for(unsigned i=0;i<MaxAttributes;++i)if(subscriptions[i])Serial.printf("LAB_SUB %u\n",i);Serial.println("LAB_END");}
 else if(c.startsWith("lab unsubscribe ")){unsigned i;char tail;bool ok=sscanf(c.c_str(),"lab unsubscribe %u %c",&i,&tail)==1&&i<profile->count&&remote[i]&&start(Unsubscribe,i);Serial.println(ok?"LAB_OK pending":"LAB_ERROR attribute or connection");}
 else if(c.startsWith("lab write ")||c.startsWith("lab writenr ")){bool nr=c.startsWith("lab writenr ");unsigned i;int pos=0;bool ok=state==Monitoring&&sscanf(c.c_str(),nr?"lab writenr %u %n":"lab write %u %n",&i,&pos)==1&&pos>0&&i<profile->count&&remote[i]&&(profile->attributes[i].properties&(nr?4:8));if(ok)ok=decodeHex(c.c_str()+pos,writeData,sizeof(writeData),writeLength)&&start(nr?WriteNr:Write,i);Serial.println(ok?"LAB_OK pending":"LAB_ERROR invalid value, permission, or connection");}
 else if(c.startsWith("lab mtu ")){unsigned n;char tail;bool ok=state==Monitoring&&sscanf(c.c_str(),"lab mtu %u %c",&n,&tail)==1&&n>=23&&n<=517;if(ok){requestedMtu=n;ok=start(Mtu);}Serial.println(ok?"LAB_OK pending":"LAB_ERROR MTU/connection");}
 else if(c.startsWith("lab delete ")){String n=c.substring(11);Serial.println(!owned&&storeReady&&safeName(n.c_str())&&recon.remove(path(n.c_str()))?"LAB_OK deleted":"LAB_ERROR file/name/busy");}
 else if(c=="lab hid"&&!working()){bool any=false;for(unsigned i=0;i<profile->count;++i){auto& a=profile->attributes[i];if(a.kind!=Characteristic||!uuidEqual(a.uuid,"2a4b"))continue;any=true;auto h=parseHidMap(a.value,a.length);Serial.printf("LAB_HID index=%u valid=%u partial=%u reports=%u collections=%u items=%u status=%s\n",i,h.valid,h.unsupported||a.flags,h.count,h.collections,h.items,h.error);if(h.valid)for(unsigned j=0;j<h.count;++j){auto& r=h.reports[j];Serial.printf("LAB_HID_REPORT id=%u input_bits=%lu output_bits=%lu feature_bits=%lu\n",r.id,r.bits[0],r.bits[1],r.bits[2]);}}if(!any)Serial.println("LAB_HID no captured Report Map");Serial.println("LAB_END");}
 else if(c.startsWith("lab hid fields ")&&!working()){
  unsigned index;char extra;bool ok=sscanf(c.c_str(),"lab hid fields %u %c",&index,&extra)==1&&index<profile->count&&uuidEqual(profile->attributes[index].uuid,"2a4b")&&!profile->attributes[index].flags;
  if(ok){auto& a=profile->attributes[index];ok=dragon::hid::parse(*hidMap,a.value,a.length);if(ok)for(unsigned i=0;i<hidMap->count;++i){auto& f=hidMap->fields[i];Serial.printf("LAB_HID_FIELD id=%u kind=%u offset=%u width=%u count=%u variable=%u relative=%u usage_min=%08lx usage_max=%08lx usages=%u\n",f.id,f.kind+1,f.offset,f.width,f.count,!!(f.flags&2),!!(f.flags&4),f.first,f.last,f.usageCount);}}
  Serial.println(ok?"LAB_END":"LAB_ERROR no complete supported map");
 }
 else if(c.startsWith("lab hid decode ")&&!working()){
  unsigned index,id,kind;int pos=0;uint8_t data[512];size_t count=0;char output[400];bool ok=sscanf(c.c_str(),"lab hid decode %u %u %u %n",&index,&id,&kind,&pos)==3&&pos>0&&index<profile->count&&id<=255&&kind>=1&&kind<=3&&uuidEqual(profile->attributes[index].uuid,"2a4b")&&!profile->attributes[index].flags&&decodeHex(c.c_str()+pos,data,sizeof(data),count);
  if(ok){auto& a=profile->attributes[index];dragon::hid::parse(*hidMap,a.value,a.length);ok=dragon::hid::decode(*hidMap,id,kind-1,data,count,output,sizeof(output));Serial.printf("LAB_HID_DECODE %s\n",output);}Serial.println(ok?"LAB_END":"LAB_ERROR map or report");
 }
 else if(c=="lab hid events"&&!working()){char decoded[400];for(unsigned i=0;i<eventCount;++i){auto& e=events[(eventHead+64-eventCount+i)%64];if(hidEvent(e,decoded,sizeof(decoded)))Serial.printf("LAB_HID_EVENT at=%lu index=%u %s\n",e.at,e.index,decoded);}Serial.println("LAB_END");}
 else if(c=="lab fingerprints"){for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(!a.used||millis()-a.at>=60000)continue;auto insight=inspectAdvertisement(a.data,a.length,a.boundary);char mac[18];macText(a.mac,mac);Serial.printf("LAB_FINGERPRINT %s %u rssi=%d company=%04x appearance=%u tx=%s%d protocol=%s / vendor=%s / address=%s\n",mac,a.type,a.rssi,insight.company,insight.appearance,insight.hasPower?"":"unknown/",insight.power,insight.protocol,companyName(insight.company),addressName(a.type,a.mac));}Serial.println("LAB_END");}
 else if(c.startsWith("lab read ")||c.startsWith("lab subscribe ")){bool read=c.startsWith("lab read ");unsigned i;char tail;bool parse=sscanf(c.c_str(),read?"lab read %u %c":"lab subscribe %u %c",&i,&tail)==1;Serial.println(parse&&i<profile->count&&(read?profile->attributes[i].kind!=Service:remote[i]!=nullptr)&&start(read?Read:Subscribe,i)?"LAB_OK pending":"LAB_ERROR attribute or connection");}
 else if(c.startsWith("lab notify ")&&state==Emulating){unsigned i;char tail;if(sscanf(c.c_str(),"lab notify %u %c",&i,&tail)==1&&i<profile->count&&local[i]){bool ok=profile->attributes[i].properties&16?local[i]->notify():local[i]->indicate();Serial.println(ok?"LAB_OK notified":"LAB_ERROR no subscribed client");}else Serial.println("LAB_ERROR attribute");}
 else if(c=="lab storage initialize"&&!owned&&!storeReady){auto* p=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"recon");if(p&&p->address==0x1000000&&p->size==0x1000000&&ESP.getFlashChipSize()>=0x2000000){storeReady=recon.begin(true,"/recon",4,"recon");if(storeReady){recon.mkdir("/profiles");recon.mkdir("/events");}}Serial.println(storeReady?"LAB_OK storage initialized":"LAB_ERROR storage");}
 else if(c=="lab adverts"){for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(!a.used||millis()-a.at>=60000)continue;char mac[18];macText(a.mac,mac);String line=String("LAB_AD ")+mac+" "+a.type+" "+a.rssi+" "+a.boundary+" "+hex(a.data,a.length,MaxAdvertisement)+"\n";serialWrite((const uint8_t*)line.c_str(),line.length());}Serial.println("LAB_END");}
 else if(c=="lab nearby"){for(auto& d:contacts)if(d.used&&d.ble&&millis()-d.seen<60000){char mac[18];macText(d.mac,mac);String name=d.name;name.replace('\n',' ');name.replace('\r',' ');Serial.printf("LAB_DEVICE %s %u %d %s\n",mac,d.addressType,d.rssi,name.c_str());}Serial.println("LAB_END");}
 else if(c=="lab list")fileList();
 else if(c.startsWith("lab save "))Serial.println(save(c.substring(9).c_str())?"LAB_OK saved":"LAB_ERROR save/name/storage/busy");
 else if((c.startsWith("lab load ")||c.startsWith("lab compare "))&&!owned){bool cmp=c.startsWith("lab compare ");auto* temp=(Profile*)ps_calloc(1,sizeof(Profile));bool ok=temp&&readProfile(c.substring(cmp?12:9).c_str(),*temp);if(ok){if(cmp){auto d=compare(*profile,*temp);Serial.printf("LAB_DIFF added=%u removed=%u changed=%u\n",d.added,d.removed,d.changed);}else{memcpy(profile,temp,sizeof(Profile));say("Saved profile loaded");}Serial.println("LAB_OK");}else Serial.println("LAB_ERROR file or CRC");free(temp);}
 else if(c=="lab export")exportProfile();
 else if(c.startsWith("lab import "))importProfile(c);
 else if(c=="lab log on"||c=="lab log off"){logEnabled=c.endsWith("on")&&storeReady;Serial.printf("LAB_LOG %u\n",logEnabled);}
 else if(c=="lab log export current"||c=="lab log export previous")exportLog(c.endsWith("previous"));
 else if(c=="lab events"){for(unsigned i=0;i<eventCount;++i){auto& e=events[(eventHead+64-eventCount+i)%64];String line=String("LAB_EVENT ")+e.at+" "+e.kind+" "+e.index+" "+e.length+" "+hex(e.data,e.length,MaxValue)+"\n";if(!serialWrite((const uint8_t*)line.c_str(),line.length()))break;}Serial.println("LAB_END");}
 else Serial.println("LAB_ERROR unknown command or busy");return true;
}

// Touch UI is built on the app task only. BLE callbacks never touch LVGL.
namespace {
enum View {Overview,Nearby,AdvertisementView,Gatt,AttributeView,EventView,Saved,WriteView,BeeperDetails,ProfileGuide};View view=Overview;int devicePageRequested=0;bool beeperMode=false,beeperRequested=false,showAllBle=false;
lv_obj_t* viewRoot=nullptr;lv_obj_t* viewBody=nullptr;lv_obj_t* viewStatus=nullptr;uint32_t drawn=0,lastView=0;unsigned attrIndex=0;bool redraw=true;lv_obj_t* hexInput=nullptr;bool writeNoResponse=false;char writeEditor[65]{};
dragon::DeviceKey nearbyKeys[20]{};char savedNames[48][33]{};unsigned savedCount=0;
void drawLab();
String props(uint8_t p){String s;if(p&2)s+="READ ";if(p&4)s+="WRITE-NR ";if(p&8)s+="WRITE ";if(p&16)s+="NOTIFY ";if(p&32)s+="INDICATE ";return s.length()?s:"No read/write access";}
const char* valueState(uint8_t flags){return flags&ReadFailed?"Read unavailable / protected or rejected":flags&ValueTruncated?"Value truncated":flags&NotRead?"Not readable / no value captured":"Value available in workspace";}
lv_obj_t* text(lv_obj_t* p,const String& s,int x,int y,int w,const lv_font_t* f=font18(),uint32_t c=uiColors().ink){auto* o=lv_label_create(p);lv_label_set_text(o,s.c_str());dragon::labui::pos(o,x,y);dragon::labui::width(o,w);lv_obj_set_style_text_font(o,uiFont(f),0);lv_obj_set_style_text_color(o,lv_color_hex(c),0);return o;}
void tap(lv_event_t* e);
void btn(lv_obj_t* p,const String& name,int x,int y,int w,int h,int id){auto* b=lv_btn_create(p);dragon::labui::pos(b,x,y);dragon::labui::size(b,w,h);lv_obj_set_style_bg_color(b,lv_color_hex(uiColors().surface),0);lv_obj_set_style_border_color(b,lv_color_hex(uiColors().border),0);lv_obj_set_style_border_width(b,1,0);lv_obj_set_style_radius(b,uiAscii()?0:12,0);lv_obj_add_event_cb(b,tap,(id==1||id==3)?LV_EVENT_PRESSED:LV_EVENT_CLICKED,(void*)(intptr_t)id);auto* l=text(b,name,0,0,w-12);lv_obj_center(l);lv_obj_set_style_text_align(l,LV_TEXT_ALIGN_CENTER,0);}
void entry(const String& a,const String& b,unsigned row,int id){auto* button=lv_btn_create(viewBody);dragon::labui::pos(button,0,row*72);dragon::labui::size(button,334,66);lv_obj_set_style_bg_color(button,lv_color_hex(uiColors().surface),0);lv_obj_set_style_radius(button,uiAscii()?0:10,0);lv_obj_set_style_pad_all(button,px(9),0);lv_obj_add_event_cb(button,tap,LV_EVENT_CLICKED,(void*)(intptr_t)id);auto* top=text(button,a,0,0,312,font16());lv_label_set_long_mode(top,LV_LABEL_LONG_DOT);dragon::labui::height(top,21);auto* detail=text(button,b,0,27,312,font14(),uiColors().muted);lv_label_set_long_mode(detail,LV_LABEL_LONG_DOT);dragon::labui::height(detail,18);
#ifdef BOARD_WAVESHARE_C5_169
  lv_obj_set_y(button,row*50);lv_obj_set_height(button,46);lv_obj_set_style_pad_all(button,4,0);
  lv_obj_set_pos(top,0,0);lv_obj_set_height(top,18);lv_obj_set_pos(detail,0,21);lv_obj_set_height(detail,16);
#endif
}
void tap(lv_event_t* e){int id=(intptr_t)lv_event_get_user_data(e);if(id==1){bleLabStop();uiShow("radar");return;}if(id==2){if(beeperMode&&view==Nearby){bleLabStop();uiShow("ble-attacks");return;}view=beeperMode?Nearby:Overview;redraw=true;return;}if(id==3){bleLabStop();redraw=true;return;}
 if(id==4020||id==4021){bleLabCommand(id==4020?"lab confirm yes":"lab confirm no");redraw=true;return;}
 if(id>=4000&&id<4010&&hexInput){char c[2]={char('0'+id-4000),0};lv_textarea_add_text(hexInput,c);return;}
 if(id==4010&&hexInput){lv_textarea_del_char(hexInput);return;}
 if(id==4011&&hexInput){bleLabCommand(String("lab passkey ")+lv_textarea_get_text(hexInput));redraw=true;return;}
 if(working()||beeps.active)return;
 if(view==ProfileGuide&&(id==11||id==16||id==17||id==18)&&(!profile->count||profile->addressType!=selectedType||memcmp(profile->mac,selectedMac,6))){say("Discover this selected device before using its profile");redraw=true;return;}
 if(id>=3000&&id<=3015&&hexInput){const char chars[]="0123456789ABCDEF";char c[2]={chars[id-3000],0};lv_textarea_add_text(hexInput,c);return;}
 if(id==3016&&hexInput){lv_textarea_del_char(hexInput);return;}
 if(id==3017&&hexInput){String command=String(writeNoResponse?"lab writenr ":"lab write ")+attrIndex+" "+lv_textarea_get_text(hexInput);bleLabCommand(command);view=AttributeView;redraw=true;return;}
 if(id==3018){if(hexInput)strlcpy(writeEditor,lv_textarea_get_text(hexInput),sizeof(writeEditor));writeNoResponse=!writeNoResponse;redraw=true;return;}
 if(id>=100&&id<120&&!owned){auto k=nearbyKeys[id-100];int i=findContact(k);if(i<0){say("Peripheral is no longer in the list; refresh nearby devices");redraw=true;return;}bleLabSelect(k.mac,k.addressType,contacts[i].name);beeps.reset(false,millis());if(beeperMode)say("Start repeating requests, or choose Beep All. Stop ends the session.");view=beeperMode?BeeperDetails:AdvertisementView;}
 else if(id>=1000&&id<1000+int(profile->count)){attrIndex=id-1000;view=AttributeView;}
 else if(id>=2000&&id<2000+int(savedCount)&&!owned){if(readProfile(savedNames[id-2000],*profile)){say("Saved profile loaded");view=Gatt;}else say("Profile CRC/read failed");}
 else switch(id){case 31:view=Nearby;break;case 32:beeperMode=true;showAllBle=false;view=Nearby;break;case 33:showAllBle=!showAllBle;view=Nearby;break;case 10:view=Nearby;break;case 11:view=Gatt;break;case 12:view=EventView;break;case 13:view=Saved;break;case 14:if(!owned){demo(*profile);selectedName[0]=0;say("Demo profile ready");view=Gatt;}break;
 case 15:logEnabled=!logEnabled&&storeReady;break;case 16:{if(!owned){auto* box=uiMessageBox(viewRoot,"Emulate this profile?","Creates a connectable local BLE peripheral. Radar pauses until Stop or Home. Bond keys and original device behavior are not copied.",nullptr,true);dragon::labui::size(box,340,265);lv_obj_center(box);btn(box,"START EMULATION",25,175,270,45,17);}return;}
 case 17:start(Clone);view=Overview;break;case 18:{char n[33];snprintf(n,sizeof(n),"profile-%08lx",esp_random());save(n);break;}
 case 19:view=AdvertisementView;break;case 20:start(Discover);if(view!=ProfileGuide)view=Overview;break;case 21:{if(!owned){dragon::DeviceKey k{};k.radio=1;k.addressType=selectedType;memcpy(k.mac,selectedMac,6);if(huntDevice(k,0))uiShow("hunt");}return;}
 case 26:if(!owned){pairingEnabled=!pairingEnabled;pairingMitm=true;pairingBond=false;say(pairingEnabled?"Pairing enabled / authenticated / no stored bond":"Pairing disabled");}break;
 case 27:if(!owned){replayIdentity=false;start(Replay);view=Overview;}break;
 case 29:start(Bridge);view=Overview;break;
 case 28:beeperMode=true;view=BeeperDetails;if(!beginBeeps(false))say("Select a fresh tracker and stop other tools first");break;
 case 34:beeperMode=true;view=BeeperDetails;if(!beginBeeps(true))say("No fresh Find My / Find Hub candidates, or radio busy");break;
 case 30:if(prepareBeacon())uiShow("ibeacon");else say("Select a fresh iBeacon advertisement while idle");return;
 case 25:writeEditor[0]=0;writeNoResponse=!(profile->attributes[attrIndex].properties&8);view=WriteView;break;
 case 22:start(Read,attrIndex);break;case 23:start(subscriptions[attrIndex]?Unsubscribe:Subscribe,attrIndex);break;
 case 24:if(state==Emulating&&local[attrIndex]){if(profile->attributes[attrIndex].properties&16)local[attrIndex]->notify();else if(profile->attributes[attrIndex].properties&32)local[attrIndex]->indicate();}break;
 }redraw=true;
}
void drawLab(){
 int scroll=!redraw&&viewBody?lv_obj_get_scroll_y(viewBody):0;
 lv_obj_clean(viewRoot);hexInput=nullptr;auto* heading=text(viewRoot,beeperMode?"FIND MY BEEPER":"BLE LAB",69,42,328,font26(),uiColors().accent);lv_obj_set_style_text_align(heading,LV_TEXT_ALIGN_CENTER,0);viewStatus=text(viewRoot,String(stateName())+" / "+(owned?"RADAR PAUSED":"RADAR LISTENING"),69,79,328,font16(),uiColors().muted);
 viewBody=lv_obj_create(viewRoot);dragon::labui::pos(viewBody,57,111);dragon::labui::size(viewBody,352,267);lv_obj_set_style_bg_opa(viewBody,LV_OPA_TRANSP,0);lv_obj_set_style_border_width(viewBody,0,0);lv_obj_set_style_pad_all(viewBody,0,0);
 btn(viewRoot,"HOME",123,397,102,42,1);btn(viewRoot,owned||beeps.active||view==Overview?"STOP":"BACK",239,397,102,42,owned||beeps.active||view==Overview?3:2);
 if(pairRequest){char pairingCode[7];snprintf(pairingCode,sizeof(pairingCode),"%06lu",pairCode.load());text(viewBody,pairRequest==2?String("Confirm matching code on BOTH devices\n\n")+String(pairingCode):String("Enter the six-digit code shown by your peripheral"),4,4,326);if(pairRequest==2){btn(viewBody,"MATCH",0,145,160,44,4020);btn(viewBody,"REJECT",174,145,160,44,4021);}else{hexInput=lv_textarea_create(viewBody);dragon::labui::pos(hexInput,4,80);dragon::labui::size(hexInput,326,48);lv_textarea_set_max_length(hexInput,6);lv_textarea_set_accepted_chars(hexInput,"0123456789");lv_textarea_set_one_line(hexInput,true);lv_textarea_set_text(hexInput,"");for(int i=0;i<10;++i){char label[2]={char('0'+i),0};btn(viewBody,label,(i%5)*67,142+(i/5)*46,61,40,4000+i);}btn(viewBody,"DELETE",0,242,160,44,4010);btn(viewBody,"SUBMIT",174,242,160,44,4011);}drawn=revision;redraw=false;return;}
 if(beeps.active||beeps.current>=0||(view==BeeperDetails&&beeps.count)){
  String status=String(beeps.active?(beeps.all?"BEEP ALL":"REPEAT TRACKER"):"STOPPED / RESULTS")+" / "+beeps.count+" targets\n"+beeps.attempts+" attempts / "+beeps.acknowledged+" writes acknowledged\n"+beeps.skipped+" unsupported or rejected";
  text(viewBody,status,4,0,326,font16());
  char mac[18]="";if(beeps.last>=0)macText(beeps.targets[beeps.last].key.mac,mac);
  text(viewBody,String(mac)+"\n"+(working()?"Request in progress...":message),4,82,326,font16(),uiColors().accent);
  text(viewBody,"Repeats until Stop. One tracker at a time. Stale addresses wait for a fresh signal. Listen to confirm sound.",4,166,326,font14());
  int resultsY=248;
  if(!beeps.active&&beeps.current<0){btn(viewBody,"REPEAT SELECTED",0,248,334,44,28);btn(viewBody,"BEEP ALL",0,302,334,44,34);resultsY=366;}
  for(unsigned i=0;i<std::min(beeps.count,20u);++i){auto& t=beeps.targets[i];macText(t.key.mac,mac);text(viewBody,String(mac)+" / "+t.attempts+" attempts\n"+dragon::tracker::resultName(t.result),4,resultsY+i*52,326,font14());}
  if(beeps.count>20)text(viewBody,String(beeps.count-20)+" more targets / all results available in USB Beeper results",4,resultsY+20*52,326,font14());
  lv_obj_update_layout(viewBody);if(scroll)lv_obj_scroll_to_y(viewBody,scroll,LV_ANIM_OFF);
  drawn=revision;redraw=false;return;
 }
 if(working()){text(viewBody,"Working...\n\nThe interface remains responsive.\nStop or Home cancels after the current Bluetooth request.",5,5,322);drawn=revision;redraw=false;return;}
 if(view==Overview){unsigned n=0;text(viewBody,message,3,0,327,font16(),uiColors().accent);auto* panel=lv_obj_create(viewBody);lv_obj_remove_style_all(panel);dragon::labui::pos(panel,0,66);dragon::labui::size(panel,334,8*72);auto* original=viewBody;viewBody=panel;
  if(*selectedName)entry("Selected peripheral",selectedName,n++,19);entry("Nearby BLE","Advertisement inspector / GATT",n++,10);entry(pairingEnabled?"Pairing enabled":"Pairing disabled","Toggle before connecting / no stored bonds",n++,26);entry("Find My Beeper","Repeat one tracker / Beep All / Stop",n++,32);entry("GATT workspace",String(profile->count)+" attributes / "+profile->name,n++,11);entry("Live events",String(eventCount)+" retained / "+eventDrops.load()+" dropped",n++,12);entry("Saved profiles",storeReady?String(recon.medium())+" / "+String(uint32_t((recon.totalBytes()-recon.usedBytes())/1048576))+" MB free":"Storage needs initialization",n++,13);if(state==Monitoring)entry("Start GATT bridge","Cached reads / forwards writes + notifications",n++,29);entry("Emulate profile","Local peripheral / explicit start",n++,16);entry("Save workspace","Unique filename; never overwrites",n++,18);entry(logEnabled?"Event logging: ON":"Event logging: OFF","CSV / two rotating CSV logs",n++,15);entry("Load demo profile","Battery + read/write/notify",n++,14);dragon::labui::height(panel,n*72);
#ifdef BOARD_WAVESHARE_C5_169
  lv_obj_set_height(panel,n*50);
#endif
  viewBody=original;
  }else if(view==BeeperDetails){char mac[18];macText(selectedMac,mac);auto* advert=selectedAdvert();String detail=String(mac)+"\n"+(advert?String(advert->rssi)+" dBm / observed "+((millis()-advert->at)/1000)+"s ago":"Refresh the tracker before requesting sound");text(viewBody,detail,4,0,326,font16());btn(viewBody,"START REPEATING BEEPS",0,70,334,48,28);btn(viewBody,"CHOOSE TRACKER",0,128,334,42,31);text(viewBody,message,4,184,326,font16(),uiColors().accent);
 }else if(view==Nearby){unsigned n=0,slot=0;if(beeperMode){entry("BEEP ALL","Repeat fresh Find My / Find Hub candidates until Stop",n++,34);entry("Refresh nearby trackers","Choose your tracker by name or address",n++,31);entry(showAllBle?"Show tracker candidates":"Show all BLE devices",showAllBle?"Filter to Find My / Find Hub signals":"For accessories without a recognized advert",n++,33);}int order[MAX_CONTACTS];unsigned total=0;for(unsigned i=0;i<MAX_CONTACTS;++i)if(contacts[i].used&&contacts[i].ble&&(!beeperMode||showAllBle||contacts[i].match.family==dragon::Family::Tracker||contacts[i].match.family==dragon::Family::GoogleTag)&&millis()-contacts[i].seen<(beeperMode?30000:60000))order[total++]=i;std::sort(order,order+total,[](int a,int b){return contacts[a].rssi>contacts[b].rssi;});for(unsigned j=0;j<total&&slot<20;++j){auto& c=contacts[order[j]];nearbyKeys[slot]=contactKey(c);char mac[18];macText(c.mac,mac);entry(*c.name?String(c.name):String(mac),String(c.rssi)+" dBm / "+addressName(c.addressType,c.mac),n++,100+slot);++slot;}if(!slot)text(viewBody,"Waiting for advertisements.\nStop the connection to scan again.",4,n*72+15,326);
 }else if(view==ProfileGuide){
  char mac[18];macText(selectedMac,mac);bool same=!working()&&profile->count&&profile->addressType==selectedType&&!memcmp(profile->mac,selectedMac,6);
  String explanation=String(selectedName)+"\n"+mac+"\n\nDiscover the device's readable GATT services, save a profile, then stop the connection before emulating it. Protected values and original device behavior are not copied.\n\n"+(same?String(profile->count)+" attributes in this device's workspace.":"Discover this device to create its workspace.");
  auto* detail=text(viewBody,explanation,4,0,326,font16());lv_obj_update_layout(detail);int y=logical(lv_obj_get_height(detail))+14;
  if(!owned)btn(viewBody,"CONNECT + DISCOVER",0,y,334,44,20);
  if(same){btn(viewBody,"VIEW GATT WORKSPACE",0,y+54,334,44,11);btn(viewBody,"SAVE DEVICE PROFILE",0,y+108,334,44,18);if(!owned)btn(viewBody,"EMULATE THIS PROFILE",0,y+162,334,44,16);}
 }else if(view==AdvertisementView){char mac[18];macText(selectedMac,mac);String s=String(selectedName)+"\n"+mac+"\n"+addressName(selectedType,selectedMac)+"\n";for(unsigned i=0;i<CacheCount;++i){auto& a=advertisements[i];if(a.used&&a.type==selectedType&&!memcmp(a.mac,selectedMac,6)){s+=String(a.rssi)+" dBm / "+((millis()-a.at)/1000)+"s ago\n";auto insight=inspectAdvertisement(a.data,a.length,a.boundary);s+=String(insight.protocol)+"\n"+companyName(insight.company)+" / CID "+String(insight.company,HEX)+"\nAppearance "+insight.appearance+"\n";if(insight.hasPower)s+="TX power "+String(insight.power)+" dBm (not distance)\n";for(size_t off=0;off<a.length;){if(off==a.boundary)s+="SCAN RESPONSE\n";uint8_t n=a.data[off++];if(!n){off=off<=a.boundary?a.boundary:a.length;continue;}uint8_t type=a.data[off++];s+="AD 0x"+String(type,HEX)+" / "+String(n-1)+" bytes\n"+hex(a.data+off,n-1)+"\n";off+=n-1;}break;}}auto* l=text(viewBody,s,4,0,326,font16());lv_obj_update_layout(l);int y=logical(lv_obj_get_height(l))+18;btn(viewBody,"CONNECT + DISCOVER",0,y,334,48,20);btn(viewBody,"HUNT THIS SIGNAL",0,y+59,334,48,21);btn(viewBody,"REPLAY ADVERT / 30s",0,y+118,334,48,27);btn(viewBody,"FIND MY BEEPER",0,y+177,334,48,28);btn(viewBody,"USE IBEACON",0,y+236,334,48,30);
 }else if(view==Gatt){unsigned n=0;for(unsigned i=0;i<profile->count;++i){auto& a=profile->attributes[i];String top=String(a.kind==Service?"SERVICE ":a.kind==Characteristic?"CHAR ":"DESC ")+(uuidName(a.uuid)?uuidName(a.uuid):a.uuid);entry(top,a.kind==Service?"Primary service":a.kind==Characteristic?props(a.properties):String(a.length)+" bytes / "+valueState(a.flags),n++,1000+i);}if(!n)text(viewBody,"Connect to a peripheral, load a saved profile, or load the demo.",4,16,326);
 }else if(view==AttributeView&&attrIndex<profile->count){auto& a=profile->attributes[attrIndex];String s=String(uuidName(a.uuid)?uuidName(a.uuid):"Custom attribute")+"\n"+a.uuid+"\nIndex "+attrIndex+" / handle "+a.handle+"\n"+props(a.properties)+"\n"+valueState(a.flags)+"\nLength "+a.length+" bytes\n\n"+hex(a.value,a.length,128);auto* l=text(viewBody,s,4,0,326,font16());lv_obj_update_layout(l);int y=logical(lv_obj_get_height(l))+16;if(uuidEqual(a.uuid,"2a4b")&&!a.flags){auto h=parseHidMap(a.value,a.length);String layout=String("HID map: ")+h.error;for(unsigned i=0;h.valid&&i<h.count;++i){auto& r=h.reports[i];layout+="\nID "+String(r.id)+" / bits I:"+r.bits[0]+" O:"+r.bits[1]+" F:"+r.bits[2];}auto* report=text(viewBody,layout,4,y,326,font16());lv_obj_update_layout(report);y+=logical(lv_obj_get_height(report))+14;}if(a.kind==Characteristic){if(state==Monitoring){if(a.properties&2)btn(viewBody,"READ VALUE",0,y,334,46,22);if(a.properties&12)btn(viewBody,"WRITE HEX VALUE",0,y+112,334,46,25);if(a.properties&48)btn(viewBody,subscriptions[attrIndex]?"UNSUBSCRIBE":"SUBSCRIBE",0,y+56,334,46,23);}if(state==Emulating&&(a.properties&48))btn(viewBody,"SEND CURRENT VALUE",0,y,334,46,24);}
 }else if(view==WriteView){text(viewBody,String("WRITE #")+attrIndex+" / "+(writeNoResponse?"NO RESPONSE":"WITH RESPONSE"),3,0,328,font16());hexInput=lv_textarea_create(viewBody);dragon::labui::pos(hexInput,3,30);dragon::labui::size(hexInput,328,66);lv_textarea_set_max_length(hexInput,64);lv_textarea_set_accepted_chars(hexInput,"0123456789ABCDEF");lv_textarea_set_placeholder_text(hexInput,"Hex bytes / 32 bytes maximum");lv_textarea_set_text(hexInput,writeEditor);const char chars[]="0123456789ABCDEF";for(int i=0;i<16;++i){char label[2]={chars[i],0};btn(viewBody,label,(i%4)*84,108+(i/4)*42,78,38,3000+i);}btn(viewBody,"DELETE",0,284,162,42,3016);btn(viewBody,"SEND",174,284,162,42,3017);if((profile->attributes[attrIndex].properties&12)==12)btn(viewBody,"TOGGLE RESPONSE",0,336,334,42,3018);
 }else if(view==EventView){String s;for(unsigned i=0;i<std::min(eventCount,16u);++i){auto& e=events[(eventHead+63-i)%64];s+=String(e.at/1000)+"s / #"+e.index+" / "+(e.kind==0?"notify":e.kind==1?"indicate":e.kind==2?"local write":e.kind==3?"peer connected":e.kind==5?"remote write":e.kind==6?"bridge error":e.kind==7?"tracker response":"peer left")+"\n"+hex(e.data,e.length,24)+"\n";char decoded[400];if(hidEvent(e,decoded,sizeof(decoded)))s+=String(decoded)+"\n";s+="\n";}text(viewBody,s.length()?s:"No notifications or local writes yet.",4,0,326,font16());
 }else if(view==Saved){savedCount=0;if(storeReady){File d=recon.open("/profiles");for(File f=d.openNextFile();f&&savedCount<48;f=d.openNextFile()){String n=f.name();if(!f.isDirectory()&&n.endsWith(".ddg")){n.remove(n.length()-4);if(safeName(n.c_str())){strlcpy(savedNames[savedCount],n.c_str(),33);entry(n,String(f.size())+" bytes",savedCount,2000+savedCount);++savedCount;}}f.close();}d.close();}if(!savedCount)text(viewBody,"No saved profiles.\nSave a discovered workspace first.\nUSB export/import is in the web BLE Lab.",4,15,326);}
 lv_obj_update_layout(viewBody);if(scroll)lv_obj_scroll_to_y(viewBody,scroll,LV_ANIM_OFF);drawn=revision;redraw=false;
}
}
void bleLabBeeperPage(){beeperRequested=true;}
bool bleLabOpenDevice(const uint8_t* mac,uint8_t type,const char* name,bool profileTools){
 if(beeps.active||owned||working()||!profile||reconOwnsRadio()||reconStorageBusy())return false;
 bleLabSelect(mac,type,name);devicePageRequested=profileTools?2:1;return true;
}
void bleLabView(void* parent){viewRoot=(lv_obj_t*)parent;viewBody=nullptr;beeperMode=beeperRequested||beeps.active;beeperRequested=false;showAllBle=false;view=beeps.active?BeeperDetails:beeperMode?Nearby:devicePageRequested==2?ProfileGuide:devicePageRequested==1?AdvertisementView:Overview;devicePageRequested=0;redraw=true;drawLab();}
void bleLabViewLoop(){if(!viewRoot)return;uint32_t now=millis();if((redraw||(view!=WriteView&&drawn!=revision))&&now-lastView>500){lastView=now;drawLab();}}
#endif
