"""Exercise production session lifetime, cleanup and picker controls with fake I/O."""
from pathlib import Path
import argparse
import re
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
root = Path(__file__).resolve().parents[1]
work = root / '.work/recon-lifecycle-tests'
work.mkdir(parents=True, exist_ok=True)
driver = (root / 'firmware/src/recon.cpp').read_text(encoding='utf-8')
header = (root / 'firmware/include/recon_internal.h').read_text(encoding='utf-8')
ui = (root / 'firmware/src/recon_ui.cpp').read_text(encoding='utf-8')
recipes = (root / 'firmware/src/recipes.cpp').read_text(encoding='utf-8')


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


active = driver[driver.index('bool start(AttackMode m,'):]
# Bind the tested lifetime gate to dispatch; USB and recipes remain timed.
tick = function(active, 'static void tick(')
assert tick[tick.index('{') + 1:].lstrip().startswith('if(!sessionRunning(now))return;')
assert 'seconds<1||seconds>60||rate<1||rate>100' in function(driver, 'bool available(')
assert 'n>=1&&n<=60&&!busy()){seconds=n;' in driver
assert 'bool ok=start(AttackMode(n),false,attackDefinitions[n].ble?usbRate:0);' in driver
assert 'seconds=s.b;ok=start(dragon::tx::AttackMode(s.a),false,s.c);' in recipes
assert 'dragon::toolkit::seconds=oldSeconds;' in recipes
declaration = re.search(r'bool start\(tx::AttackMode[^;]+;', header)[0]
assert 'continuous=false' in declaration

source = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "ble_schedule.h"
struct String:std::string {
 using std::string::string;String(const std::string& s):std::string(s){}
 bool startsWith(const char* s)const{return rfind(s,0)==0;}
 String substring(size_t offset)const{return substr(offset);}
};
bool isDigit(char c){return c>='0'&&c<='9';}
uint32_t clockNow=1000;uint32_t millis(){return clockNow;}
size_t mockStrlcpy(char* out,const char* in,size_t capacity){
 const size_t length=std::strlen(in);
 if(capacity){const size_t n=std::min(length,capacity-1);std::memcpy(out,in,n);out[n]=0;}
 return length;
}
#define strlcpy mockStrlcpy
namespace dragon {
enum class ReconMode {Radar,Wifi,Count};
namespace tx {
enum class AttackMode {Beacon,ActiveEapol,SaeCommit,Ble,IBeacon,AppleJuice,Count};
struct AttackTarget {bool hasAp=false,hasClient=false;uint8_t bssid[6]{},client[6]{},channel=6,destinationChannel=1;char ssid[33]{};};
struct Definition {bool ble;};const Definition attackDefinitions[]={{false},{false},{false},{true},{true},{true}};
}
namespace toolkit {
using namespace tx;
''' + function(header, 'struct Status ') + ';\n' + function(header, 'struct Ap ') + ';\n' + function(header, 'struct Client ') + ';\n'
source += r'''
Status status;AttackTarget target,running;
constexpr unsigned ApCapacity=4,ClientCapacity=4;
Ap apStorage[ApCapacity];Ap* aps=apStorage;Client clientStorage[ClientCapacity];Client* clients=clientStorage;
uint16_t seconds=15,rate=10,bleRate=10,runRate=10,usbRate=0;
bleads::Schedule bleSchedule;
bleads::Format bleFormat(AttackMode m){return m==AttackMode::Ble?bleads::Format::SwiftPair:m==AttackMode::AppleJuice?bleads::Format::AppleJuice:bleads::Format::Configured;}
bool bleFixedTiming(AttackMode m){return m==AttackMode::Ble||m==AttackMode::AppleJuice;}
bool radioEnabled=true,resumeRadio=false,randomBeaconsReady=false,sourceConfigured=false;
uint8_t channelLock=9,previousLock=0,ownMac[6]{},saeClient[6]{},configuredSource[6]{},beacon[1024]{};
uint16_t sequence=0;size_t tokenSize=0,beaconLength=0;uint32_t lastTx=0;
int crypto=0;bool allowStart=true,allowCapture=true;
unsigned radioCalls=0,failRadioCall=0,captureStops=0,advertisingStops=0,advertisingResets=0;
std::vector<bool> radioTransitions;
using esp_err_t=int;
constexpr int ESP_FAIL=-1,ESP_OK=0,WIFI_MODE_STA=1,WIFI_MODE_NULL=0,WIFI_IF_STA=0,WIFI_SECOND_CHAN_NONE=0;
constexpr int BLE_OWN_ADDR_PUBLIC=0,pdPASS=1;
bool busy(){return status.active;}
bool available(AttackMode,char* why,size_t cap){
 const bool ok=allowStart&&!busy()&&seconds>=1&&seconds<=60&&rate>=1&&rate<=100;
 strlcpy(why,ok?"Ready":"Unavailable",cap);return ok;
}
Ap* selected(){return nullptr;}void say(const char* message){strlcpy(status.message,message,sizeof(status.message));}
void setRadio(bool enabled){radioTransitions.push_back(enabled);radioEnabled=enabled;}
int radioResult(){return ++radioCalls==failRadioCall?-1:ESP_OK;}
int esp_wifi_set_mode(int){return radioResult();}int esp_wifi_get_mac(int,uint8_t*){return radioResult();}
int esp_wifi_set_channel(uint8_t,int){return radioResult();}int esp_wifi_set_promiscuous(bool){return radioResult();}
void esp_fill_random(void*,size_t){}void prepareSae(void*){}
int xTaskCreatePinnedToCore(void(*)(void*),const char*,int,void*,int,void*,int){return pdPASS;}
bool captureInit(bool,bool){if(!allowCapture)return false;status.recording=true;return true;}
void captureStop(){++captureStops;status.recording=false;}
struct Advertising {
 bool stop(){++advertisingStops;return true;}bool reset(){++advertisingResets;return true;}
 void setConnectableMode(int){}void setAdvertisingInterval(int){}void enableScanResponse(bool){}
};
struct NimBLEDevice {
 static Advertising* getAdvertising(){static Advertising a;return &a;}
 static bool setOwnAddrType(int){return true;}
};
''' + declaration + '\nvoid stop();\n'
for signature in ('bool start(AttackMode m,', 'void stop()', 'static bool sessionRunning('):
    source += function(active, signature) + '\n'
source += function(driver, 'static bool number(') + r'''
struct SerialFixture {
 void println(const char*){}template<class... T>void printf(const char*,T...){}
} Serial;
void usb(const String& c){unsigned n=0;if(false){}
'''
for prefix in ('tool rate ', 'tool ble-rate ', 'tool start '):
    source += next(line for line in driver.splitlines() if f'c.startsWith("{prefix}")' in line) + '\n'
source += 'else assert(false);}\n'
source += function(driver, 'bool selectAp(') + '\n' + function(driver, 'bool selectClient(')
source += r'''
}
}
using namespace dragon;using namespace dragon::tx;using namespace dragon::toolkit;
unsigned allStops=0,recipeStops=0,surveyRestores=0,bluejayCloses=0;
bool nodeOwned=false;std::string shown;
void wardriveStop(){++allStops;}void networkStop(){}void csiStop(){}void portalStop(){}
''' + function(driver, 'void reconStop(') + '\n'
source += function(ui, 'enum View ') + ';\n'
source += r'''
struct lv_obj_t{};struct lv_event_t{void* data;};
void* lv_event_get_user_data(lv_event_t* e){return e->data;}
View view=Modes,networkReturn=WifiTools,requested=Modes;AttackMode chosen=AttackMode::Beacon;
bool pageRequested=false;uint32_t updated=0;
lv_obj_t* root=nullptr;lv_obj_t* body=nullptr;lv_obj_t* info=nullptr;bool redraw=false;
'''
source += function(ui, 'void sessionTime(')
source += r'''
bool wardriveUploadBusy(){return false;}void wardriveUploadCancel(){}
bool wardriveBusy(){return false;}void reconEndWardrive(){}
bool bluejayBusy(){return false;}bool bluejayOpen(){return true;}void bluejayClose(){++bluejayCloses;}
bool nodeBusy(){return nodeOwned;}void recipeStop(){++recipeStops;}
void uiShow(const char* page){shown=page;}
void csiSurvey(bool){}void surveyRestore(){++surveyRestores;}
ReconMode currentMode=ReconMode::Radar,surveyPrevious=ReconMode::Radar;
bool surveyRadio=false,surveyModeOwned=false,surveyListenOwned=false;
bool reconOwnsRadio(){return status.active;}bool bleLabOwnsRadio(){return false;}
ReconMode reconMode(){return currentMode;}bool reconSetMode(ReconMode m){currentMode=m;return true;}
bool radioSurveyListen(bool){return true;}
uint8_t apKeys[ApCapacity][6]{},clientKeys[ClientCapacity][6]{};
unsigned apRows=0,clientRows=0,csiCount=0,fileCount=0,fileIndex=0;
struct CsiRow{uint8_t mac[6];}csiRows[1];void csiStartNetwork(const uint8_t*){}
void networkConnect(unsigned){}
''' + function(ui, 'void change(') + '\n'
# Compile production event handling verbatim for the controls under test.
# No packet builder, protocol worker or serial port is exercised.
action = function(ui, 'void action(lv_event_t* e)')
assert 'case 28:' not in action  # No stale on-device duration control.
page_source = ui[ui.index('void reconPage('):ui.index('void reconEndWardrive(')]
def page_router(*macros):
    return subprocess.run(compiler + ['-E', '-P', '-x', 'c++', *macros, '-'],
                          input=page_source, text=True, capture_output=True, check=True).stdout
generic_page = page_router()
native_page = page_router('-DBOARD_ESP_MOSAICO')
fixture_action = action[:action.index(' switch(id){')] + ' switch(id){\n'
for first, following in ((22, 23), (29, 30), (32, 33)):
    fixture_action += action[action.index(f'case {first}:'):action.index(f'case {following}:')] + '\n'
stop_case = action.index('case 33:')
fixture_action += action[stop_case:action.index('break;', stop_case) + len('break;')]
fixture_action += '\ndefault:break;}}\n'
source += fixture_action + function(ui, 'void reconLeave(') + '\n' + generic_page
source += 'void draw(){redraw=false;}void updateStatus(){}\n' + function(ui, 'void reconViewLoop(') + r'''
void click(int id){lv_event_t event{reinterpret_cast<void*>(intptr_t(id))};action(&event);}
void reset(){
 status=Status{};target=AttackTarget{};running=AttackTarget{};
 seconds=15;rate=10;bleRate=10;runRate=0;usbRate=0;bleSchedule.cancel();clockNow=1000;channelLock=9;previousLock=0;
 radioEnabled=true;allowStart=allowCapture=true;radioCalls=failRadioCall=0;
 radioTransitions.clear();captureStops=advertisingStops=advertisingResets=0;
 allStops=recipeStops=surveyRestores=bluejayCloses=0;nodeOwned=false;shown.clear();
 view=Confirm;networkReturn=WifiTools;chosen=AttackMode::Beacon;pageRequested=false;
 apRows=clientRows=0;for(auto& a:apStorage)a=Ap{};for(auto& c:clientStorage)c=Client{};
 currentMode=ReconMode::Radar;surveyModeOwned=surveyListenOwned=false;
 root=body=info=reinterpret_cast<lv_obj_t*>(uintptr_t(1));
}
void assertRestored(){assert(!status.active&&!bleSchedule.active()&&!status.stopUnconfirmed&&radioEnabled&&channelLock==9);assert((radioTransitions==std::vector<bool>{false,true}));}
int main(){
 // UI starts continuous without modifying the bounded command setting.
 reset();click(32);
 assert(view==Running&&status.active&&status.durationSeconds==0&&seconds==15);
 const uint32_t began=status.started;
 for(uint32_t elapsed:{14999u,15000u,20000u,60000u,3600000u,0xfffffff0u})assert(sessionRunning(began+elapsed));
 char label[80];sessionTime(label,sizeof(label),began+25000);assert(std::string(label)=="Elapsed: 25s");
 sessionTime(label,sizeof(label),began+0xffffffffu);assert(std::string(label)=="Elapsed: 4294967s");
 click(33);assertRestored();const unsigned stopped=radioCalls;click(33);assert(radioCalls==stopped);
 sessionTime(label,sizeof(label),clockNow);assert(std::string(label)=="Stopped");
 // Existing callers remain timed and snapshot settings through tick rollover.
 for(uint16_t limit:{uint16_t(1),uint16_t(15),uint16_t(60)})for(uint32_t at:{1000u,0xfffffff0u}){
  reset();seconds=limit;clockNow=at;assert(start(AttackMode::Beacon));
  assert(status.durationSeconds==limit&&runRate==10);seconds=60;rate=100;
  assert(sessionRunning(at+uint32_t(limit)*1000-1));
  sessionTime(label,sizeof(label),at+uint32_t(limit)*1000-1);assert(std::string(label)=="1s remaining");
  assert(!sessionRunning(at+uint32_t(limit)*1000));assertRestored();
  const unsigned calls=radioCalls;assert(!sessionRunning(at+uint32_t(limit)*1000+1));assert(calls==radioCalls);
 }
 reset();assert(start(AttackMode::Beacon,true));stop();seconds=5;assert(start(AttackMode::Beacon));
 assert(status.durationSeconds==5);assert(!sessionRunning(status.started+5000));
 assert(start(AttackMode::Beacon,true));assert(status.durationSeconds==0);stop();
 // Every Wi-Fi/BLE menu Start is continuous, regardless of the last explicit
 // USB/recipe setting or a previous timed run. Selecting another test cannot
 // inherit an old on-device duration, and the retired button ID is inert.
 for(AttackMode mode:{AttackMode::Beacon,AttackMode::Ble})for(uint16_t limit:{uint16_t(1),uint16_t(5),uint16_t(60)}){
  reset();seconds=limit;assert(start(AttackMode::Beacon));assert(status.durationSeconds==limit);stop();
  click(200+unsigned(mode));assert(view==Confirm&&chosen==mode);
  click(28);assert(seconds==limit);click(32);
  assert(view==Running&&status.active&&status.durationSeconds==0&&seconds==limit);
  assert(sessionRunning(status.started+3600000));click(33);assert(!status.active);
  assert(start(AttackMode::Beacon));assert(status.durationSeconds==limit);stop();
 }
 // The direct iBeacon page is the other interactive selection route; its
 // Start is also continuous after a timed API session or configured duration.
 reset();seconds=5;assert(start(AttackMode::Beacon));stop();
 reconPage("ibeacon");assert(pageRequested);reconViewLoop();
 assert(view==Confirm&&chosen==AttackMode::IBeacon&&!pageRequested);
 click(32);assert(status.active&&status.attack==AttackMode::IBeacon&&status.durationSeconds==0);
 assert(sessionRunning(status.started+60000));click(33);assert(!status.active&&seconds==5);
'''
source += r'''
 // Device BLE rates are independent of Wi-Fi and explicit recipe overrides.
 reset();rate=100;bleRate=5;chosen=AttackMode::Ble;click(29);assert(rate==100&&bleRate==5);
 click(32);assert(status.active);auto fixed=bleSchedule.poll(clockNow);assert(fixed.durationMs==10);click(33);
 chosen=AttackMode::IBeacon;click(29);assert(rate==100&&bleRate==10);click(32);
 auto configured=bleSchedule.poll(clockNow);assert(configured.durationMs==120);click(33);
 assert(start(AttackMode::IBeacon,false,2));assert(rate==100&&bleRate==10&&status.durationSeconds==15);
 auto explicitStep=bleSchedule.poll(clockNow);assert(explicitStep.durationMs==520);stop();
 assert(!start(AttackMode::IBeacon,false,101)&&!status.active);
 // Actual USB handlers preserve explicit legacy BLE rates, while device and
 // Wi-Fi starts retain their own current configuration.
 reset();usb("tool rate 2");assert(rate==2&&usbRate==2&&bleRate==10);
 chosen=AttackMode::Beacon;click(29);assert(rate==10);usb("tool start 0");
 assert(status.active&&runRate==10&&status.durationSeconds==15);stop();
 usb("tool start 4");assert(bleSchedule.poll(clockNow).durationMs==520);stop();
 chosen=AttackMode::IBeacon;click(32);assert(bleSchedule.poll(clockNow).durationMs==120);stop();
 usb("tool ble-rate 5");assert(bleRate==5&&usbRate==0&&rate==10);
 usb("tool start 4");assert(bleSchedule.poll(clockNow).durationMs==220);stop();
 // A prior unconfirmed cleanup flag never leaks into a new valid session.
 status.stopUnconfirmed=true;assert(start(AttackMode::IBeacon));assert(!status.stopUnconfirmed);stop();
 // Each real UI exit cancels delayed actions in Prepare, Setup, Dwell and
 // Recovery, freezes the accepted count and restores the prior radio.
 for(int control:{1,2,33})for(unsigned phase=0;phase<4;++phase){
  reset();chosen=AttackMode::AppleJuice;click(32);
  if(phase>=1)assert(bleSchedule.poll(clockNow).action==bleads::Action::Prepare);
  if(phase>=2){clockNow+=10;assert(bleSchedule.poll(clockNow).action==bleads::Action::Start);++status.accepted;}
  if(phase>=3){clockNow+=500;assert(bleSchedule.poll(clockNow).action==bleads::Action::Stop);}
  const auto accepted=status.accepted;click(control);assertRestored();
  assert(bleSchedule.poll(clockNow+10000).action==bleads::Action::None&&status.accepted==accepted);
 }
 // Rejections and partial startup must not leave a session active or owned.
 reset();allowStart=false;click(32);assert(!status.active&&radioTransitions.empty()&&radioEnabled);
 assert(std::string(status.message)=="Unavailable");
 reset();allowCapture=false;assert(!start(AttackMode::ActiveEapol,true));assert(!status.active&&radioTransitions.empty());
 for(unsigned failure=1;failure<=4;++failure){
  reset();failRadioCall=failure;assert(!start(AttackMode::Beacon,true));assertRestored();
  assert(status.error==-1&&std::string(status.message)=="Radio setup failed");
 }
 reset();assert(start(AttackMode::Beacon,true));const auto transitions=radioTransitions;
 assert(!start(AttackMode::Beacon)&&status.durationSeconds==0&&radioTransitions==transitions);stop();
 reset();radioEnabled=false;assert(start(AttackMode::Beacon,true));stop();
 assert(!radioEnabled&&channelLock==9&&(radioTransitions==std::vector<bool>{false,false}));
 reset();chosen=AttackMode::Ble;click(32);assert(status.active);
 const unsigned adverts=advertisingStops;click(33);assert(advertisingStops==adverts+1);assertRestored();
 // STOP, Home, Back and internal/external view changes end the session.
 for(int control:{1,2}){
  reset();click(32);click(control);assertRestored();
  if(control==1)assert(recipeStops==1&&allStops==1&&shown=="radar");else assert(view==Tools);
 }
 for(View destination:{Tools,WifiTools,Networks,Capture,Recipes}){
  reset();click(32);change(Running);assert(status.active);
  change(destination);assertRestored();assert(view==destination);
 }
 reset();click(32);reconLeave();assertRestored();assert(allStops==1&&!root&&!body&&!info);
 reset();click(32);requested=Capture;pageRequested=true;reconViewLoop();
 assertRestored();assert(view==Capture&&!pageRequested);
 reset();nodeOwned=true;reconLeave();assert(allStops==0&&radioTransitions.empty());
'''
source += r'''
 // MAC-key lookup survives cache reuse and returns to the entry context.
 const uint8_t selectedMac[6]={2,3,4,5,6,7},otherMac[6]={2,8,9,10,11,12};
 for(View origin:{Confirm,WifiTools}){
  reset();view=origin;click(22);assert(view==Networks&&networkReturn==origin);
  click(22);assert(networkReturn==origin); // refresh preserves origin
  apRows=1;std::memcpy(apKeys[0],selectedMac,6);
  aps[0].used=aps[1].used=true;aps[0].seen=aps[1].seen=clockNow;
  std::memcpy(aps[0].mac,otherMac,6);std::memcpy(aps[1].mac,selectedMac,6);aps[1].channel=6;
  target.hasClient=true;click(1000);
  assert(view==origin&&target.hasAp&&!target.hasClient&&!std::memcmp(target.bssid,selectedMac,6));
  assert(chosen==AttackMode::Beacon);click(22);click(2);assert(view==origin);
 }
 reset();view=Confirm;click(22);apRows=1;std::memcpy(apKeys[0],selectedMac,6);
 aps[0].used=true;std::memcpy(aps[0].mac,selectedMac,6);aps[0].seen=clockNow-30001;
 click(1000);assert(view==Networks&&!target.hasAp);click(2);assert(view==Confirm);
 puts("PASS production session lifetimes, rollover, cleanup, failures, timed defaults and MAC-stable picker return context");
}
'''
(work / 'test.cpp').write_text(source, encoding='utf-8')
exe = work / 'test.exe'
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', '-Wall', '-Wextra', '-I'+str(root/'firmware/include'), str(work / 'test.cpp'), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)

# The new signature must retain P4's passive-only implementation.
p4 = r'''
#include <cassert>
#include <cstdint>
enum class AttackMode {Beacon};unsigned messages=0;void say(const char*){++messages;}
''' + function(driver, 'bool start(AttackMode,bool,uint16_t)') + r'''
int main(){assert(!start(AttackMode::Beacon,false,0));assert(!start(AttackMode::Beacon,true,0));assert(messages==2);}
'''
(work / 'p4.cpp').write_text(p4, encoding='utf-8')
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', str(work / 'p4.cpp'), '-o', str(work / 'p4.exe')], check=True)
subprocess.run([str(work / 'p4.exe')], check=True)
print('PASS P4 passive-only start stub; recipe and USB timed call sites remain unchanged')

# Compile the actual combined board gate with each passive target macro. This
# fails if either board would select the active implementation.
guard_start = driver.index('#if defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_ESP_MOSAICO)')
guard = driver[guard_start:driver.index('#else', guard_start)]
passive_gate = '#include <cstdint>\n#include <cassert>\n' + r'''
enum class AttackMode {Beacon};unsigned messages=0;void say(const char*){++messages;}
''' + guard + '#else\n#error Passive board selected the active implementation\n#endif\n' + r'''
int main(){assert(!start(AttackMode::Beacon,false,0));assert(!start(AttackMode::Beacon,true,0));assert(messages==2);}
'''
(work / 'passive_gate.cpp').write_text(passive_gate, encoding='utf-8')
for macro in ('BOARD_ESP_MOSAICO', 'BOARD_WAVESHARE_P4_KNOB'):
    executable = work / (macro.lower() + '.exe')
    subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', '-D' + macro,
                   str(work / 'passive_gate.cpp'), '-o', str(executable)], check=True)
    subprocess.run([str(executable)], check=True)

# Check Mosaico's distinct passive picker using its preprocessed event handler.
passive_action = subprocess.run(compiler + ['-E', '-P', '-x', 'c++',
                                '-DBOARD_ESP_MOSAICO', '-'], input=action,
                                text=True, capture_output=True, check=True).stdout
switch_at = re.search(r'\bswitch\s*\(id\)\s*\{', passive_action).start()
passive_fixture_action = passive_action[:switch_at] + 'switch(id){\n'
for first, following in ((22, 23), (26, 27), (27, 34)):
    begin = re.search(rf'\bcase\s+{first}\s*:', passive_action).start()
    end = re.search(rf'\bcase\s+{following}\s*:', passive_action).start()
    passive_fixture_action += passive_action[begin:end] + '\n'
passive_fixture_action += 'default:break;}}\n'
passive_source = source[:source.index('int main(){')]
passive_source = passive_source.replace(fixture_action, passive_fixture_action)
passive_source = passive_source.replace(generic_page, native_page)
passive_source = passive_source.replace(function(active, 'bool start(AttackMode m,'), function(guard, 'bool start('))
passive_source = passive_source.replace(function(active, 'void stop()'), function(guard, 'void stop()'))
passive_source = passive_source.replace(function(active, 'static bool sessionRunning('), '')
passive_source += r'''
int main(){
 reset();assert(!start(AttackMode::Beacon,false));assert(!start(AttackMode::Beacon,true));
 for(const char* name:{"ibeacon","ble-attacks","attacks"}){
  reconPage(name);reconViewLoop();assert(view==Tools&&!status.active);
 }
 click(32);click(28);assert(!status.active&&radioTransitions.empty()&&seconds==15);
 view=Tools;click(22);assert(view==Networks);
 const uint8_t mac[6]={2,3,4,5,6,7},other[6]={2,7,6,5,4,3};
 apRows=1;std::memcpy(apKeys[0],mac,6);
 aps[0].used=aps[1].used=true;aps[0].seen=aps[1].seen=clockNow;
 std::memcpy(aps[0].mac,other,6);std::memcpy(aps[1].mac,mac,6);aps[1].channel=6;
 click(1000);assert(view==Stations&&!std::memcmp(target.bssid,mac,6)&&!status.active);
 click(2);assert(view==Networks);click(2);assert(view==Tools);
 click(22);aps[1].seen=clockNow-30001;click(1000);assert(view==Networks);
 aps[1].seen=clockNow;click(1000);click(22);assert(view==Networks);
 click(1000);target.hasClient=true;click(26);assert(view==Capture&&!target.hasClient);
 puts("PASS Mosaico passive start gate, MAC-stable network/client navigation and capture route");
}
'''
(work / 'mosaico.cpp').write_text(passive_source, encoding='utf-8')
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', '-I' + str(root / 'firmware/include'), str(work / 'mosaico.cpp'),
               '-o', str(work / 'mosaico.exe')], check=True)
subprocess.run([str(work / 'mosaico.exe')], check=True)

# The native application's explicit source list excludes active packet builders.
# Link its actual status formatter without defining their catalog or scheduler;
# retaining a catalog reference here would fail just as the native app would.
native_status = r'''
#include <cassert>
#include <cstring>
#include "attack_frames.h"
using namespace dragon::tx;
struct {AttackMode attack=AttackMode::Beacon;} status;
''' + function(driver, 'static const char* statusBleTiming(') + r'''
int main(){
 for(unsigned mode=0;mode<=unsigned(AttackMode::Count);++mode){
  status.attack=AttackMode(mode);assert(!std::strcmp(statusBleTiming(),"none"));
 }
}
'''
assert 'usbRate,statusBleTiming(),status.stopUnconfirmed' in driver
(work / 'mosaico_status.cpp').write_text(native_status, encoding='utf-8')
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', '-DBOARD_ESP_MOSAICO',
               '-I' + str(root / 'firmware/include'), str(work / 'mosaico_status.cpp'),
               '-o', str(work / 'mosaico_status.exe')], check=True)
subprocess.run([str(work / 'mosaico_status.exe')], check=True)
print('PASS Mosaico status links without active packet builder catalog')
