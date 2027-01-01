"""Exercise production scan-policy application with fake radio ownership/I/O."""
import argparse
from pathlib import Path
import subprocess
import sys

parser=argparse.ArgumentParser()
parser.add_argument('--cxx')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
work=root/'.work'/'ble-scan-policy'
work.mkdir(parents=True,exist_ok=True)
driver=(root/'firmware/src/radio.cpp').read_text(encoding='utf-8')

def function(signature, source=driver):
    start=source.index(signature)
    brace=source.index('{',start)
    depth,end=1,brace+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}')
        end+=1
    return source[start:end]

source=r'''
#include "recon_modes.h"
#include <cassert>
#include <cstdio>
#include <vector>
using dragon::ReconMode;
bool activeBle=false,radioEnabled=true,labOwned=false,reconOwned=false;
int scannerStorage=0;int* scanner=&scannerStorage;
ReconMode mode=ReconMode::Radar;
std::vector<bool> transitions,configurations;
unsigned saves=0;
bool bleLabOwnsRadio(){return labOwned;}
bool reconOwnsRadio(){return reconOwned;}
ReconMode reconMode(){return mode;}
void detectorSave(){++saves;}
void setRadio(bool on){radioEnabled=on;transitions.push_back(on);}
enum class ScanAction {Configure};
void scanCommand(ScanAction,unsigned,bool active){configurations.push_back(active);}
''' + function('void setActiveBle(bool enabled)')+'\n'+function('void radioApplyMode(){')+r'''
int main(){
 static_assert(unsigned(ReconMode::Radar)==0&&unsigned(ReconMode::Ble)==5&&unsigned(ReconMode::BleCapture)==7);
 static_assert(sizeof(dragon::reconModes)/sizeof(dragon::reconModes[0])==unsigned(ReconMode::Count));
 for(unsigned i=0;i<unsigned(ReconMode::Count);++i){
   mode=ReconMode(i);
   for(bool preference:{false,true}){
     activeBle=preference;configurations.clear();transitions.clear();radioApplyMode();
     const bool expected=mode==ReconMode::BleActive||(mode==ReconMode::Radar&&preference);
     assert(configurations.size()==1&&configurations[0]==expected);
     assert((transitions==std::vector<bool>{false,true}));
   }
 }
 // An active-survey mode is explicit; changing the Radar preference cannot
 // accidentally convert it, or a passive survey/capture, to a different policy.
 for(ReconMode selected:{ReconMode::BleActive,ReconMode::Ble,ReconMode::BleCapture}){
   mode=selected;
   for(bool listening:{false,true})for(bool preference:{false,true}){
     radioEnabled=listening;configurations.clear();transitions.clear();
     setActiveBle(preference);
     assert(activeBle==preference&&radioEnabled==listening);
     assert(configurations.size()==1&&configurations[0]==(selected==ReconMode::BleActive));
   }
 }
 // Neither entry point may take the radio from another operation.
 for(bool lab:{false,true}){
   labOwned=lab;reconOwned=!lab;configurations.clear();transitions.clear();
   unsigned before=saves;bool previous=activeBle;
   setActiveBle(!previous);radioApplyMode();
   assert(configurations.empty()&&transitions.empty()&&saves==before&&activeBle==previous);
 }
 labOwned=reconOwned=false;scanner=nullptr;configurations.clear();transitions.clear();
 setActiveBle(true);assert(configurations.empty()&&transitions.empty());
 // Bluetooth down: no scan setup, but the Wi-Fi radar still takes the new mode.
 radioApplyMode();assert(configurations.empty()&&(transitions==std::vector<bool>{false,true}));
 assert(dragon::reconModes[unsigned(ReconMode::BleActive)].radio==2);
 assert(dragon::modeAccepts(ReconMode::BleActive,dragon::Family::Ble,true));
 assert(!dragon::modeAccepts(ReconMode::BleActive,dragon::Family::Wifi,false));
 assert(!dragon::validMode(unsigned(ReconMode::Count)));
 puts("PASS BLE scan policy: explicit active survey, passive capture, saved IDs and radio ownership");
}
'''
cpp=work/'test.cpp';cpp.write_text(source,encoding='utf-8')
output=work/('test.exe' if sys.platform=='win32' else 'test')
compiler=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
subprocess.run(compiler+['-std=c++17','-O2','-UNDEBUG','-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),str(cpp),'-o',str(output)],check=True,cwd=root)
subprocess.run([str(output)],check=True,cwd=root)

# Exercise this branch's actual companion profile gate as well as the shared
# generic policy. Appending an enum value must not enable active scanning.
recon=(root/'firmware/src/recon.cpp').read_text(encoding='utf-8')
coprocessor=(root/'firmware/src/p4_coproc.cpp').read_text(encoding='utf-8')
gate=r'''
#include "recon_modes.h"
#include <cassert>
#include <cstdio>
using namespace dragon;
''' + function('bool p4RadarProfileSupported(',coprocessor)+'\n'+function('static bool modeAvailable(',recon)+r'''
int main(){
 for(unsigned i=0;i<4;++i)assert(modeAvailable(i));
 for(unsigned i=4;i<=unsigned(ReconMode::Count);++i)assert(!modeAvailable(i));
 assert(!modeAvailable(unsigned(ReconMode::BleActive))&&!modeAvailable(255));
 puts("PASS native P4 profile gate rejects active BLE and unsupported modes");
}
'''
cpp=work/'p4-profile-gate.cpp';cpp.write_text(gate,encoding='utf-8')
output=work/('p4-profile-gate.exe' if sys.platform=='win32' else 'p4-profile-gate')
subprocess.run(compiler+['-std=c++17','-O2','-UNDEBUG','-DBOARD_RADIO_AP_SURVEY_ONLY=1',
    '-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),str(cpp),'-o',str(output)],check=True,cwd=root)
subprocess.run([str(output)],check=True,cwd=root)
