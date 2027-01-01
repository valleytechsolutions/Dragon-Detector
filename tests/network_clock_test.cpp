#include <cassert>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "clock_sync.h"
#define DRAGON_WIFI_CLOCK 1
struct Profile {char name[33]{},password[64]{};};
Profile joiningProfile;
bool active=false,connected=false,resume=false,radioEnabled=true,scanning=false;
bool timeOwned=false,timeWaiting=false,timeService=false,online=false,clockAccept=true;
uint32_t tick=0,started=0,lastCheck=0,timeStarted=0,timePrevious=0,timeLastSync=0,lastAttempt=0;
uint32_t wall=0,joinDelay=3,ntpDelay=2;
unsigned heap=64000,netifCalls=0,stops=0,attempts=0,handledDisconnect=0;
std::atomic<unsigned> disconnectReason{0},disconnectCount{0};
std::atomic<int64_t> timeReceived{0};
int timeProfile=0,oldLock=0,channelLock=0,ifaceValue=0,eventValue=0;
int* iface=nullptr;int* wifiEvents=nullptr;
const char* timeResult="scheduled";char message[112]{};
dragon::ClockSyncSchedule timeSchedule;
struct ip4 {uint32_t addr=0;};
struct esp_netif_ip_info_t {ip4 ip,gw,netmask;} address;
struct wifi_ap_record_t {};
struct wifi_config_t {struct {char ssid[32]{},password[64]{};struct {int authmode=0;} threshold;struct {bool capable=false,required=false;} pmf_cfg;} sta;};
using esp_err_t=int;
constexpr int ESP_OK=0,ESP_ERR_INVALID_STATE=1,WIFI_IF_STA=0,WIFI_MODE_NULL=0,WIFI_MODE_STA=1,WIFI_EVENT=0,ESP_EVENT_ANY_ID=0,WIFI_AUTH_WPA2_PSK=2,WIFI_AUTH_OPEN=0;
namespace dragon::toolkit {struct {bool recording=false;} status;}
namespace dragon {bool validEpoch(int64_t epoch){return epoch>=1600000000&&epoch<=2100000000;}}
struct {unsigned getFreeHeap(){return heap;}} ESP;
uint32_t millis(){return tick;}
bool radioStandby(){return false;}bool reconOwnsRadio(){return false;}bool reconStorageBusy(){return false;}bool bleLabOwnsRadio(){return false;}
bool recipe=false,mission=false,captureEnabled=false,bluejay=false,upload=false;
bool recipeActive(){return recipe;}bool missionActive(){return mission;}bool bluejayBusy(){return bluejay;}bool wardriveUploadBusy(){return upload;}
bool valid(const Profile& p){return *p.name;}
bool p4CoprocReady(){return true;}
void note(const char* value){snprintf(message,sizeof(message),"%s",value);}
void scanStop(){}void scanLoop(uint32_t){}
void setRadio(bool value){radioEnabled=value;}
void esp_wifi_disconnect(){++stops;}
int esp_wifi_set_mode(int){return ESP_OK;}
int esp_wifi_set_config(int,const wifi_config_t*){return ESP_OK;}
int esp_wifi_connect(){return ESP_OK;}
int esp_netif_init(){++netifCalls;tick+=joinDelay;return ESP_OK;}
int* esp_netif_create_default_wifi_sta(){return &ifaceValue;}
void esp_netif_destroy_default_wifi(int*){}
void wifiEvent(){}
int esp_event_handler_instance_register(int,int,void(*)(),void*,int** out){*out=&eventValue;return ESP_OK;}
void esp_event_handler_instance_unregister(int,int,int*){}
int esp_wifi_sta_get_ap_info(wifi_ap_record_t*){return online?ESP_OK:-1;}
int esp_netif_get_ip_info(int*,esp_netif_ip_info_t* out){out->ip.addr=online?1:0;return ESP_OK;}
uint32_t wallTime(){return wall;}
bool configureClock(uint32_t epoch){if(clockAccept)wall=epoch;return clockAccept;}
void setWallTime(uint32_t epoch){wall=epoch;}
void stopTimeService(){timeService=false;timeWaiting=false;timeReceived=0;}
bool startTimeService(){tick+=ntpDelay;timeStarted=millis();timePrevious=wallTime();timeService=true;timeResult="syncing";return true;}
void networkStop();
static bool connectProfile(const Profile&,bool);
bool networkConnect(unsigned,bool clockOnly){Profile p;strcpy(p.name,"Offline fixture");return connectProfile(p,clockOnly);}
// PRODUCTION_FUNCTIONS
void reset(uint32_t now=3000){
 active=connected=timeOwned=timeWaiting=timeService=online=scanning=false;radioEnabled=true;clockAccept=true;
 recipe=mission=captureEnabled=bluejay=upload=dragon::toolkit::status.recording=false;
 tick=now;started=lastCheck=timeStarted=timePrevious=timeLastSync=lastAttempt=wall=0;
 joinDelay=3;ntpDelay=2;heap=64000;netifCalls=stops=attempts=handledDisconnect=0;
 disconnectReason=disconnectCount=0;timeReceived=0;timeProfile=0;iface=wifiEvents=nullptr;
 timeResult="scheduled";message[0]=0;timeSchedule.next=now;
}
int main(){
 // The actual join code keeps the existing threshold on other boards.
 reset();heap=EXPECTED_MINIMUM-1;assert(!networkConnect(0,true));assert(!active&&!iface&&radioEnabled);
 reset();heap=EXPECTED_MINIMUM;assert(networkConnect(0,true));assert(netifCalls==1);networkStop();
 if(EXPECTED_MINIMUM==18000){reset();heap=28832;assert(networkConnect(0,true));networkStop();}
 // A join creates its timestamp after networkLoop's first millis() read.
 for(uint32_t base:{3000u,0xfffffffdu}){
   reset(base);networkLoop();assert(active&&timeOwned&&timeWaiting&&!timeService&&stops==0);
   assert(started==uint32_t(base+joinDelay));assert(!radioEnabled);
   online=true;tick+=300;networkLoop();assert(active&&connected&&stops==0);
   // Starting SNTP also advances the clock in this same loop call.
   networkLoop();assert(timeService&&active&&stops==0);
   tick=timeStarted+14999;networkLoop();assert(timeService&&active);
   timeReceived=1800000000;networkLoop();assert(!active&&!timeService&&radioEnabled);
   assert(wall==1800000000&&timeLastSync==wall&&!strcmp(timeResult,"synced"));
 }
 // Real deadlines still fire and schedule a retry, including uint32_t wrap.
 reset(0xffffff00u);networkLoop();online=true;tick+=300;networkLoop();networkLoop();
 tick=timeStarted+15000;networkLoop();assert(!active&&!timeService&&radioEnabled&&!strcmp(timeResult,"failed"));
 assert(!timeSchedule.due(tick+899999)&&timeSchedule.due(tick+900000));
 reset();networkLoop();tick=started+25001;networkLoop();assert(!active&&radioEnabled&&strstr(message,"Join timed out"));
 reset(0xfffffffdu);networkLoop();online=true;tick+=300;networkLoop();timeWaiting=false;
 tick=started+899999;networkLoop();assert(active);tick=started+900000;networkLoop();assert(!active&&strstr(message,"15-minute"));
 // An upload batch is not cut mid-file by the interactive tool limit; it ends itself.
 reset();assert(networkConnect(0,false));upload=true;online=true;tick+=300;networkLoop();assert(connected);
 tick=started+3600000;networkLoop();assert(active&&connected&&!radioEnabled);upload=false;networkLoop();assert(!active&&strstr(message,"15-minute"));
 // Automatic recovery waits for recipes, missions, captures and BlueJay instead of preempting them.
 for(bool* session:{&recipe,&mission,&captureEnabled,&dragon::toolkit::status.recording,&bluejay}){
   reset();*session=true;networkLoop();tick+=60000;networkLoop();
   assert(!active&&!timeOwned&&!timeWaiting&&radioEnabled&&netifCalls==0&&timeSchedule.due(tick)&&!strcmp(timeResult,"scheduled"));
   *session=false;networkLoop();assert(active&&timeOwned&&timeWaiting&&!radioEnabled);networkStop();
 }
 // NTP on a connection owned by the user must not disconnect that session.
 reset();assert(networkConnect(0,false));connected=online=true;assert(requestTime());
 timeReceived=1800000000;networkLoop();assert(active&&connected&&!timeService&&timeLastSync==1800000000);
 networkStop();assert(radioEnabled);
 puts("PASS join headroom, same-call timestamps, wraparound, NTP success/timeout, join/session deadlines, upload exemption, deferral behind active sessions and connection ownership");
}
