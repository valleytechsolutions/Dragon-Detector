"""Exercise production session lifetime, cleanup, picker, recipe-ending and mode-restore controls with fake I/O."""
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
missions = (root / 'firmware/src/missions.cpp').read_text(encoding='utf-8')
main_ui = (root / 'firmware/src/ui.cpp').read_text(encoding='utf-8')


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
uint16_t sequence=0;size_t tokenSize=0,beaconLength=0;uint32_t lastTx=0,toolSequence=0;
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
bool nodeBusy(){return nodeOwned;}void recipeStop(){++recipeStops;}void recipeModeChosen(){}uint32_t reconModeChanges(){return 0;}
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
unsigned portalStarts=0;uint16_t portalSeconds=0;bool portalRefuses=false;
bool portalStart(){++portalStarts;portalSeconds=seconds;return !portalRefuses;}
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
for first, following in ((22, 23), (29, 30), (32, 33), (48, 49)):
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
 currentMode=ReconMode::Radar;surveyModeOwned=surveyListenOwned=false;portalStarts=portalSeconds=0;portalRefuses=false;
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
  reset();const auto oldGeneration=toolSequence;failRadioCall=failure;assert(!start(AttackMode::Beacon,true));assertRestored();
  assert(toolSequence==oldGeneration);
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
 // Actual start issues a new identity only on success, even within one clock
 // tick; the zero sentinel is skipped when the counter wraps.
 reset();toolSequence=UINT32_MAX;assert(start(AttackMode::Beacon,true)&&toolSequence==1);
 const auto firstStarted=status.started;assert(!start(AttackMode::Beacon,true)&&toolSequence==1);
 stop();assert(start(AttackMode::IBeacon,true)&&toolSequence==2&&status.started==firstStarted);stop();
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
 // A recording capture keeps its mode: the network list opens without a
 // survey switch, so nothing stops the capture or saves a mode to restore.
 reset();status.recording=true;view=WifiTools;click(22);
 assert(view==Networks&&status.recording&&currentMode==ReconMode::Radar&&!surveyModeOwned);
 // Portal START 30 SECONDS runs 30 s, refused or not, and leaves the timed
 // duration that USB 'tool seconds' and recipes set for later timed starts.
 for(bool refused:{false,true}){
  reset();seconds=5;portalRefuses=refused;click(48);assert(portalStarts==1&&portalSeconds==30&&seconds==5);
  assert(start(AttackMode::Beacon));assert(status.durationSeconds==5);stop();
 }
 puts("PASS production session lifetimes, rollover, cleanup, failures, timed defaults, portal duration, capture-safe survey and MAC-stable picker return context");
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

# Recipe endings, the prior-mode restore, the survey shortcut and capture-owned
# modes, compiled from production recon.cpp, recipes.cpp and recon_ui.cpp with
# fake radio owners, NVS and an SD writer that finalizes on request.
recipes_ns = recipes[recipes.index('namespace {'):recipes.index('String path(')] + '}\n'
run_block = function(recipes, 'if(ok){restore();previous=reconMode();')
assert 'reconStop()' not in function(recipes, 'void finish(')
# Showing the radar ends a running recipe (ui.cpp uiShow); the Modes pick goes there.
assert 'if(name=="radar")recipeStop();' in main_ui
pick = next(line for line in function(ui, 'void action(lv_event_t* e)').splitlines() if line.startswith(' if(id>=100&&'))
modes = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include "recon_recipe.h"
struct String:std::string {using std::string::string;String(const std::string& s):std::string(s){}};
uint32_t clockNow=1000;uint32_t millis(){return clockNow;}
size_t mockStrlcpy(char* out,const char* in,size_t capacity){
 const size_t length=std::strlen(in);
 if(capacity){const size_t n=std::min(length,capacity-1);std::memcpy(out,in,n);out[n]=0;}
 return length;
}
#define strlcpy mockStrlcpy
namespace dragon {
enum class ReconMode:uint8_t {Radar,Axon,Alpr,Sky,Wifi,Ble,WifiCapture,BleCapture,BleActive,Count};
inline bool validMode(unsigned m){return m<unsigned(ReconMode::Count);}
namespace tx {
enum class AttackMode {Beacon,Count};
struct AttackTarget {bool hasAp=false,hasClient=false;uint8_t bssid[6]{},client[6]{},channel=6,destinationChannel=1;char ssid[33]{};};
}
}
using dragon::ReconMode;using dragon::validMode;
uint8_t channelLock=0;int trackedContact=-1;bool radioEnabled=true;
bool nodeOwned=false,labOwned=false,portalOwned=false,missionOn=false;unsigned applies=0,portalStops=0,missionStops=0;
bool nodeBusy(){return nodeOwned;}bool wardriveBusy(){return false;}bool wardriveUploadBusy(){return false;}
bool portalActive(){return portalOwned;}bool csiActive(){return false;}bool networkActive(){return false;}bool bleLabOwnsRadio(){return labOwned;}
bool radioStandby(){return false;}void radioApplyMode(){++applies;if(!labOwned&&!portalOwned&&!nodeOwned)radioEnabled=true;}void setRadio(bool on){radioEnabled=on;}
void wardriveStop(){}void networkStop(){}void csiStop(){}void portalStop(){if(portalOwned)++portalStops;portalOwned=false;}
uint32_t missionSequence=0;
bool missionActive(){return missionOn;}bool missionStart(bool,const char*){if(missionOn)return false;missionOn=true;if(!++missionSequence)++missionSequence;return true;}void missionStop(){if(missionOn)++missionStops;missionOn=false;}
''' + function(missions, 'uint32_t missionGeneration(') + r'''
namespace dragon::toolkit {
using namespace tx;
''' + function(header, 'struct Status ') + ';\n' + function(header, 'struct Ap ') + r''';
Status status;AttackTarget target;uint16_t seconds=15,rate=10;bool captureSelected=false;Ap targetAp;
struct Prefs {unsigned saved=0;void putUChar(const char*,unsigned value){saved=value;}};
struct Card {bool accepting=false,closing=false;void stop(){accepting=false;closing=true;}bool busy()const{return accepting||closing;}};
static ReconMode mode=ReconMode::Radar;static Prefs prefs;static uint32_t modeChanges=0;static bool wifiRecording=false;
static bool captureModeOwned=false;static ReconMode capturePreviousMode=ReconMode::Radar;static uint8_t capturePreviousLock=0;
static bool captureDirty=false,captureOnCard=false,cardMedia=false;static Card cardCapture;static uint32_t captureAt=0,captureSequence=0;
void say(const char* message){strlcpy(status.message,message,sizeof(status.message));}
Ap* selected(){return target.hasAp?&targetAp:nullptr;}
static bool captureInit(bool ble,bool){captureOnCard=cardMedia;status.bytes=24;status.records=0;status.bleCapture=ble;captureAt=millis();status.recording=true;wifiRecording=!ble;captureDirty=!captureOnCard;cardCapture.accepting=captureOnCard;if(!++captureSequence)++captureSequence;return true;}
bool captureStart(bool ble,bool eapol=false);bool captureSave(){return false;}
uint32_t toolSequence=0;
bool start(AttackMode,bool continuous=false,uint16_t=0){if(status.active)return false;status.active=true;status.durationSeconds=continuous?0:seconds;status.started=millis();if(!++toolSequence)++toolSequence;return true;}
void stop(){status.active=false;}
''' + function(driver, 'static bool busy()') + '\n' + function(driver, 'uint32_t toolGeneration(') + '\n' + function(driver, 'uint32_t captureGeneration(') + '\n' + function(driver, 'bool captureStart(bool ble,bool eapol)') + '\n' + function(driver, 'void captureStop()') + r'''
}
using namespace dragon::toolkit;
''' + '\n'.join(function(driver, signature) for signature in (
    'static bool modeAvailable(', 'bool reconSetMode(', 'uint32_t reconModeChanges(', 'void reconStop(',
    'bool reconStorageBusy(', 'bool reconOwnsRadio(', 'ReconMode reconMode(')) + '\n'
# Mosaico's recipe stubs come first in recipes.cpp; the recipe engine follows them.
engine = recipes[recipes.index('#elif !defined(BOARD_RADAR_LITE)'):]
modes += recipes_ns + '\n'.join(function(engine, signature) for signature in (
    'bool recipeActive(', 'void recipeStop(', 'void recipeModeChosen(', 'void recipeLoop(')) + '\n'
modes += 'void run(const String& name){bool ok=dragon::recipe::parse(name.c_str(),name.size(),plan);assert(ok);' + run_block + '}\n'
modes += function(ui, 'enum View ') + ';\nView view=Tools,networkReturn=WifiTools;bool redraw=false;\n'
modes += 'void csiSurvey(bool){}bool radioSurveyListen(bool){return true;}\n'
modes += next(line for line in ui.splitlines() if line.startswith('bool surveyModeOwned=')) + '\n'
modes += function(ui, 'void surveyRestore(') + '\n' + function(ui, 'void change(') + '\n'
modes += 'std::string shown;void uiShow(const char* page){shown=page;if(shown=="radar")recipeStop();}\n'
modes += 'void choose(int id){' + pick + '}\n'
modes += 'void survey(){switch(22){' + action[action.index('case 22:'):action.index('case 23:')] + '}}\n'
modes += r'''
std::string message(){return result;}
void loop(unsigned times=1){while(times--){recipeLoop();clockNow+=10;}}
void reset(){
 recipeStop();status=Status{};target=AttackTarget{};seconds=15;rate=10;captureSelected=false;
 mode=ReconMode::Radar;prefs.saved=0;captureModeOwned=captureDirty=captureOnCard=cardMedia=false;cardCapture=Card{};
 channelLock=0;nodeOwned=labOwned=portalOwned=missionOn=false;portalStops=missionStops=0;restoring=false;
 surveyModeOwned=surveyListenOwned=false;view=Tools;radioEnabled=true;shown.clear();
}
void finalizeCard(){cardCapture.closing=false;status.saving=false;}
int main(){
 // A portal started during a WAIT ends the recipe but keeps running. The
 // prior mode returns when the portal releases the radio, not before.
 reset();run("MODE 4\nWAIT 300\n");loop(2);assert(recipeActive()&&mode==ReconMode::Wifi&&prefs.saved==4);
 portalOwned=true;loop();assert(!recipeActive()&&portalOwned&&!portalStops);
 assert(message()=="Another radio mode started; radio mode restores when the radio is free"&&mode==ReconMode::Wifi);
 portalOwned=false;loop();assert(mode==ReconMode::Radar&&prefs.saved==0);
 assert(message()=="Another radio mode started; radio mode restored");
 // A continuous test and a session started during the recipe outlive its completion.
 reset();channelLock=3;run("WAIT 1\n");loop();assert(start(dragon::tx::AttackMode::Beacon,true)&&missionStart(false,"user"));
 clockNow+=1000;loop();assert(!recipeActive()&&status.active&&missionOn&&!missionStops);
 assert(message()=="Completed; radio mode restores when the radio is free");
 stop();loop();assert(message()=="Completed; radio mode restored"&&channelLock==3);
 // The recipe's own test, capture and session are ended by Stop, and a
 // timed test it waits for is never mistaken for a test started later.
 reset();run("MISSION WIFI\nCAPTURE WIFI\nTOOL 0 5 10\nWAIT 60\n");loop(3);
 assert(missionOn&&status.recording&&status.active&&mode==ReconMode::WifiCapture);
 recipeStop();assert(!missionOn&&!status.recording&&!status.active&&missionStops==1&&mode==ReconMode::Radar);
 assert(message()=="Stopped; radio mode restored");
 reset();run("TOOL 0 5 10\nWAIT 60\n");loop();assert(status.active);stop();clockNow+=5;
 assert(start(dragon::tx::AttackMode::Beacon,true));loop();assert(recipeActive()&&status.active);
 recipeStop();assert(status.active&&message()=="Stopped; radio mode restores when the radio is free");stop();loop();
 // An SD capture still finalizing blocks the restore; the result says so
 // until the file closes, then the prior mode and NVS value return.
 reset();cardMedia=true;run("MODE 4\nCAPTURE WIFI\nWAIT 60\n");loop(3);assert(status.recording&&captureOnCard);
 clockNow+=60000;loop();assert(!recipeActive()&&status.saving&&mode==ReconMode::Wifi&&prefs.saved==4);
 assert(message()=="Completed; radio mode restores when the radio is free");loop(3);assert(mode==ReconMode::Wifi);
 finalizeCard();loop();assert(mode==ReconMode::Radar&&prefs.saved==0&&message()=="Completed; radio mode restored"&&radioEnabled);
 // A radar paused while the restore waits stays paused once the mode returns.
 reset();cardMedia=true;run("MODE 4\nCAPTURE WIFI\nWAIT 60\n");loop(3);clockNow+=60000;loop();assert(!recipeActive()&&status.saving);
 setRadio(false);loop();assert(mode==ReconMode::Wifi);finalizeCard();loop();
 assert(mode==ReconMode::Radar&&prefs.saved==0&&!radioEnabled&&message()=="Completed; radio mode restored");
 // A restore that happens at once re-applies the mode and its radar, as before.
 reset();run("MODE 4\nWAIT 60\n");loop(2);setRadio(false);recipeStop();assert(mode==ReconMode::Radar&&radioEnabled);
 // BLE Lab taking the radio is restored after it releases it.
 reset();run("MODE 5\nWAIT 300\n");loop(2);labOwned=true;loop();assert(!recipeActive()&&mode==ReconMode::Ble);
 labOwned=false;loop();assert(mode==ReconMode::Radar&&message()=="Another radio mode started; radio mode restored");
 // A RAM capture started during the recipe keeps recording. Home then ends
 // it and the prior mode returns; a mode chosen instead is kept.
 for(bool chooseMode:{false,true}){
  reset();run("MODE 4\nWAIT 60\n");loop(2);assert(captureStart(false)&&mode==ReconMode::WifiCapture);
  clockNow+=60000;loop();assert(!recipeActive()&&status.recording&&mode==ReconMode::WifiCapture);
  assert(message()=="Completed; radio mode restores when the radio is free");
  if(chooseMode){assert(reconSetMode(ReconMode::Ble));loop();assert(mode==ReconMode::Ble&&prefs.saved==5);
   assert(message()=="Completed; another mode was chosen; not restored");}
  else{reconStop();assert(mode==ReconMode::Wifi);loop();assert(mode==ReconMode::Radar&&prefs.saved==0&&message()=="Completed; radio mode restored");}
  loop(3);assert(!restoring);
 }
 // A mode picked in Modes ends the recipe and is kept: the recipe's restore
 // never replaces it. A RAM capture the recipe owns ends with the pick.
 for(bool capture:{false,true}){
  reset();run(capture?"MODE 4\nCAPTURE WIFI\nWAIT 300\n":"MODE 4\nWAIT 300\n");loop(capture?3:2);assert(recipeActive()&&status.recording==capture);
  choose(100+unsigned(ReconMode::Ble));assert(shown=="radar"&&!recipeActive()&&!status.recording&&mode==ReconMode::Ble&&prefs.saved==5);
  assert(message()=="Stopped; another mode was chosen; not restored");loop(3);assert(mode==ReconMode::Ble&&prefs.saved==5&&!restoring);
 }
 // Picking the recording capture's own mode changes nothing, so leaving for
 // the radar ends the recipe with the usual restore.
 reset();run("MODE 4\nCAPTURE WIFI\nWAIT 300\n");loop(3);choose(100+unsigned(ReconMode::WifiCapture));
 assert(shown=="radar"&&!recipeActive()&&!status.recording&&mode==ReconMode::Radar&&prefs.saved==0&&message()=="Stopped; radio mode restored");
 // A pick refused while the recipe's test holds the radio leaves the recipe running.
 reset();run("TOOL 0 5 10\nWAIT 60\n");loop();choose(100+unsigned(ReconMode::Ble));
 assert(shown.empty()&&recipeActive()&&status.active&&mode==ReconMode::Radar);recipeStop();
 // Re-selecting the recording capture's own mode keeps its AP channel lock
 // and the saved mode; another mode still ends the capture.
 reset();captureSelected=true;target.hasAp=true;target.channel=11;targetAp.used=true;targetAp.channel=11;targetAp.seen=clockNow;
 assert(captureStart(false)&&channelLock==11&&mode==ReconMode::WifiCapture);const uint32_t chosen=reconModeChanges();
 assert(reconSetMode(ReconMode::WifiCapture)&&status.recording&&channelLock==11&&prefs.saved==0&&reconModeChanges()==chosen);
 captureStop();assert(mode==ReconMode::Radar&&channelLock==0&&prefs.saved==0);
 captureDirty=false;assert(captureStart(false)&&reconSetMode(ReconMode::Wifi)&&!status.recording&&mode==ReconMode::Wifi&&prefs.saved==4);
 // Survey / select network leaves a RAM capture recording in its own mode
 // and never saves the capture mode as the mode to return to.
 reset();assert(captureStart(false));view=Tools;survey();
 assert(view==Networks&&status.recording&&mode==ReconMode::WifiCapture&&!surveyModeOwned&&prefs.saved==0);
 change(WifiTools);assert(status.recording&&mode==ReconMode::WifiCapture);captureStop();
 assert(mode==ReconMode::Radar&&prefs.saved==0);
 reset();view=Tools;survey();assert(view==Networks&&mode==ReconMode::Wifi&&surveyModeOwned&&surveyPrevious==ReconMode::Radar);
 change(WifiTools);assert(mode==ReconMode::Radar&&prefs.saved==0&&!surveyModeOwned);
 // Serial commands may stop and replace a capture/session without a loop or
 // clock tick between them. Cleanup must retain that replacement, whether it
 // runs immediately from Stop or after the recipe reaches its WAIT deadline.
 for(bool complete:{false,true}){
  reset();run("TOOL 0 5 10\n");recipeLoop();assert(recipeActive()&&status.active);
  const auto oldTool=toolGeneration(),toolTime=status.started;
  stop();assert(start(dragon::tx::AttackMode::Beacon,true)); // UI exit, then queued USB Start.
  assert(status.started==toolTime&&toolGeneration()!=oldTool);
  if(complete){clockNow+=5000;recipeLoop();}else recipeStop();
  assert(!recipeActive()&&status.active);stop();recipeLoop();

  reset();run("MISSION WIFI\nWAIT 60\n");recipeLoop();recipeLoop();assert(recipeActive()&&missionOn);
  const auto oldMission=missionGeneration(),sameTime=clockNow;
  assert(!missionStart(false,"busy")&&missionGeneration()==oldMission);
  missionStop();assert(missionStart(false,"manual-replacement"));
  assert(clockNow==sameTime&&missionGeneration()!=oldMission);
  const auto stopped=missionStops;
  if(complete){clockNow+=60000;recipeLoop();}else recipeStop();
  assert(!recipeActive()&&missionOn&&missionStops==stopped);missionStop();

  reset();run("CAPTURE WIFI\nWAIT 60\n");recipeLoop();recipeLoop();assert(recipeActive()&&status.recording);
  const auto oldCapture=captureGeneration(),captureTime=clockNow;
  assert(!captureStart(true)&&captureGeneration()==oldCapture);
  captureStop();captureDirty=false; // The explicit stopped-RAM Discard command.
  assert(captureStart(true)&&clockNow==captureTime&&captureGeneration()!=oldCapture);
  if(complete){clockNow+=60000;recipeLoop();}else recipeStop();
  assert(!recipeActive()&&status.recording&&status.bleCapture&&mode==ReconMode::BleCapture);
  captureStop();captureDirty=false;recipeLoop();
 }
 puts("PASS recipe endings keep foreign sessions, report and retry the mode restore, keep a Modes pick and a paused radar, capture-owned mode reselect and survey");
}
'''
(work / 'modes.cpp').write_text(modes, encoding='utf-8')
quiet = ['-Wall', '-Wextra', '-Wno-format', '-Wno-misleading-indentation', '-Wno-parentheses', '-Wno-sign-compare']
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', *quiet, '-I'+str(root/'firmware/include'), str(work / 'modes.cpp'), '-o', str(work / 'modes.exe')], check=True)
subprocess.run([str(work / 'modes.exe')], check=True)

# A capture save or SD finalization pauses Wi-Fi analysis, but a running
# session keeps logging the frames heard meanwhile (production reconWifi).
# Whole lines up to reconBle: Mosaico's #ifdef alternatives unbalance a brace count.
wifi_driver = driver[driver.index('void reconWifi('):driver.index('\nvoid reconBle(')]
wifi = r'''
#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstddef>
#include <algorithm>
uint32_t clockNow=1000;uint32_t millis(){return clockNow;}
size_t mockStrlcpy(char* out,const char* in,size_t capacity){
 const size_t length=std::strlen(in);
 if(capacity){const size_t n=std::min(length,capacity-1);std::memcpy(out,in,n);out[n]=0;}
 return length;
}
#define strlcpy mockStrlcpy
namespace dragon {
struct WifiFrame {bool valid=false,eapol=false,beacon=false;uint8_t security=0;char name[33]{};};
WifiFrame parseWifi(const uint8_t* p,size_t n){WifiFrame f;f.valid=n>=24;f.beacon=f.valid&&p[0]==0x80;return f;}
namespace analysis {
enum class Filter {All};struct Probe {};
struct Counters {unsigned frames=0;void observe(const uint8_t*,size_t,const WifiFrame&){++frames;}};
void observeProbe(Probe*,unsigned,const WifiFrame&,int,uint8_t,uint32_t){}bool accepts(Filter,const WifiFrame&){return true;}
}
namespace tx {enum class AttackMode {Beacon,SaeCommit,Count};struct AttackTarget {uint8_t bssid[6]{};};}
}
unsigned sessionFrames=0;void missionWifi(const dragon::WifiFrame& f,const uint8_t*,size_t,int,uint8_t){if(f.valid)++sessionFrames;}
namespace dragon::toolkit {
using namespace tx;
''' + function(header, 'struct Status ') + ';\n' + function(header, 'struct Ap ') + ';\n' + function(header, 'struct Client ') + r''';
constexpr unsigned ApCapacity=4,ClientCapacity=4;Ap apStorage[ApCapacity];Ap* aps=apStorage;Client clientStorage[ClientCapacity];Client* clients=clientStorage;
Status status;analysis::Counters counters;analysis::Probe* probes=nullptr;AttackTarget running;
analysis::Filter recordingFilter=analysis::Filter::All;bool recordingSelected=false,captureEapol=false;
uint8_t recordingAp[6]{},saeClient[6]{},token[128]{};size_t tokenSize=0;unsigned appended=0;
bool targetsFrame(const uint8_t*,size_t,const uint8_t*){return false;}size_t saeChallenge(const uint8_t*,size_t,const uint8_t*,const uint8_t*,uint8_t*,size_t){return 0;}
size_t pcapRecord(uint8_t*,size_t,const uint8_t*,size_t,size_t,uint64_t,int,uint8_t){return 16;}bool appendCapture(const uint8_t*,size_t){++appended;return true;}
bool beaconValid(const uint8_t*,size_t){return true;}bool unicastAddress(const uint8_t*){return true;}
uint8_t beaconChannel(const uint8_t*,size_t,uint8_t channel){return channel;}bool stationPair(const uint8_t*,size_t,uint8_t*,uint8_t*){return false;}
}
using namespace dragon;using namespace dragon::tx;using namespace dragon::toolkit;
''' + wifi_driver + r'''
int main(){
 uint8_t beacon[64]{0x80};beacon[10]=2;
 status.saving=true;for(unsigned i=0;i<3;++i)reconWifi(beacon,sizeof(beacon),sizeof(beacon),0,-50,6);
 assert(sessionFrames==3&&counters.frames==0&&!aps[0].used);
 status.saving=false;reconWifi(beacon,sizeof(beacon),sizeof(beacon),0,-50,6);
 assert(sessionFrames==4&&counters.frames==1&&aps[0].used&&!appended);
}
'''
(work / 'wifi.cpp').write_text(wifi, encoding='utf-8')
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', *quiet, str(work / 'wifi.cpp'), '-o', str(work / 'wifi.exe')], check=True)
subprocess.run([str(work / 'wifi.exe')], check=True)
print('PASS Wi-Fi session frames continue through a capture save or SD finalization')

# A short storage write keeps the bytes it reported; the retry appends only the
# remainder, so RCN1/PRB1/REL1 records stay aligned (production missions.cpp).
missions = (root / 'firmware/src/missions.cpp').read_text(encoding='utf-8')
session_code = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "mission_format.h"
struct String:std::string {using std::string::string;String(const std::string& s):std::string(s){}};
size_t mockStrlcpy(char* out,const char* in,size_t capacity){
 const size_t length=std::strlen(in);
 if(capacity){const size_t n=std::min(length,capacity-1);std::memcpy(out,in,n);out[n]=0;}
 return length;
}
#define strlcpy mockStrlcpy
constexpr int FILE_APPEND=1;
std::map<std::string,std::string> disk;std::vector<size_t> accepted; // bytes each next write accepts
struct File {
 std::string* data=nullptr;explicit operator bool()const{return data;}
 size_t write(const uint8_t* p,size_t n){size_t k=n;if(!accepted.empty()){k=std::min(n,accepted.front());accepted.erase(accepted.begin());}data->append((const char*)p,k);return k;}
 void flush(){}void close(){}
};
struct Storage {File open(const String& path,int){return File{&disk[path]};}} storage;
Storage* bleLabStorage(){return &storage;}bool bleLabStorageSpace(size_t){return true;}
using namespace dragon::mission;
constexpr unsigned MaxSeen=512,MaxRelations=128;constexpr const char* missionsRoot="/missions";
size_t sessionLimit(){return 1024*1024;}bool manifest(){return true;}
'''
session_code += missions[missions.index('struct Buffer {'):missions.index('const char* files[]')]
session_code += next(line for line in missions.splitlines() if line.startswith('const char* files[]')) + '\n'
for signature in ('String directory(const char* name)', 'String directory(const String& name)', 'bool append(', 'bool flush(', 'void finish('):
    session_code += function(missions, signature) + '\n'
session_code += r'''
int main(){
 session=new Session();session->active=true;strlcpy(session->name,"s1",sizeof(session->name));
 std::string expected;uint8_t mac[6]={2,3,4,5,6,7},record[ObservationSize];
 for(unsigned i=0;i<5;++i){observation(record,i*100,mac,-60,6,'a');assert(append(0,record,sizeof(record)));expected.append((const char*)record,sizeof(record));}
 accepted={30};assert(!flush(0));assert(disk["/missions/s1/obs.rlog"]==expected.substr(0,30)&&session->buffers[0].size==expected.size()-30);
 accepted={0};assert(!flush(0)&&disk["/missions/s1/obs.rlog"].size()==30);
 accepted={10};finish("Stopped by user");
 assert(disk["/missions/s1/obs.rlog"]==expected.substr(0,40)&&!strcmp(session->reason,"Storage write failed"));
 session->active=true;assert(flush(0)&&disk["/missions/s1/obs.rlog"]==expected&&!session->buffers[0].size);
 assert(disk["/missions/s1/obs.rlog"].size()%ObservationSize==0);
}
'''
(work / 'sessions.cpp').write_text(session_code, encoding='utf-8')
subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', *quiet, '-I'+str(root/'firmware/include'), str(work / 'sessions.cpp'), '-o', str(work / 'sessions.exe')], check=True)
subprocess.run([str(work / 'sessions.exe')], check=True)
print('PASS session logs retry only the unwritten remainder after a short write')

# Exercise identity allocation in the real creation paths, including failed
# I/O, same-clock replacements and the native passive-only branches. Recipe
# ownership above uses fake I/O; these checks ensure those fakes agree with
# production about when an identity is issued.
identity = r'''
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
using String=std::string;
using std::memcpy;using std::memset;using std::strlen;
size_t strlcpy(char* out,const char* in,size_t capacity){size_t n=strlen(in);if(capacity){size_t used=std::min(n,capacity-1);memcpy(out,in,used);out[used]=0;}return n;}
uint32_t clockNow=1000;uint32_t millis(){return clockNow;}
bool storage=true,memory=true,writeOk=true,manifestOk=true,onCard=false,cardOk=true,p4Ok=true;
bool radioEnabled=true;constexpr unsigned MaxSessions=32;constexpr int FILE_WRITE=1;
struct File {bool valid=false;operator bool()const{return valid;}File openNextFile(){return {};}bool isDirectory(){return false;}void close(){}size_t write(const uint8_t*,size_t n){return writeOk?n:0;}};
struct FS {File open(const String&,int=0){return {true};}bool mkdir(const String&){return true;}bool exists(const String&){return false;}}fs;
FS* bleLabStorage(){return storage?&fs:nullptr;}bool bleLabStorageSpace(size_t){return true;}bool bleLabStorageOnCard(){return onCard;}
bool safe(const char*){return true;}bool bleLabOwnsRadio(){return false;}bool reconOwnsRadio(){return false;}bool reconStorageBusy(){return false;}
String directory(const char* name){return String("/missions/")+name;}
void* ps_calloc(size_t n,size_t size){return memory?calloc(n,size):nullptr;}
uint8_t captureData[4096];void* ps_malloc(size_t){return memory?captureData:nullptr;}
struct Session {uint32_t start=0,lastFlush=0,lastManifest=0;size_t bytes=0;bool active=false,ble=false;char name[33]{},reason[64]{};}*session=nullptr;
uint32_t missionSequence=0,captureSequence=0;
const char* files[]={"a","b","c"};const char* headers[]={"aaaa","bbbb","cccc"};
bool manifest(){return manifestOk;}
bool p4StartSession(bool,const char*){return p4Ok;}
struct Status {size_t bytes=0;unsigned records=0;bool bleCapture=false,recording=false;}status;
bool captureDirty=false,captureOnCard=false,captureEapol=false,recordingSelected=false,captureSelected=false,wifiRecording=false;
uint8_t* capture=nullptr;uint8_t recordingAp[6]{};struct {uint8_t bssid[6]{};}target;
unsigned recordingFilter=0,captureFilter=0;constexpr size_t CaptureCapacity=sizeof(captureData);uint32_t captureAt=0;
struct Card {const char* message="card refused";bool begin(const char*,const char*,const char*,const void*,size_t){return cardOk;}}cardCapture;
void say(const char*){}void pcapHeader(uint8_t* out){memset(out,0,24);}
'''
identity += '\n'.join(function(missions, signature) for signature in (
    'bool missionActive(', 'uint32_t missionGeneration(', 'bool missionStart(')) + '\n'
identity += function(driver, 'static bool captureInit(') + '\n' + function(driver, 'uint32_t captureGeneration(')
identity += r'''
int main(){
#if defined(BOARD_WAVESHARE_P4_KNOB)
 p4Ok=false;assert(!missionStart(false,"failed")&&!missionGeneration());
 p4Ok=true;assert(missionStart(false,"first")&&missionGeneration()==1);
 assert(missionStart(false,"replacement")&&missionGeneration()==2&&clockNow==1000);
 missionSequence=UINT32_MAX;assert(missionStart(false,"wrap")&&missionGeneration()==1);
#elif BOARD_RADIO_AP_SURVEY_ONLY
 assert(!missionStart(false,"refused")&&!missionGeneration());
 assert(!captureInit(false,false)&&!captureGeneration());return 0;
#else
 storage=false;assert(!missionStart(false,"no-storage")&&!missionGeneration());storage=true;
 memory=false;assert(!missionStart(false,"no-memory")&&!missionGeneration());memory=true;
 writeOk=false;assert(!missionStart(false,"short-write")&&!missionGeneration()&&!missionActive());writeOk=true;
 manifestOk=false;assert(!missionStart(false,"manifest-failed")&&!missionGeneration()&&!missionActive());manifestOk=true;
 assert(missionStart(false,"first")&&missionGeneration()==1&&missionActive());
 assert(!missionStart(false,"busy")&&missionGeneration()==1);
 session->active=false;assert(missionStart(true,"replacement")&&missionGeneration()==2&&clockNow==1000);
 session->active=false;missionSequence=UINT32_MAX;assert(missionStart(false,"wrap")&&missionGeneration()==1);
#endif
 memory=false;assert(!captureInit(false,false)&&!captureGeneration()&&!status.recording);memory=true;
 onCard=true;cardOk=false;assert(!captureInit(false,false)&&!captureGeneration()&&!status.recording);cardOk=true;
 assert(captureInit(false,false)&&captureGeneration()==1&&status.recording);
 status.recording=false;onCard=false;assert(captureInit(true,false)&&captureGeneration()==2&&clockNow==1000);
 status.recording=false;assert(!captureInit(false,false)&&captureGeneration()==2); // Unsaved RAM capture.
 captureDirty=false;captureSequence=UINT32_MAX;assert(captureInit(false,false)&&captureGeneration()==1);
 free(session);
}
'''
(work / 'identities.cpp').write_text(identity, encoding='utf-8')
for profile, defines in (
    ('main', []), ('p4', ['-DBOARD_WAVESHARE_P4_KNOB=1']),
    ('survey', ['-DBOARD_RADIO_AP_SURVEY_ONLY=1']),
):
    exe = work / f'identities-{profile}.exe'
    subprocess.run(compiler + ['-std=c++17', '-UNDEBUG', *quiet, *defines, str(work / 'identities.cpp'), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('PASS actual capture/session identities: failed creation, same-clock replacement, rollover and passive capability gates')
