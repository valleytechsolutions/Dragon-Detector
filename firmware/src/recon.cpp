// Radio modes and bounded lab sessions. Original MIT adapter; packet builders
// originate in Valleytech HackerPhone. Marauder MIT notice is retained.
#include "recon_internal.h"
#include "ble_schedule.h"
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_radio.h"
#endif
#include "storage_replace.h"
#include "background_radio.h"
#include "portal.h"
#include "csi_monitor.h"
#include "network_tools.h"
#include "missions.h"
#include "recipes.h"
#include "wardrive.h"
#include "wardrive_upload.h"
#include "sd_records.h"
#ifndef BOARD_RADAR_LITE
#include "app.h"
#include "ble_lab.h"
#include "ble_insights.h"
#include "packet_helpers.h"
#include <Preferences.h>
#if !defined(BOARD_WAVESHARE_P4_KNOB) && !defined(BOARD_ESP_MOSAICO)
#include <NimBLEDevice.h>
#endif
#include <esp_wifi.h>
#include <esp_timer.h>
#ifndef BOARD_ESP_MOSAICO
#include <mbedtls/ecp.h>
#endif
#include <atomic>
using namespace dragon;
using namespace dragon::tx;
namespace dragon::toolkit {
analysis::Counters counters;analysis::Probe* probes=nullptr;
analysis::Filter captureFilter=analysis::Filter::All;bool captureSelected=false;uint16_t hopMask=0x7ff,hopDwell=180;
static analysis::Filter recordingFilter=analysis::Filter::All;static bool recordingSelected=false;static uint8_t recordingAp[6]{};
Ap* aps=nullptr;Client* clients=nullptr;Status status;AttackTarget target;
uint16_t seconds=15,rate=10,bleRate=10;
// Legacy USB configuration applies only to USB starts, not device BLE controls.
static uint16_t usbRate=0;
static bleads::Format bleFormat(AttackMode m){
 switch(m){
 case AttackMode::SwiftPair:return bleads::Format::SwiftPair;
 case AttackMode::FastPair:return bleads::Format::FastPair;
 case AttackMode::Samsung:return bleads::Format::Samsung;
 case AttackMode::Flipper:return bleads::Format::Flipper;
 case AttackMode::AppleJuice:return bleads::Format::AppleJuice;
 case AttackMode::SourApple:return bleads::Format::SourApple;
 case AttackMode::BleMix:return bleads::Format::Mixed;
 default:return bleads::Format::Configured;
 }
}
bool bleFixedTiming(AttackMode m){return bleads::fixed(bleFormat(m));}
const char* bleTimingDescription(AttackMode m){return bleads::description(bleFormat(m));}
static ReconMode mode=ReconMode::Radar;static Preferences prefs;static uint32_t modeChanges=0;
static std::atomic<bool> wifiRecording{false};
static bool captureModeOwned=false;static ReconMode capturePreviousMode=ReconMode::Radar;static uint8_t capturePreviousLock=0;
static uint32_t captureSequence=0,toolSequence=0;
uint32_t toolGeneration(){return toolSequence;}
static dragon::ibeacon::Identity beaconIdentity;
static uint32_t captureAt=0;
#if !defined(BOARD_ESP_MOSAICO)
static bool resumeRadio=false,captureEapol=false;
static uint8_t previousLock=0,ownMac[6]{},saeMaterial[96]{},saeClient[6]{},token[128]{};
static uint8_t customAdvertisement[31]{};static size_t customLength=0;

static uint8_t configuredSource[6]{};static bool sourceConfigured=false;
static size_t tokenSize=0;static uint16_t sequence=0;static uint32_t lastTx=0;
static AttackTarget running;static uint16_t runRate=10;
static uint8_t* packet=nullptr;static uint8_t* beacon=nullptr;static size_t beaconLength=0;
static std::atomic<int> crypto{0};
#endif
#ifdef BOARD_XIAO_ROUND
constexpr size_t CaptureCapacity=512*1024;
#elif defined(BOARD_WATCHER) || defined(BOARD_LILYGO_175) || defined(BOARD_AMOLED_175C) || (defined(BOARD_AMOLED_175) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))) || defined(BOARD_STOPWATCH) || defined(BOARD_WAVESHARE_185B) || defined(BOARD_WAVESHARE_P4_KNOB)
constexpr size_t CaptureCapacity=2*1024*1024;
#else
constexpr size_t CaptureCapacity=1024*1024;
#endif
static uint8_t* capture=nullptr;static bool captureDirty=false;
static SdRecords cardCapture;static bool captureOnCard=false;
static File saveFile;static String savePath;static size_t saveOffset=0;static uint32_t saveCrc=0xffffffffu;
static char ssids[32][33]{};static unsigned ssidCount=0;
struct RandomBeacon {char name[33];uint8_t bssid[6];uint16_t sequence;};
static RandomBeacon randomBeacons[30]{};static bool randomBeaconsReady=false;static uint32_t randomBeaconsAt=0;
void say(const char* s){strlcpy(status.message,s,sizeof(status.message));}
static bool busy(){return nodeBusy()||wardriveBusy()||cardCapture.busy()||status.active||status.saving||portalActive()||csiActive()||networkActive()||bleLabOwnsRadio();}
static bool saveList(){auto* fs=bleLabStorage();if(!fs||!bleLabStorageSpace(8192))return false;fs->mkdir("/lists");File f=fs->open("/lists/ssids.part",FILE_WRITE);if(!f)return false;bool ok=true;
 for(unsigned i=0;i<ssidCount&&ok;++i)ok=f.print(ssids[i])==strlen(ssids[i])&&f.write('\n')==1;
 f.flush();f.close();ok=ok&&dragon::replaceFile(*fs,String("/lists/ssids.part"),String("/lists/ssids.txt"));if(!ok)fs->remove("/lists/ssids.part");return ok;
}
static void loadList(){auto* fs=bleLabStorage();if(!fs||!dragon::recoverFile(*fs,String("/lists/ssids.txt")))return;File f=fs->open("/lists/ssids.txt");if(!f)return;if(f.size()>32*33){f.close();say("Saved SSID list is invalid");return;}unsigned len=0;bool ok=true;
 while(f.available()&&ok){int c=f.read();if(c=='\n'){if(!len||ssidCount>=32){ok=false;break;}ssids[ssidCount++][len]=0;len=0;}else if(c<32||c>126||len>=32||ssidCount>=32)ok=false;else ssids[ssidCount][len++]=char(c);}
 f.close();if(!ok||len){ssidCount=0;say("Saved SSID list is invalid");}
}
bool listAdd(const char* name){size_t n=strlen(name);if(busy()||!n||n>32||ssidCount>=32)return false;for(size_t i=0;i<n;++i)if(name[i]<32||name[i]>126)return false;for(unsigned i=0;i<ssidCount;++i)if(!strcmp(ssids[i],name))return true;
 strlcpy(ssids[ssidCount++],name,33);if(saveList())return true;--ssidCount;return false;
}
bool listClear(){if(busy())return false;unsigned old=ssidCount;ssidCount=0;if(saveList())return true;ssidCount=old;return false;}
unsigned listCount(){return ssidCount;}
bool setCaptureFilter(unsigned f,bool selectedOnly){if(f>=unsigned(analysis::Filter::Count)||busy()||status.recording)return false;captureFilter=analysis::Filter(f);captureSelected=selectedOnly;return true;}
bool selectAp(unsigned i){if(busy()||!aps||i>=ApCapacity||!aps[i].used||millis()-aps[i].seen>=30000)return false;auto& a=aps[i];target={};target.hasAp=true;memcpy(target.bssid,a.mac,6);target.channel=a.channel;target.destinationChannel=a.channel==6?1:6;strlcpy(target.ssid,a.name,33);return true;}
bool selectClient(unsigned i){if(busy()||!clients||i>=ClientCapacity||!clients[i].used||millis()-clients[i].seen>=30000||!target.hasAp||memcmp(clients[i].ap,target.bssid,6))return false;memcpy(target.client,clients[i].mac,6);target.hasClient=true;return true;}
static Ap* selected(){if(aps&&target.hasAp)for(unsigned i=0;i<ApCapacity;++i)if(aps[i].used&&!memcmp(aps[i].mac,target.bssid,6))return &aps[i];return nullptr;}
#if !defined(BOARD_ESP_MOSAICO)
static bool cloneMode(AttackMode m){return m==AttackMode::CloneBeacon||m==AttackMode::ApSpam||m==AttackMode::ChannelSwitch||m==AttackMode::Quiet;}
bool available(AttackMode m,char* why,size_t cap){
#if BOARD_RADIO_AP_SURVEY_ONLY
 strlcpy(why,"This radio supports passive Wi-Fi surveys",cap);
 return false;
#endif
 const char* error=nullptr;auto* ap=selected();
 if(radioStandby())error="Leave clock or timer to use radio tools";
 else if(unsigned(m)>=unsigned(AttackMode::Count))error="Unknown tool";
 else if(busy()||crypto==1)error="Stop active tool / wait for cleanup";
 else if(status.recording)error="Stop recording first; keep or save capture";
 else if(!packet||!beacon)error="Packet memory unavailable";
 else if(target.hasAp&&!*target.ssid&&(m==AttackMode::Beacon||m==AttackMode::AssociationSleep))error="Hidden SSID: set a name over USB (tool name)";
 else if(!validAttackTarget(m,target))error="Select required AP / client / channel";
 else if(attackDefinitions[unsigned(m)].needsAp&&(!ap||millis()-ap->seen>=30000||ap->channel!=target.channel))error="AP is stale; survey and reselect it";
 else if(cloneMode(m)&&(!ap||!ap->length))error="Scan a complete beacon first";
 else if(m==AttackMode::SsidList&&!ssidCount)error="Add SSIDs in web radio tools";
 else if(m==AttackMode::CustomBle&&!customLength)error="Set a valid legacy payload in web Radio tools";
 else if(m==AttackMode::ActiveEapol&&captureDirty)error="Save or discard the current capture first";
 else if(seconds<1||seconds>60||rate<1||rate>100)error="Duration 1-60s / rate 1-100 per second";
 if(!error&&attackDefinitions[unsigned(m)].needsAp&&target.hasClient){bool fresh=false;for(unsigned i=0;clients&&i<ClientCapacity;++i)if(clients[i].used&&!memcmp(clients[i].ap,target.bssid,6)&&!memcmp(clients[i].mac,target.client,6)&&millis()-clients[i].seen<30000)fresh=true;if(!fresh)error="Client is stale; survey and reselect it";}
 if(why&&cap)strlcpy(why,error?error:"Ready; transmitted frames do not prove effect",cap);return !error;
}
static int randomBytes(void*,unsigned char* p,size_t n){esp_fill_random(p,n);return 0;}
static void prepareSae(void*){
 mbedtls_ecp_group g;mbedtls_ecp_point q;mbedtls_mpi d;mbedtls_ecp_group_init(&g);mbedtls_ecp_point_init(&q);mbedtls_mpi_init(&d);uint8_t encoded[65];size_t n=0;
 bool ok=mbedtls_ecp_group_load(&g,MBEDTLS_ECP_DP_SECP256R1)==0&&mbedtls_ecp_gen_keypair(&g,&d,&q,randomBytes,nullptr)==0&&mbedtls_mpi_write_binary(&d,saeMaterial,32)==0&&mbedtls_ecp_point_write_binary(&g,&q,MBEDTLS_ECP_PF_UNCOMPRESSED,&n,encoded,65)==0&&n==65;
 if(ok)memcpy(saeMaterial+32,encoded+1,64);mbedtls_mpi_free(&d);mbedtls_ecp_point_free(&q);mbedtls_ecp_group_free(&g);crypto=ok?2:-1;vTaskDelete(nullptr);
}
#else
bool available(AttackMode,char* why,size_t cap){
 if(why&&cap)strlcpy(why,"Only passive radio tools are available",cap);
 return false;
}
static bool passiveUnicastAddress(const uint8_t mac[6]){
 constexpr uint8_t zero[6]{};
 return (mac[0]&1)==0&&memcmp(mac,zero,sizeof(zero))!=0;
}
#endif
static bool captureInit(bool ble,bool eapol){
#ifdef BOARD_ESP_MOSAICO
 if(eapol){say("Select a passive capture");return false;}
#endif
#if BOARD_RADIO_AP_SURVEY_ONLY
 say("Packet capture requires raw frames. This radio reports access points.");
 return false;
#endif
 if(captureDirty){say("Unsaved capture: Save or Discard first");return false;}
 captureOnCard=bleLabStorageOnCard();
 if(!captureOnCard&&!capture)capture=(uint8_t*)ps_malloc(CaptureCapacity);if(!captureOnCard&&!capture){say("Capture memory unavailable");return false;}
 status.bytes=0;status.records=0;
#ifndef BOARD_ESP_MOSAICO
 captureEapol=eapol;
#endif
 recordingFilter=captureFilter;recordingSelected=captureSelected;memcpy(recordingAp,target.bssid,6);status.bleCapture=ble;
 const char* csvHeader="uptime_ms,address,address_type,rssi,advertisement_length,payload_length,payload_hex\n";
 uint8_t pcap[24];pcapHeader(pcap);const void* header=ble?(const void*)csvHeader:pcap;status.bytes=ble?strlen(csvHeader):24;
 if(captureOnCard){if(!cardCapture.begin("/captures",ble?"ble":"wifi",ble?"csv":"pcap",header,status.bytes)){say(cardCapture.message);return false;}}
 else memcpy(capture,header,status.bytes);
 captureAt=millis();status.recording=true;wifiRecording=!ble;captureDirty=!captureOnCard;if(!++captureSequence)++captureSequence;return true;
}
uint32_t captureGeneration(){return captureSequence;}
bool captureStart(bool ble,bool eapol){if(radioStandby()){say("Leave clock or timer to capture");return false;}if(busy()||status.recording||captureDirty){say("Stop and save or discard the current capture first");return false;}
 if(!ble&&captureSelected&&(!target.hasAp||!selected()||millis()-selected()->seen>=30000||selected()->channel!=target.channel)){say("Selected-AP capture requires a fresh selected network");return false;}
 if(!captureInit(ble,eapol))return false;capturePreviousMode=mode;capturePreviousLock=channelLock;captureModeOwned=true;mode=ble?ReconMode::BleCapture:ReconMode::WifiCapture;channelLock=!ble&&captureSelected?target.channel:0;trackedContact=-1;radioApplyMode();say(captureOnCard?"Recording to SD /dragon/captures; Stop to finalize":"Recording to RAM; Stop, then Save");return true;
}
void captureStop(){bool was=status.recording;status.recording=false;wifiRecording=false;if(captureModeOwned){captureModeOwned=false;mode=capturePreviousMode;channelLock=capturePreviousLock;radioApplyMode();}if(was){if(captureOnCard){cardCapture.stop();status.saving=cardCapture.busy();say("Finalizing SD capture; keep card inserted");}else say("Capture stopped; Save to retain it across restart");}}
static bool appendCapture(const uint8_t* data,size_t n){if(captureOnCard){if(!cardCapture.append(data,n))return false;status.bytes=uint32_t(std::min<uint64_t>(UINT32_MAX,uint64_t(status.bytes)+n));++status.records;return true;}if(n>CaptureCapacity-status.bytes){captureStop();say("Capture buffer full; stopped without overwriting");return false;}memcpy(capture+status.bytes,data,n);status.bytes+=n;++status.records;return true;}
#if defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_ESP_MOSAICO)
bool start(AttackMode,bool,uint16_t){say("This companion supports passive discovery");return false;}
void stop(){}
static void tick(uint32_t){}
#else
static bleads::Schedule bleSchedule;
bool start(AttackMode m,bool continuous,uint16_t requestedRate){
 if(requestedRate>100){say("Explicit rate must be 1-100 per second");return false;}
 char why[128];if(!available(m,why,sizeof(why))){if(!status.active&&unsigned(m)<unsigned(AttackMode::Count)){status.attack=m;status.accepted=status.errors=status.responses=status.eapol=0;status.error=0;}say(why);return false;}
 running=target;status.durationSeconds=continuous?0:seconds;runRate=requestedRate?requestedRate:rate;beaconLength=0;randomBeaconsReady=false;if(auto* a=selected()){beaconLength=a->length;memcpy(beacon,a->beacon,beaconLength);}
 if(m==AttackMode::ActiveEapol&&!captureInit(false,true))return false;
 resumeRadio=radioEnabled;previousLock=channelLock;setRadio(false);
 status.active=true;status.stopUnconfirmed=false;status.attack=m;status.accepted=status.errors=status.responses=status.eapol=0;status.error=0;sequence=0;tokenSize=0;
 bool ble=attackDefinitions[unsigned(m)].ble;esp_err_t err=ESP_OK;
 if(!ble){err=esp_wifi_set_mode(WIFI_MODE_STA);if(err==ESP_OK)err=esp_wifi_get_mac(WIFI_IF_STA,ownMac);if(err==ESP_OK)err=esp_wifi_set_channel(running.channel,WIFI_SECOND_CHAN_NONE);if(err==ESP_OK)err=esp_wifi_set_promiscuous(true);}
 else bleSchedule.begin(bleFormat(m),millis(),requestedRate?requestedRate:bleRate);
 if(err!=ESP_OK){stop();status.error=err;say("Radio setup failed");return false;}
 if(m==AttackMode::SaeCommit){esp_fill_random(saeClient,6);saeClient[0]=(saeClient[0]&0xfc)|2;if(sourceConfigured)memcpy(saeClient,configuredSource,6);crypto=1;if(xTaskCreatePinnedToCore(prepareSae,"dd-sae",6144,nullptr,1,nullptr,0)!=pdPASS){crypto=-1;stop();say("SAE worker unavailable");return false;}}
 status.started=millis();lastTx=status.started-1000;if(!++toolSequence)++toolSequence;say(continuous?"Running until stopped / Home restores radar":"Running timed test / Home stops and restores radar");return true;
}
void stop(){
 if(!status.active)return;bool ble=attackDefinitions[unsigned(status.attack)].ble;
 if(ble){bleSchedule.cancel();auto* a=NimBLEDevice::getAdvertising();const bool halted=a->stop();const bool reset=halted&&a->reset();const bool identity=NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC);status.stopUnconfirmed=!halted||!reset||!identity;if(status.stopUnconfirmed){++status.errors;status.error=ESP_FAIL;}}
 else{esp_wifi_set_promiscuous(false);esp_wifi_set_mode(WIFI_MODE_NULL);}
 if(status.attack==AttackMode::ActiveEapol)captureStop();
 status.active=false;channelLock=previousLock;setRadio(resumeRadio);say(status.stopUnconfirmed?"Session cancelled; BLE cleanup unconfirmed; bounded controller window expires":"Stopped / previous radio mode restored");
}
static bool sessionRunning(uint32_t now){
 if(!status.active)return false;
 if(status.durationSeconds&&now-status.started>=uint32_t(status.durationSeconds)*1000){stop();return false;}
 return true;
}
static AttackMode scheduledBleMode(bleads::Format format){
 switch(format){
 case bleads::Format::SwiftPair:return AttackMode::SwiftPair;
 case bleads::Format::FastPair:return AttackMode::FastPair;
 case bleads::Format::Samsung:return AttackMode::Samsung;
 case bleads::Format::Flipper:return AttackMode::Flipper;
 case bleads::Format::AppleJuice:return AttackMode::AppleJuice;
 case bleads::Format::SourApple:return AttackMode::SourApple;
 default:return status.attack;
 }
}
static bool prepareBle(const bleads::Step& step){
 auto* a=NimBLEDevice::getAdvertising();if(!a->stop())return false;
 if(!step.rebuild)return true;
 if(!a->reset()||!a->setConnectableMode(BLE_GAP_CONN_MODE_NON))return false;
 a->setAdvertisingInterval(step.intervalUnits);a->enableScanResponse(false);
 uint8_t entropy[96];esp_fill_random(entropy,sizeof(entropy));auto m=scheduledBleMode(step.format);
 const size_t n=m==AttackMode::IBeacon?dragon::ibeacon::encode(packet,1200,beaconIdentity):
   m==AttackMode::CustomBle?copyBleAdvertisement(packet,1200,customAdvertisement,customLength):buildBleAttack(packet,1200,m,entropy);
 if(!n)return false;bool identity=false;
 if(bleRotatesAddress(m)){uint8_t address[6];memcpy(address,entropy+64,6);address[0]|=0xc0;identity=NimBLEDevice::setOwnAddr(NimBLEAddress(address,BLE_ADDR_RANDOM))&&NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_RANDOM);}
 else identity=NimBLEDevice::setOwnAddrType(BLE_OWN_ADDR_PUBLIC);
 NimBLEAdvertisementData data;return identity&&data.addData(packet,n)&&a->setAdvertisementData(data);
}
static void tickBle(uint32_t now){
 const auto session=status.attack;
 // Prepare plus an immediate zero-setup Start is bounded work. Every dwell
 // yields to input; missed deadlines never create a catch-up advertising burst.
 for(unsigned pass=0;pass<2;++pass){
  const auto step=bleSchedule.poll(pass?millis():now);
  if(!status.active||status.attack!=session||!bleSchedule.accepts(step))return;
  bool ok=true;auto* a=NimBLEDevice::getAdvertising();
  if(step.action==bleads::Action::Prepare)ok=prepareBle(step);
  else if(step.action==bleads::Action::Start){
   if(!status.active||status.attack!=session||!bleSchedule.accepts(step))return;
   ok=a->start(step.durationMs);if(ok)++status.accepted;
  }else if(step.action==bleads::Action::Stop)ok=a->stop();
  if(!ok){++status.errors;status.error=ESP_FAIL;stop();if(!status.stopUnconfirmed)say("BLE controller operation rejected; session cancelled and radio restored");return;}
  bleSchedule.completed(step,millis());
  if(step.action!=bleads::Action::Prepare)return;
 }
}
static void tick(uint32_t now){
 if(!sessionRunning(now))return;
 auto m=status.attack;bool ble=attackDefinitions[unsigned(m)].ble;
 if(ble){tickBle(now);return;}
 uint32_t interval=1000/runRate;if(now-lastTx<interval)return;lastTx=now;
 uint8_t entropy[96],source[6];esp_fill_random(entropy,sizeof(entropy));memcpy(source,ownMac,6);
 if(m==AttackMode::RandomBeacons||m==AttackMode::Probe||m==AttackMode::Authentication||m==AttackMode::ApSpam){memcpy(source,entropy+48,6);source[0]=(source[0]&0xfc)|2;}
 RandomBeacon* random=nullptr;
 if(m==AttackMode::RandomBeacons){
   if(!randomBeaconsReady||now-randomBeaconsAt>=10000){
     for(auto& identity:randomBeacons){uint8_t seed[8];esp_fill_random(seed,sizeof(seed));snprintf(identity.name,sizeof(identity.name),"DD-%02X%02X%02X%02X",seed[0],seed[1],seed[2],seed[3]);memcpy(identity.bssid,seed+2,6);identity.bssid[0]=(identity.bssid[0]&0xfc)|2;identity.sequence=esp_random()&4095;}
     randomBeaconsAt=now;randomBeaconsReady=true;
   }
   random=&randomBeacons[sequence%30];strlcpy(running.ssid,random->name,sizeof(running.ssid));memcpy(source,random->bssid,6);
 }
 if(sourceConfigured)memcpy(source,configuredSource,6);
 if(m==AttackMode::SaeCommit){if(crypto==1)return;if(crypto!=2){stop();say("SAE key generation failed");return;}memcpy(entropy,saeMaterial,96);memcpy(source,saeClient,6);}
 if(m==AttackMode::SsidList)strlcpy(running.ssid,ssids[sequence%ssidCount],33);
 size_t n=m==AttackMode::IBeacon?dragon::ibeacon::encode(packet,1200,beaconIdentity):m==AttackMode::CustomBle?copyBleAdvertisement(packet,1200,customAdvertisement,customLength):cloneMode(m)?cloneBeacon(packet,1200,beacon,beaconLength,sequence++,m==AttackMode::ChannelSwitch?37:m==AttackMode::Quiet?40:0,running.destinationChannel):ble?buildBleAttack(packet,1200,m,entropy):buildWifiAttack(packet,1200,random?AttackMode::Beacon:m,running,source,random?random->sequence:sequence,entropy);
 if(random)++sequence;else if(!cloneMode(m)&&!ble&&m!=AttackMode::IBeacon&&m!=AttackMode::CustomBle)++sequence;
 if(n&&m==AttackMode::ApSpam){memcpy(packet+10,source,6);memcpy(packet+16,source,6);}
 if(n==128&&m==AttackMode::SaeCommit&&tokenSize){memmove(packet+32+tokenSize,packet+32,96);memcpy(packet+32,token,tokenSize);n+=tokenSize;}
 int result=ESP_ERR_INVALID_ARG;
 if(n){if(packet[0]==0x80){uint64_t stamp=esp_timer_get_time();for(unsigned i=0;i<8;++i)packet[24+i]=stamp>>(8*i);}
   for(unsigned attempt=0;attempt<3;++attempt){result=esp_wifi_80211_tx(WIFI_IF_STA,packet,n,false);if(result!=ESP_ERR_NO_MEM)break;delay(2);}
 }
 if(result==ESP_OK){++status.accepted;if(random)random->sequence=(random->sequence+1)&4095;}else{++status.errors;status.error=result;if(result==ESP_ERR_NO_MEM){say("Radio TX queue busy / retrying next interval");return;}stop();snprintf(status.message,sizeof(status.message),"Driver rejected frame (%d); stopped",result);}
}
#endif
static bool safeFile(const char* p){size_t n=strlen(p);if(n<6||n>=48||strstr(p,".."))return false;for(size_t i=0;i<n;++i)if(!isalnum(uint8_t(p[i]))&&p[i]!='-'&&p[i]!='.'&&p[i]!='_')return false;return true;}
static bool serialWrite(const char* p,size_t n){RadioTransfer transfer;uint32_t at=millis();while(n){size_t k=std::min<size_t>(128,std::min(n,size_t(Serial.availableForWrite())));if(k){k=Serial.write((const uint8_t*)p,k);p+=k;n-=k;at=millis();}else if(millis()-at>5000)return false;radioTransferTick();delay(1);}return true;}
static String capturePath(const char* name){return String(!strncmp(name,"wigle-",6)?"/wardrive/":"/captures/")+name;}
unsigned fileList(char names[][48],size_t* sizes,unsigned max){auto* fs=bleLabStorage();if(!fs||status.saving||status.recording||wardriveBusy())return 0;unsigned n=0;
 for(const char* folder:{"/wardrive","/captures"}){File dir=fs->open(folder);for(File f=dir.openNextFile();f&&n<max;f=dir.openNextFile()){String name=f.name();name=name.substring(name.lastIndexOf('/')+1);if(!f.isDirectory()&&(name.endsWith(".pcap")||name.endsWith(".csv"))){strlcpy(names[n],name.c_str(),48);sizes[n++]=f.size();}f.close();}dir.close();}return n;
}
bool fileRemove(const char* name){auto* fs=bleLabStorage();return !busy()&&safeFile(name)&&fs&&fs->remove(capturePath(name));}
bool fileExport(const char* name){auto* fs=bleLabStorage();if(busy()||status.recording||!fs||!safeFile(name))return false;File f=fs->open(capturePath(name));if(!f||f.size()>(bleLabStorageOnCard()?32*1024*1024:CaptureCapacity)){f.close();return false;}
 RadioTransfer transfer;Serial.printf("RECON_FILE %u\n",unsigned(f.size()));uint8_t data[128];size_t offset=0;uint32_t crc=0xffffffffu;bool ok=true;
 while(f.available()){size_t n=f.read(data,sizeof(data));if(!n){ok=false;break;}char line[300];int k=snprintf(line,sizeof(line),"RECON_DATA %u ",unsigned(offset));for(size_t i=0;i<n;++i){snprintf(line+k,3,"%02x",data[i]);k+=2;}line[k++]='\n';if(!serialWrite(line,k)){ok=false;break;}crc=dragon::crc32(data,n,crc);offset+=n;}f.close();Serial.printf("RECON_END %u %08lx\n",unsigned(offset),crc^0xffffffffu);return ok;}
bool captureSave(){
 if(captureOnCard&&!cardCapture.busy()&&!cardCapture.failed()&&status.records){say("Capture already saved on SD /dragon/captures");return true;}
 if(busy()||status.recording||!captureDirty||!capture||!status.records){say("Stop a nonempty capture before saving");return false;}
 auto* fs=bleLabStorage();if(!fs){say("Recon storage unavailable; check SD or BLE Lab");return false;}
 // FS capacity is checked by the storage adapter; no format or overwrite.
 if(!bleLabStorageSpace(status.bytes+65536)){say("Recon storage full; download and remove old captures");return false;}
 File dir=fs->open("/captures");unsigned saved=0;for(File f=dir.openNextFile();f;f=dir.openNextFile()){String name=f.name();if(!f.isDirectory()&&(name.endsWith(".pcap")||name.endsWith(".csv")))++saved;f.close();}dir.close();
 if(saved>=32){say("32 capture slots full; download and delete old files");return false;}
 fs->mkdir("/captures");char name[48];snprintf(name,sizeof(name),"/captures/%s-%08lx.%s",status.bleCapture?"ble":"wifi",esp_random(),status.bleCapture?"csv":"pcap");savePath=name;
 if(fs->exists(savePath)||fs->exists(savePath+".part")){say("Name collision; retry Save");return false;}saveFile=fs->open(savePath+".part",FILE_WRITE);if(!saveFile){say("Cannot create capture file");return false;}
 status.saving=true;saveOffset=0;saveCrc=0xffffffffu;say("Saving capture...");return true;
}
static void saveTick(){
 if(captureOnCard){cardCapture.loop();
  if(status.recording&&!cardCapture.active()){captureStop();say(cardCapture.message);}
  if(status.saving&&!cardCapture.busy()){status.saving=false;snprintf(status.message,sizeof(status.message),"%s / dropped %lu",cardCapture.message,cardCapture.dropped);}
  return;
 }
 if(!status.saving)return;size_t n=std::min<size_t>(4096,status.bytes-saveOffset);bool ok=saveFile.write(capture+saveOffset,n)==n;if(ok){saveCrc=dragon::crc32(capture+saveOffset,n,saveCrc);saveOffset+=n;}
 if(!ok||saveOffset==status.bytes){saveFile.flush();saveFile.close();auto* fs=bleLabStorage();ok=ok&&fs&&fs->rename(savePath+".part",savePath);if(ok){captureDirty=false;snprintf(status.message,sizeof(status.message),"Saved %s / CRC %08lx",savePath.c_str()+10,saveCrc^0xffffffffu);}else{if(fs)fs->remove(savePath+".part");say("Save failed; capture remains in RAM");}status.saving=false;}
}
}
using namespace dragon::toolkit;
size_t reconCaptureCapacity(){return CaptureCapacity;}
ReconMode reconMode(){return mode;}
uint8_t reconRadio(){return reconModes[unsigned(mode)].radio;}
bool reconAll(){return reconModes[unsigned(mode)].all;}
bool reconAccepts(Family family,bool ble){return modeAccepts(mode,family,ble);}
bool reconStorageBusy(){return status.saving||cardCapture.busy();}
bool reconOwnsRadio(){return nodeBusy()||wardriveBusy()||wardriveUploadBusy()||status.active||portalActive()||csiActive()||networkActive();}
bool reconRecording(){return wifiRecording.load();}
static bool modeAvailable(unsigned value){
#if defined(BOARD_ESP_MOSAICO)
  return validMode(value)&&value!=unsigned(ReconMode::BleActive);
#elif BOARD_RADIO_AP_SURVEY_ONLY
  return p4RadarProfileSupported(value);
#else
  return validMode(value);
#endif
}
// A capture owns its mode until it stops. Choosing that same mode again keeps
// the capture, its AP channel lock and the saved mode unchanged.
bool reconSetMode(ReconMode next){if(!modeAvailable(unsigned(next))||busy())return false;if(status.recording){if(next==mode)return true;captureStop();}mode=next;prefs.putUChar("mode",unsigned(mode));++modeChanges;trackedContact=-1;channelLock=0;radioApplyMode();return true;}
uint32_t reconModeChanges(){return modeChanges;}
void reconStop(){wardriveStop();networkStop();csiStop();portalStop();stop();captureStop();}
uint16_t reconHopDwell(){return hopDwell;}
uint8_t reconNextChannel(uint8_t current){return analysis::nextChannel(current,hopMask);}
bool reconSetIBeacon(const dragon::ibeacon::Identity& value){if(busy()||status.recording)return false;beaconIdentity=value;return true;}
const dragon::ibeacon::Identity& reconIBeacon(){return beaconIdentity;}
void reconBegin(){networkBegin();prefs.begin("dd-recon",false);loadList();unsigned m=prefs.getUChar("mode",0);mode=modeAvailable(m)?ReconMode(m):ReconMode::Radar;probes=(analysis::Probe*)ps_calloc(96,sizeof(analysis::Probe));aps=(Ap*)ps_calloc(ApCapacity,sizeof(Ap));clients=(dragon::toolkit::Client*)ps_calloc(ClientCapacity,sizeof(dragon::toolkit::Client));
#ifndef BOARD_ESP_MOSAICO
 packet=(uint8_t*)ps_malloc(1200);beacon=(uint8_t*)ps_malloc(1024);
#endif
 radioApplyMode();}
void reconLoop(){recipeLoop();missionLoop();networkLoop();csiLoop();portalLoop();tick(millis());saveTick();if(status.recording&&!captureOnCard&&millis()-captureAt>=15*60*1000){captureStop();say("15-minute capture limit; Save to retain");}}
void reconWifi(const uint8_t* p,size_t n,size_t original,uint64_t us,int rssi,uint8_t channel){
 // A capture save or SD finalization pauses the analysis below, not a running session's log.
 auto frame=dragon::parseWifi(p,n);missionWifi(frame,p,n,rssi,channel);if(status.saving)return;
#ifndef BOARD_ESP_MOSAICO
 bool eapol=frame.valid&&frame.eapol;
#endif
 if(!status.active){counters.observe(p,n,frame);analysis::observeProbe(probes,96,frame,rssi,channel,millis());}
#if !defined(BOARD_ESP_MOSAICO)
 if(status.active&&targetsFrame(p,n,running.bssid)){if(eapol)++status.eapol;if(n>=30&&p[0]==0xb0&&!(p[1]&0x40)){++status.responses;if(status.attack==AttackMode::SaeCommit){size_t t=saeChallenge(p,n,running.bssid,saeClient,token,sizeof(token));if(t)tokenSize=t;}}}
 if(status.recording&&!status.bleCapture&&(captureEapol?(eapol&&targetsFrame(p,n,running.bssid)):(analysis::accepts(recordingFilter,frame)&&(!recordingSelected||targetsFrame(p,n,recordingAp))))){uint8_t record[1053];size_t z=pcapRecord(record,sizeof(record),p,n,original,us,rssi,channel);if(z)appendCapture(record,z);}
#else
 const bool match = analysis::accepts(recordingFilter, frame) &&
   (!recordingSelected || targetsFrame(p,n,recordingAp));
 if(status.recording&&!status.bleCapture&&match){uint8_t record[1053];size_t z=pcapRecord(record,sizeof(record),p,n,original,us,rssi,channel);if(z)appendCapture(record,z);}
#endif
 if(status.active||!aps||!clients)return;uint32_t now=millis();
#ifdef BOARD_ESP_MOSAICO
 if(frame.valid&&frame.beacon&&beaconValid(p,n)&&n==original&&passiveUnicastAddress(p+10)){
#else
 if(frame.valid&&frame.beacon&&beaconValid(p,n)&&n==original&&unicastAddress(p+10)){
#endif
  unsigned slot=0;uint32_t oldest=0;for(unsigned i=0;i<ApCapacity;++i){if(!aps[i].used||!memcmp(aps[i].mac,p+10,6)){slot=i;break;}if(now-aps[i].seen>=oldest){oldest=now-aps[i].seen;slot=i;}}
  auto& a=aps[slot];if(!a.used||memcmp(a.mac,p+10,6))a={};a.used=true;memcpy(a.mac,p+10,6);a.channel=beaconChannel(p,n,channel);a.security=frame.security;a.rssi=rssi;a.seen=now;++a.packets;strlcpy(a.name,frame.name,33);a.length=n;memcpy(a.beacon,p,n);
 }
 uint8_t ap[6],client[6];if(stationPair(p,n,ap,client)){unsigned slot=0;uint32_t oldest=0;for(unsigned i=0;i<ClientCapacity;++i){if(!clients[i].used||(!memcmp(clients[i].mac,client,6)&&!memcmp(clients[i].ap,ap,6))){slot=i;break;}if(now-clients[i].seen>=oldest){oldest=now-clients[i].seen;slot=i;}}
 auto& c=clients[slot];if(!c.used||memcmp(c.mac,client,6)||memcmp(c.ap,ap,6))c={};c.used=true;memcpy(c.mac,client,6);memcpy(c.ap,ap,6);c.rssi=rssi;c.seen=now;++c.packets;}
}
void reconBle(const uint8_t* mac,uint8_t type,int rssi,const uint8_t* p,size_t n,size_t boundary,uint32_t at){missionBle(mac,type,rssi,p,n);if(!status.recording||!status.bleCapture||n>1024||boundary>n)return;char line[2200],address[18];macText(mac,address);int used=snprintf(line,sizeof(line),"%lu,%s,%u,%d,%u,%u,",at,address,type,rssi,unsigned(boundary),unsigned(n));for(size_t i=0;i<n;++i){snprintf(line+used,3,"%02x",p[i]);used+=2;}line[used++]='\n';appendCapture((const uint8_t*)line,used);}
static const char* statusBleTiming(){
#ifdef BOARD_ESP_MOSAICO
 return "none";
#else
 return attackDefinitions[unsigned(status.attack)].ble?(bleFixedTiming(status.attack)?"mode":"configured"):"none";
#endif
}
static bool number(const String& s,unsigned& n){if(!s.length())return false;n=0;for(unsigned i=0;i<s.length();++i){if(!isDigit(s[i])||n>100000)return false;n=n*10+s[i]-'0';}return true;}
bool reconCommand(const String& c){
 if(recipeCommand(c)||missionCommand(c)||networkCommand(c)||portalCommand(c)||csiCommand(c))return true;
 if(!c.startsWith("mode ")&&!c.startsWith("tool ")&&!c.startsWith("recon "))return false;unsigned n=0;
 if(c=="mode list"){for(unsigned i=0;i<unsigned(ReconMode::Count);++i)if(modeAvailable(i))Serial.printf("MODE %u %s / %s\n",i,reconModes[i].name,reconModes[i].detail);Serial.println("RECON_OK");}
 else if(c=="mode status"||c=="tool status")Serial.printf("MODE_STATUS mode=%u radio=%u active=%u tool=%u accepted=%lu errors=%lu error=%d responses=%lu eapol=%lu recording=%u records=%lu bytes=%u capture_capacity=%u unsaved=%u saving=%u ssids=%u wifi_rate=%u ble_rate=%u usb_ble_rate=%u ble_timing=%s stop_unconfirmed=%u message=%s\n",unsigned(mode),reconRadio(),status.active,unsigned(status.attack),status.accepted,status.errors,status.error,status.responses,status.eapol,status.recording,status.records,unsigned(status.bytes),unsigned(CaptureCapacity),captureDirty,status.saving,ssidCount,rate,bleRate,usbRate,statusBleTiming(),status.stopUnconfirmed,status.message);
 else if(c.startsWith("mode set ")&&number(c.substring(9),n)&&validMode(n))Serial.println(reconSetMode(ReconMode(n))?"RECON_OK":"RECON_ERROR busy");
 else if(c=="recon stats"){Serial.printf("RECON_STATS frames=%lu beacons=%lu probes=%lu disconnect=%lu eapol=%lu pwnagotchi=%lu detections=%lu protected=%lu retries=%lu m1=%lu m2=%lu m3=%lu m4=%lu other_eapol=%lu pmkid=%lu sae=%lu\n",counters.frames,counters.beacons,counters.probes,counters.disconnect,counters.eapol,counters.peers,counters.detections,counters.protectedFrames,counters.retries,counters.keyMessages[1],counters.keyMessages[2],counters.keyMessages[3],counters.keyMessages[4],counters.keyMessages[0],counters.pmkid,counters.sae);Serial.println("RECON_OK");}
 else if(c=="recon stats clear"&&!busy()&&!status.recording){counters={};if(probes)memset(probes,0,96*sizeof(*probes));Serial.println("RECON_OK");}
 else if(c=="recon probes"){for(unsigned i=0;probes&&i<96;++i){auto& p=probes[i];if(!p.used)continue;char mac[18];macText(p.mac,mac);char line[200];int k=snprintf(line,sizeof(line),"RECON_PROBE %s ch=%u rssi=%d age=%lu count=%lu ssid_hex=",mac,p.channel,p.rssi,(millis()-p.seen)/1000,p.count);for(unsigned j=0;j<p.length;++j)k+=snprintf(line+k,sizeof(line)-k,"%02x",p.ssid[j]);line[k++]='\n';serialWrite(line,k);}Serial.println("RECON_OK");}
 else if(c=="recon filter"){Serial.printf("RECON_FILTER kind=%u selected=%u mask=%u dwell=%u\n",unsigned(captureFilter),captureSelected,hopMask,hopDwell);Serial.println("RECON_OK");}
 else if(c.startsWith("recon filter ")){unsigned kind,selected;char tail;bool ok=sscanf(c.c_str(),"recon filter %u %u %c",&kind,&selected,&tail)==2&&selected<2&&setCaptureFilter(kind,selected);Serial.println(ok?"RECON_OK":"RECON_ERROR filter or busy");}
 else if(c.startsWith("recon hop ")&&!busy()&&!status.recording){unsigned mask,dwell;char tail;bool ok=sscanf(c.c_str(),"recon hop %u %u %c",&mask,&dwell,&tail)==2&&mask&&mask<=0x7ff&&dwell>=80&&dwell<=2000;if(ok){hopMask=mask;hopDwell=dwell;channelLock=0;}Serial.println(ok?"RECON_OK":"RECON_ERROR hop mask/dwell");}
#if !defined(BOARD_ESP_MOSAICO)
 else if(c=="tool list"){for(unsigned i=0;i<unsigned(AttackMode::Count);++i){auto& d=attackDefinitions[i];Serial.printf("TOOL %u ble=%u ap=%u client=%u %s\n",i,d.ble,d.needsAp,d.needsClient,d.name);}Serial.println("RECON_OK");}
 else if(c=="tool ibeacon"){char uuid[37];dragon::ibeacon::uuidText(beaconIdentity,uuid);Serial.printf("RECON_IBEACON uuid=%s major=%u minor=%u power=%d\nRECON_OK\n",uuid,beaconIdentity.major,beaconIdentity.minor,beaconIdentity.power);}
 else if(c.startsWith("tool ibeacon ")){char uuid[37],extra;unsigned major,minor;int power;dragon::ibeacon::Identity value;bool ok=sscanf(c.c_str(),"tool ibeacon %36s %u %u %d %c",uuid,&major,&minor,&power,&extra)==4&&major<=65535&&minor<=65535&&power>=-128&&power<=127&&dragon::ibeacon::parseUuid(uuid,value.uuid);if(ok){value.major=major;value.minor=minor;value.power=power;ok=reconSetIBeacon(value);}Serial.println(ok?"RECON_OK iBeacon configured in RAM; start Spoof iBeacon to transmit":"RECON_ERROR UUID / major / minor / power or radio busy");}
 else if(c.startsWith("tool payload ")&&!busy()){uint8_t data[31],validated[31];size_t count=0;bool ok=lab::decodeHex(c.substring(13).c_str(),data,sizeof(data),count)&&copyBleAdvertisement(validated,sizeof(validated),data,count);if(ok){memcpy(customAdvertisement,validated,count);customLength=count;}Serial.println(ok?"RECON_OK custom advertisement stored in RAM; select BLE custom advertisement to transmit":"RECON_ERROR complete 1-31 byte AD payload required");}
 else if(c=="tool payload"){Serial.print("RECON_PAYLOAD ");for(size_t i=0;i<customLength;++i)Serial.printf("%02x",customAdvertisement[i]);Serial.println();Serial.println("RECON_OK");}
#endif
 else if(c=="tool aps"){for(unsigned i=0;aps&&i<ApCapacity;++i)if(aps[i].used){char mac[18];macText(aps[i].mac,mac);Serial.printf("TOOL_AP %u %s ch=%u rssi=%d age=%lu security=%u name=%s\n",i,mac,aps[i].channel,aps[i].rssi,(millis()-aps[i].seen)/1000,aps[i].security,aps[i].name);}Serial.println("RECON_OK");}
 else if(c=="tool clients"){for(unsigned i=0;clients&&i<ClientCapacity;++i)if(clients[i].used&&target.hasAp&&!memcmp(clients[i].ap,target.bssid,6)){char mac[18];macText(clients[i].mac,mac);Serial.printf("TOOL_CLIENT %u %s rssi=%d age=%lu\n",i,mac,clients[i].rssi,(millis()-clients[i].seen)/1000);}Serial.println("RECON_OK");}
#if !defined(BOARD_ESP_MOSAICO)
 else if(c=="tool source"){char mac[18];macText(configuredSource,mac);Serial.printf("RECON_SOURCE %s\nRECON_OK\n",sourceConfigured?mac:"default");}
 else if(c=="tool source default"&&!busy()){sourceConfigured=false;Serial.println("RECON_OK");}
 else if(c.startsWith("tool source ")&&!busy()){uint8_t mac[6];bool ok=parseMac(c.substring(12).c_str(),mac);if(ok){memcpy(configuredSource,mac,6);sourceConfigured=true;}Serial.println(ok?"RECON_OK source selected for generated frames; reset on restart":"RECON_ERROR unicast source MAC required");}
 else if(c=="tool target"){char ap[18],client[18];macText(target.bssid,ap);macText(target.client,client);Serial.printf("RECON_TARGET ap=%s client=%s channel=%u destination=%u name=%s\n",target.hasAp?ap:"none",target.hasClient?client:"AP-scope",target.channel,target.destinationChannel,target.ssid);Serial.println("RECON_OK");}
 else if(c.startsWith("tool ap ")){char address[18],extra;unsigned ch;uint8_t mac[6];bool ok=false;if(sscanf(c.c_str(),"tool ap %17s %u %c",address,&ch,&extra)==2&&parseMac(address,mac))for(unsigned i=0;aps&&i<ApCapacity;++i)if(aps[i].used&&aps[i].channel==ch&&!memcmp(aps[i].mac,mac,6)){ok=selectAp(i);break;}Serial.println(ok?"RECON_OK":"RECON_ERROR AP not fresh / channel changed");}
 else if(c.startsWith("tool client ")&&c!="tool client clear"){uint8_t mac[6];bool ok=false;if(parseMac(c.substring(12).c_str(),mac))for(unsigned i=0;clients&&i<ClientCapacity;++i)if(clients[i].used&&!memcmp(clients[i].ap,target.bssid,6)&&!memcmp(clients[i].mac,mac,6)){ok=selectClient(i);break;}Serial.println(ok?"RECON_OK":"RECON_ERROR client not fresh / wrong AP");}
 else if(c=="tool client clear"&&!busy()){target.hasClient=false;memset(target.client,0,6);Serial.println("RECON_OK");}
 else if(c.startsWith("tool seconds ")&&number(c.substring(13),n)&&n>=1&&n<=60&&!busy()){seconds=n;Serial.println("RECON_OK");}
 else if(c.startsWith("tool rate ")&&number(c.substring(10),n)&&n>=1&&n<=100&&!busy()){rate=n;usbRate=n;Serial.println("RECON_OK");}
 else if(c.startsWith("tool ble-rate ")&&number(c.substring(14),n)&&n>=1&&n<=10&&!busy()){bleRate=n;usbRate=0;Serial.println("RECON_OK DD-only BLE refresh rate; shared formats use mode timing");}
 else if(c.startsWith("tool channel ")&&number(c.substring(13),n)&&n>=1&&n<=11&&!busy()&&!target.hasAp){target.channel=n;Serial.println("RECON_OK");}
 else if(c=="tool target clear"&&!busy()){target={};Serial.println("RECON_OK");}
 else if(c.startsWith("tool destination ")&&number(c.substring(17),n)&&n>=1&&n<=11&&!busy()){target.destinationChannel=n;Serial.println("RECON_OK");}
 else if(c.startsWith("tool name ")&&!busy()&&c.length()>10&&c.length()<=42){strlcpy(target.ssid,c.substring(10).c_str(),33);Serial.println("RECON_OK");}
 else if(c.startsWith("tool ssid add "))Serial.println(listAdd(c.substring(14).c_str())?"RECON_OK":"RECON_ERROR playlist / invalid name");
 else if(c=="tool ssid clear")Serial.println(listClear()?"RECON_OK":"RECON_ERROR storage or busy");
 else if(c=="tool ssid list"){for(unsigned i=0;i<ssidCount;++i)Serial.printf("RECON_SSID %u %s\n",i,ssids[i]);Serial.println("RECON_OK");}
 else if(c.startsWith("tool start ")&&number(c.substring(11),n)&&n<unsigned(AttackMode::Count)){bool ok=start(AttackMode(n),false,attackDefinitions[n].ble?usbRate:0);Serial.printf("RECON_%s %s\n",ok?"OK":"ERROR",status.message);}
#endif
 else if(c=="tool stop"){recipeStop();reconStop();Serial.println("RECON_OK");}
 else if(c=="recon capture wifi"||c=="recon capture ble")Serial.println(captureStart(c.endsWith("ble"))?"RECON_OK":"RECON_ERROR capture busy / unsaved");
 else if(c=="recon capture stop"){captureStop();Serial.println("RECON_OK");}
 else if(c=="recon capture discard"&&!busy()&&!status.recording){captureDirty=false;status.bytes=status.records=0;Serial.println("RECON_OK");}
 else if(c=="recon capture save")Serial.println(captureSave()?"RECON_OK saving":"RECON_ERROR cannot save");
 else if(c=="recon files"){char names[32][48];size_t sizes[32];unsigned count=fileList(names,sizes,32);for(unsigned i=0;i<count;++i)Serial.printf("RECON_SAVED %s %u\n",names[i],unsigned(sizes[i]));Serial.println("RECON_OK");}
 else if(c.startsWith("recon get ")){if(!fileExport(c.substring(10).c_str()))Serial.println("RECON_ERROR cannot export");}
 else if(c.startsWith("recon remove "))Serial.println(fileRemove(c.substring(13).c_str())?"RECON_OK":"RECON_ERROR cannot remove");
 else Serial.println("RECON_ERROR invalid command or busy");return true;
}
#endif

