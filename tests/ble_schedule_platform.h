static uint32_t now=1000;uint32_t millis(){return now;}
static bleads::Schedule bleSchedule;
static bool radioEnabled=true,resumeRadio=true;static uint8_t channelLock=9,previousLock=9;
static unsigned restores=0;
void setRadio(bool value){radioEnabled=value;++restores;}
void say(const char* text){std::snprintf(status.message,sizeof(status.message),"%s",text);}
void captureStop(){}
constexpr int WIFI_MODE_NULL=0,BLE_OWN_ADDR_PUBLIC=0,BLE_OWN_ADDR_RANDOM=1,BLE_ADDR_RANDOM=1;
constexpr int BLE_GAP_CONN_MODE_NON=0,ESP_FAIL=-1;
void esp_wifi_set_promiscuous(bool){assert(false);}void esp_wifi_set_mode(int){assert(false);}
uint8_t memory[1200]{},customAdvertisement[31]{1};uint8_t* packet=memory;size_t customLength=1;
enum class Failure {None,Stop,Reset,Mode,Address,DataBytes,Data,Start};
static Failure fail=Failure::None;
static bool persistentFailure=false;
static uint32_t prepareLatency=0,startLatency=0,stopLatency=0;
bool succeed(Failure point){if(fail!=point)return true;if(!persistentFailure)fail=Failure::None;return false;}
static AttackMode encoded=AttackMode::Beacon;
void esp_fill_random(void* p,size_t size){std::memset(p,0x55,size);}
namespace dragon::tx {
size_t buildBleAttack(uint8_t* out,size_t,AttackMode mode,const uint8_t*){encoded=mode;out[0]=0x55;return 1;}
size_t copyBleAdvertisement(uint8_t* out,size_t,const uint8_t*,size_t){encoded=AttackMode::CustomBle;out[0]=0x55;return 1;}
}
namespace dragon::ibeacon {
struct Identity{};size_t encode(uint8_t* out,size_t,const Identity&){encoded=AttackMode::IBeacon;out[0]=0x55;return 1;}
}
ibeacon::Identity beaconIdentity;
struct NimBLEAddress{NimBLEAddress(const uint8_t*,int){}};
struct NimBLEAdvertisementData{bool addData(const uint8_t*,size_t){return succeed(Failure::DataBytes);}};
struct Started {uint32_t at;uint16_t duration,interval;AttackMode mode;};
struct Advertising {
 bool active=false;uint32_t expires=0;uint16_t interval=0;unsigned writes=0,stops=0,resets=0;
 std::vector<Started> starts;
 bool stop(){++stops;if(!succeed(Failure::Stop))return false;active=false;now+=stopLatency;return true;}
 bool reset(){assert(!active);++resets;return succeed(Failure::Reset);}
 bool setConnectableMode(int mode){assert(mode==BLE_GAP_CONN_MODE_NON);return succeed(Failure::Mode);}
 void setAdvertisingInterval(uint16_t value){interval=value;}
 void enableScanResponse(bool value){assert(!value);}
 bool setAdvertisementData(const NimBLEAdvertisementData&){++writes;now+=prepareLatency;return succeed(Failure::Data);}
 bool start(uint32_t duration){if(!succeed(Failure::Start))return false;assert(duration>0);active=true;expires=now+duration;starts.push_back({now,uint16_t(duration),interval,encoded});now+=startLatency;return true;}
} advertiser;
struct NimBLEDevice {
 static Advertising* getAdvertising(){return &advertiser;}
 static bool setOwnAddr(const NimBLEAddress&){return succeed(Failure::Address);}
 static bool setOwnAddrType(int){return true;}
};
void stop();
