"""Run the actual Watcher and P4 Knob sleep/power-off code with scripted failures.

Both boards close SD storage before they sleep or power off, which turns SD
event logging off. A sleep or power-off that is refused after that point must
leave logging as the user had it. A refused P4 PWR-hold sleep (ui.cpp) must
leave the radar as the user asked for it.
"""
from pathlib import Path
import argparse, subprocess, sys
root=Path(__file__).resolve().parents[1];work=root/'.work/watcher-power';work.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--cxx');args=p.parse_args()
compiler=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
def function(text,signature):
 start=text.index(signature);opening=text.index('{',start);depth=1;i=opening+1
 while depth:
  depth+=(text[i]=='{')-(text[i]=='}');i+=1
 return text[start:i]
watcher=(root/'firmware/src/board_watcher.cpp').read_text()
knob=(root/'firmware/src/board_waveshare_p4_knob.cpp').read_text()
ui=(root/'firmware/src/ui.cpp').read_text()
common=r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
struct Slept{};struct Restarted{};
bool loggingEnabled=false,closeOk=true;unsigned closes=0,persists=0;
bool watcherCloseStorage(){if(!closeOk)return false;++closes;loggingEnabled=false;return true;}
void visitsPersist(){++persists;}
void audioStop(){}void delay(unsigned){}
bool reconRecording(){return false;}bool reconStorageBusy(){return false;}bool wardriveBusy(){return false;}bool nodeBusy(){return false;}
struct {template<class... T>void printf(const char*,T...){}void println(const char*){}void flush(){}} Serial;
void esp_deep_sleep_start(){throw Slept{};}
'''
watcher_source=common+r'''
constexpr int pdTRUE=1,GPIO_NUM_2=2;constexpr unsigned pdMS_TO_TICKS(unsigned n){return n;}
int busMutex=1,inputTask=1,touchTask=1;int* inputTaskHandle=&inputTask;int* touchTaskHandle=&touchTask;
bool takeOk=true;int writeFailures=0;unsigned suspended=0,resumed=0,timerWakeups=0;uint16_t outputs=0x8700;
int xSemaphoreTake(int m,unsigned){assert(m==1);return takeOk?pdTRUE:0;}void xSemaphoreGive(int){}
void vTaskSuspend(int*){++suspended;}void vTaskResume(int*){++resumed;}
bool writeWord(uint8_t reg,uint16_t){assert(reg==2);if(writeFailures){--writeFailures;return false;}return true;}
void ledcWrite(int,int){}bool sampleInputs(){return true;}
void esp_sleep_enable_ext0_wakeup(int,int){}void rtc_gpio_pullup_en(int){}void rtc_gpio_pulldown_dis(int){}
void esp_sleep_enable_timer_wakeup(uint64_t){++timerWakeups;}
'''+'\n'.join(function(watcher,s) for s in ['void watcherAudioPower(bool on)','bool watcherPowerOff()','bool watcherSleep(unsigned seconds)'])+r'''
void reset(bool logging){loggingEnabled=logging;closeOk=takeOk=true;writeFailures=0;closes=persists=suspended=resumed=timerWakeups=0;}
bool slept(unsigned seconds){try{watcherSleep(seconds);}catch(const Slept&){return true;}return false;}
int main(){
 // The bus mutex or the expander write fails after storage closed: logging is back on.
 reset(true);takeOk=false;assert(!slept(0)&&closes==1&&loggingEnabled&&!suspended);
 reset(true);writeFailures=1;assert(!slept(0)&&closes==1&&loggingEnabled&&suspended==2&&resumed==2);
 // Logging that was off stays off; storage that could not close changes nothing.
 reset(false);writeFailures=1;assert(!slept(0)&&!loggingEnabled);
 reset(true);closeOk=false;assert(!slept(0)&&!closes&&loggingEnabled);
 // A sleep that happens closes storage first and saves the visit ledger.
 reset(true);assert(slept(60)&&closes==1&&persists==1&&timerWakeups==1);
 // Power-off that external power or the expander refuses restores logging too.
 reset(true);assert(!watcherPowerOff()&&closes==1&&loggingEnabled);
 reset(true);writeFailures=1;assert(!watcherPowerOff()&&loggingEnabled);
 puts("PASS Watcher sleep/power-off refused after closing storage keeps SD event logging");
}
'''
knob_source=common+r'''
#include <cstddef>
enum gpio_num_t{};enum {ESP_OK=0,ESP_EXT1_WAKEUP_ANY_HIGH=1,ESP_SLEEP_WAKEUP_ALL=0,HIGH=1,PWR_KEY_PIN=2,TP_INT=3,HAPTIC_IN1_PIN=4,HAPTIC_IN2_PIN=5,AUDIO_MUTE_PIN=6};
const uint8_t knobPins[]={7,8};bool touchReady=true,powerReady=true,coprocOk=true;int ext1Result=ESP_OK,timerResult=ESP_OK;unsigned disables=0,shutdowns=0;
bool p4CoprocBusy(){return false;}bool voiceRecording(){return false;}bool usbDriveOn(){return false;}int digitalRead(int){return 0;}
void missionStop(){}bool missionActive(){return false;}bool voiceShutdown(unsigned){return true;}void audioSave(){}
int esp_sleep_enable_ext1_wakeup_io(uint64_t mask,int mode){assert(mask==1ULL<<PWR_KEY_PIN&&mode==ESP_EXT1_WAKEUP_ANY_HIGH);return ext1Result;}
int esp_sleep_enable_timer_wakeup(uint64_t){return timerResult;}void esp_sleep_disable_wakeup_source(int){++disables;}
bool p4CoprocSleep(){return coprocOk;}
void codecQuiet(){}void detachInterrupt(int){}struct {void sleep(){}} touch;void motorPins(bool,bool){}void gpio_hold_en(gpio_num_t){}
void panelSleep(){}unsigned long wallTime(){return 0;}
struct {void shutdown(){++shutdowns;}} power;void esp_restart(){throw Restarted{};}
'''+'\n'.join(function(knob,s) for s in ['bool p4KnobSleep(unsigned seconds)','bool p4KnobPowerOff()'])+r'''
void reset(bool logging){loggingEnabled=logging;closeOk=coprocOk=true;ext1Result=timerResult=ESP_OK;closes=persists=disables=shutdowns=0;}
bool slept(unsigned seconds){try{p4KnobSleep(seconds);}catch(const Slept&){return true;}return false;}
int main(){
 // The radio chip does not park, or a wake source cannot be armed, after storage closed.
 reset(true);coprocOk=false;assert(!slept(0)&&closes==1&&loggingEnabled&&disables==1);
 reset(true);ext1Result=-1;assert(!slept(0)&&closes==1&&loggingEnabled);
 reset(true);timerResult=-1;assert(!slept(30)&&closes==1&&loggingEnabled&&disables==1);
 reset(false);coprocOk=false;assert(!slept(0)&&!loggingEnabled);
 reset(true);closeOk=false;assert(!slept(0)&&!closes&&loggingEnabled);
 reset(true);assert(slept(30)&&closes==1&&persists==1);
 // Power-off refused by the radio chip keeps logging; one kept on by USB restarts.
 reset(true);coprocOk=false;assert(!p4KnobPowerOff()&&closes==1&&loggingEnabled&&!shutdowns);
 reset(true);bool restarted=false;try{p4KnobPowerOff();}catch(const Restarted&){restarted=true;}assert(restarted&&shutdowns==1);
 puts("PASS P4 Knob sleep/power-off refused after closing storage keeps SD event logging");
}
'''
# The P4 PWR-hold sleep (ui.cpp) with the P4 radio as radio.cpp builds it: a
# clock page's standby pauses radioEnabled but keeps the radar as asked for. A
# refused sleep puts back that request, so leaving the clock resumes the radar.
ui_source=r'''
#include <cassert>
#include <cstdio>
#include <cstring>
enum Page{Radar,Clock};Page page=Clock,pending=Clock;unsigned long lastInteraction=0;unsigned long millis(){return 1;}
bool nodeKey(const char*,bool=false){return false;}bool uiSideKeyModalOpen(){return false;}
struct {bool running=false;} stopwatch;enum class AudioMode{Idle,Recording};struct {AudioMode mode=AudioMode::Idle;} audio;auto audioStatus(){return audio;}
bool reconRecording(){return false;}bool reconStorageBusy(){return false;}bool reconOwnsRadio(){return false;}bool bleLabOwnsRadio(){return false;}
bool missionActive(){return false;}bool wardriveBusy(){return false;}bool wardriveUploadBusy(){return false;}
void badusbStop(){}void recipeStop(){}void reconStop(){}void bleLabStop(){}void audioStop(){}
bool standby=false,requested=true,radioEnabled=true,sleepOk=false;unsigned sleeps=0;
bool p4RadarWanted(){return requested;}
void setRadio(bool on){requested=on;radioEnabled=requested&&!standby;}
void setRadioStandby(bool on){standby=on;setRadio(requested);}
bool p4KnobSleep(unsigned){++sleeps;return sleepOk;}
struct lv_obj_t{};lv_obj_t screen;lv_obj_t* root=&screen;const char* dialog=nullptr;int S(int n){return n;}
lv_obj_t* uiMessageBox(lv_obj_t*,const char* title,const char*,const char**,bool){dialog=title;return &screen;}
void lv_obj_set_width(lv_obj_t*,int){}void lv_obj_center(lv_obj_t*){}
'''+function(ui,'void uiAmoled175cSleep(unsigned seconds)')+r'''
int main(){
 // The radio chip is still starting or does not park: sleep is refused on Clock.
 setRadioStandby(true);assert(requested&&!radioEnabled);
 uiAmoled175cSleep(0);assert(sleeps==1&&!strcmp(dialog,"SLEEP UNAVAILABLE")&&requested&&!radioEnabled);
 setRadioStandby(false);assert(radioEnabled);
 // A radar the user paused stays paused; off the clock the radar comes back.
 setRadio(false);setRadioStandby(true);uiAmoled175cSleep(0);setRadioStandby(false);assert(!requested&&!radioEnabled);
 setRadio(true);uiAmoled175cSleep(0);assert(requested&&radioEnabled&&sleeps==3);
 puts("PASS P4 Knob refused PWR-hold sleep keeps the radar as asked for through clock standby");
}
'''
for name,source,flags in (('watcher',watcher_source,[]),('p4_knob',knob_source,[]),('p4_ui_sleep',ui_source,['-DBOARD_WAVESHARE_P4_KNOB'])):
 cpp=work/(name+'.cpp');cpp.write_text(source);exe=work/(name+'.exe')
 subprocess.run(compiler+['-std=c++17','-O1','-UNDEBUG',*flags,str(cpp),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
