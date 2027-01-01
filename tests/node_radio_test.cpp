// Exercise the node radio adapter (firmware/src/node_radio.inc) of the boards whose
// BLE runs on the main chip, every board but the P4 Knob, with a simulated radio:
// a node scans BLE passively, and leaving it, or failing to start, hands the radar
// back the scanner its recon mode asks for. tools/test_node_radio.py builds it, also
// as the ESP-Mosaico (BOARD_ESP_MOSAICO), whose Bluetooth may not be up.
#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <set>
#include "node_link.h"
#include "recon_modes.h"
#define ESP_IDF_VERSION 50500
#define ESP_IDF_VERSION_VAL(a,b,c) ((a)*10000+(b)*100+(c))
enum {ESP_OK=0,ESP_FAIL=-1,ESP_ERR_INVALID_STATE=-2,pdTRUE=1,MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2,MALLOC_CAP_INTERNAL=4,ESP_NOW_MAX_DATA_LEN=250,ESP_NOW_KEY_LEN=16,WIFI_IF_STA=0,ESP_MAC_WIFI_STA=0,WIFI_EVENT=1,WIFI_EVENT_SCAN_DONE=2,WIFI_SECOND_CHAN_NONE=0,WIFI_SCAN_TYPE_ACTIVE=0,WIFI_SCAN_TYPE_PASSIVE=1};
using esp_err_t=int;using esp_event_base_t=int;using esp_event_handler_instance_t=void*;
enum wifi_mode_t {WIFI_MODE_NULL,WIFI_MODE_STA};
enum wifi_ps_type_t {WIFI_PS_NONE,WIFI_PS_MIN_MODEM};
enum wifi_auth_mode_t {WIFI_AUTH_OPEN,WIFI_AUTH_WEP,WIFI_AUTH_WPA_PSK,WIFI_AUTH_WPA2_PSK,WIFI_AUTH_WPA_WPA2_PSK,WIFI_AUTH_WPA2_ENTERPRISE,WIFI_AUTH_WPA3_PSK,WIFI_AUTH_WPA2_WPA3_PSK,WIFI_AUTH_WAPI_PSK};
enum esp_now_send_status_t {ESP_NOW_SEND_SUCCESS,ESP_NOW_SEND_FAIL};
struct esp_now_send_info_t{};
struct rx_control {int rssi;};
struct esp_now_recv_info_t {const uint8_t* src_addr;rx_control* rx_ctrl;};
struct esp_now_peer_info_t {uint8_t peer_addr[6]{},lmk[16]{};uint8_t channel{};int ifidx{};bool encrypt{};};
struct wifi_event_sta_scan_done_t {int status;};
struct wifi_scan_config_t {uint8_t channel;bool show_hidden;int scan_type;struct {struct {unsigned min,max;} active;unsigned passive;} scan_time;};
struct wifi_ap_record_t {uint8_t bssid[6],ssid[33],primary;wifi_auth_mode_t authmode;int rssi;};
struct StaticQueue_t{};using QueueHandle_t=void*;
struct SerialStub {template<class... T>void printf(const char*,T...){}void write(const uint8_t*,size_t){}} Serial;
namespace sim {
enum Failure {None,Init,Peer};
Failure failure=None;bool espnow=false,handler=false,activeScan=false,bleScanning=false;
uint32_t now=1000;unsigned sends=0,configures=0;std::set<void*> allocations;
int result(Failure at){return failure==at?ESP_FAIL:ESP_OK;}
}
uint32_t millis(){return sim::now;}
uint32_t esp_random(){return 1234;}
void* heap_caps_malloc(size_t n,unsigned){auto* p=malloc(n);if(p)sim::allocations.insert(p);return p;}
void* heap_caps_calloc(size_t n,size_t s,unsigned caps){auto* p=heap_caps_malloc(n*s,caps);if(p)memset(p,0,n*s);return p;}
void heap_caps_free(void* p){if(p){assert(sim::allocations.erase(p)==1);free(p);}}
QueueHandle_t xQueueCreateStatic(unsigned,unsigned,uint8_t*,StaticQueue_t* q){return q;}
int xQueueSend(QueueHandle_t,const void*,unsigned){return pdTRUE;}
int xQueueReceive(QueueHandle_t,void*,unsigned){return 0;}
void xQueueReset(QueueHandle_t){}
// radio.cpp: the radar's state, its shared BLE scanner and the saved recon mode.
bool radioEnabled=true,blePhase=false,wardriveTransition=false,activeBle=false;
std::atomic<bool> wardriveScanning{false};
int trackedContact=7;uint8_t channelLock=11,wifiChannel=1;
uint32_t lastAccounting=0;unsigned radioTransferDepth=0;
void setRadio(bool on){radioEnabled=on;}
StaticQueue_t observationsQueue;QueueHandle_t queue=&observationsQueue;
int scannerObject;void* scanner=&scannerObject;
#ifdef BOARD_ESP_MOSAICO
bool nativeWifiReady=true;   // Mosaico's Wi-Fi is up from radioBegin; Bluetooth starts later on its own task
#endif
dragon::ReconMode savedMode=dragon::ReconMode::Radar;
dragon::ReconMode reconMode(){return savedMode;}
enum class ScanAction {Start,Stop,Configure};
bool scanCommand(ScanAction action,uint32_t=0,bool active=false){
  if(!scanner)return false;   // like radio.cpp: no Bluetooth host to post to
  if(action==ScanAction::Configure){assert(!sim::bleScanning);sim::activeScan=active;++sim::configures;}
  else sim::bleScanning=action==ScanAction::Start;
  return true;
}
esp_err_t esp_event_loop_create_default(){return ESP_ERR_INVALID_STATE;}
esp_err_t esp_event_handler_instance_register(int,int,void(*)(void*,int,int32_t,void*),void*,void** out){*out=&observationsQueue;sim::handler=true;return ESP_OK;}
void esp_event_handler_instance_unregister(int,int,void*){sim::handler=false;}
esp_err_t esp_wifi_get_mode(wifi_mode_t* mode){*mode=WIFI_MODE_NULL;return ESP_OK;}
esp_err_t esp_wifi_get_ps(wifi_ps_type_t* mode){*mode=WIFI_PS_MIN_MODEM;return ESP_OK;}
esp_err_t esp_wifi_set_mode(wifi_mode_t){return ESP_OK;}
esp_err_t esp_wifi_set_ps(wifi_ps_type_t){return ESP_OK;}
esp_err_t esp_wifi_set_channel(uint8_t,int){return ESP_OK;}
esp_err_t esp_wifi_scan_start(const wifi_scan_config_t*,bool){return ESP_OK;}
void esp_wifi_scan_stop(){}
void esp_wifi_clear_ap_list(){}
esp_err_t esp_wifi_scan_get_ap_num(uint16_t* count){*count=0;return ESP_OK;}
esp_err_t esp_wifi_scan_get_ap_record(wifi_ap_record_t*){return ESP_FAIL;}
esp_err_t esp_wifi_get_mac(int,uint8_t* mac){memset(mac,0x22,6);return ESP_OK;}
void esp_read_mac(uint8_t* mac,int){memset(mac,0x44,6);}
esp_err_t esp_now_init(){sim::espnow=sim::failure!=sim::Init;return sim::result(sim::Init);}
void esp_now_deinit(){sim::espnow=false;}
esp_err_t esp_now_set_pmk(const uint8_t*){return ESP_OK;}
esp_err_t esp_now_register_recv_cb(void(*)(const esp_now_recv_info_t*,const uint8_t*,int)){return ESP_OK;}
esp_err_t esp_now_register_send_cb(void(*)(const esp_now_send_info_t*,esp_now_send_status_t)){return ESP_OK;}
void esp_now_unregister_recv_cb(){}
void esp_now_unregister_send_cb(){}
bool esp_now_is_peer_exist(const uint8_t*){return false;}
esp_err_t esp_now_add_peer(const esp_now_peer_info_t*){return sim::result(sim::Peer);}
esp_err_t esp_now_mod_peer(const esp_now_peer_info_t* info){return esp_now_add_peer(info);}
void esp_now_del_peer(const uint8_t*){}
esp_err_t esp_now_send(const uint8_t*,const uint8_t* data,size_t size){
  assert(sim::espnow&&size==dragon::node::FrameSize&&!memcmp(data,"ENOW",4));++sim::sends;return ESP_OK;
}
#include "../firmware/src/node_radio.inc"

void restored(size_t retained){
  assert(!radioNodeOwned()&&!sim::espnow&&!sim::handler&&!sim::bleScanning&&!blePhase);
  assert(!wardriveTransition&&!wardriveScanning&&radioEnabled&&trackedContact==7&&channelLock==11);
  assert(sim::allocations.size()==retained);
}
int main(){
  using namespace dragon::node;using dragon::ReconMode;
  Config config;config.family=Family::Jcmk;config.ble=true;char why[96]{};
  // The radar's scanner asks for scan responses in the BLE active survey, and in the
  // Dragon radar when its active BLE setting is on; every other mode only listens.
  const struct {ReconMode mode;bool preference,active;} cases[]={
    {ReconMode::Radar,false,false},{ReconMode::Radar,true,true},{ReconMode::BleActive,false,true},{ReconMode::BleActive,true,true},
    {ReconMode::Ble,true,false},{ReconMode::BleCapture,true,false},{ReconMode::Wifi,true,false},{ReconMode::Axon,true,false}};
  size_t retained=0;
  for(const auto& c:cases){
    savedMode=c.mode;activeBle=c.preference;sim::activeScan=c.active;
    const unsigned sends=sim::sends,configures=sim::configures;
    assert(radioNodeBegin(config,nullptr,nullptr,why,sizeof why));
    assert(radioNodeOwned()&&!radioEnabled&&!sim::activeScan);   // a node listens, it never asks BLE devices to answer
    for(unsigned i=0;i<100;++i){sim::now+=100;noderadio::loop(sim::now);}
    assert(sim::sends>sends);                                     // searching for a core
    radioNodeEnd();if(!retained)retained=sim::allocations.size();
    restored(retained);assert(sim::activeScan==c.active&&sim::configures==configures+2);
    // A start that fails part way gives the scanner back the same way.
    for(auto failure:{sim::Init,sim::Peer}){
      sim::failure=failure;assert(!radioNodeBegin(config,nullptr,nullptr,why,sizeof why));sim::failure=sim::None;
      restored(retained);assert(sim::activeScan==c.active);
    }
  }
  assert(retained==1);   // only the receive queue stays between sessions
  savedMode=ReconMode::Radar;activeBle=false;sim::activeScan=false;scanner=nullptr;
#ifdef BOARD_ESP_MOSAICO
  // Mosaico without Bluetooth (still starting, or failed until a restart): a Biscuit
  // node, or a JCMK node without BLE reports, listens on Wi-Fi alone. A JCMK node that
  // reports Bluetooth is refused before it touches the radio, as is any node without Wi-Fi.
  assert(!radioNodeBegin(config,nullptr,nullptr,why,sizeof why)&&!strcmp(why,"Bluetooth is not ready"));restored(retained);
  for(Family family:{Family::Biscuit,Family::Jcmk}){
    config.family=family;config.ble=family==Family::Biscuit;
    const unsigned sends=sim::sends;
    assert(radioNodeBegin(config,nullptr,nullptr,why,sizeof why)&&radioNodeOwned()&&!radioEnabled);
    for(unsigned i=0;i<100;++i){sim::now+=100;noderadio::loop(sim::now);}
    assert(sim::sends>sends&&!sim::bleScanning);
    radioNodeEnd();restored(retained);
  }
  nativeWifiReady=false;config.family=Family::Biscuit;
  assert(!radioNodeBegin(config,nullptr,nullptr,why,sizeof why)&&!strcmp(why,"Radio did not start"));restored(retained);
  nativeWifiReady=true;
  puts("PASS Mosaico node radio: Biscuit and JCMK without BLE reports run while Bluetooth is down");
#else
  // Every other board starts Bluetooth during setup: no scanner means no radio.
  config.family=Family::Biscuit;
  assert(!radioNodeBegin(config,nullptr,nullptr,why,sizeof why)&&!strcmp(why,"Radio did not start"));restored(retained);
#endif
  scanner=&scannerObject;
  puts("PASS node radio adapter: passive BLE while a node runs; exit and failed starts restore the scanner each recon mode asks for");
}
