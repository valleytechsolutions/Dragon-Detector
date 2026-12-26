"""Exercise production BlueJay storage, GPS freshness and command ownership on a PC."""
from pathlib import Path
import argparse
import json
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
work = root / '.work' / 'bluejay-tests'
work.mkdir(parents=True, exist_ok=True)
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']

def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

for name in ['Arduino.h', 'app.h', 'wardrive_upload.h', 'node_mode.h',
             'ble_lab.h', 'recon.h', 'usb_drive.h']:
    (work / name).write_text('#pragma once\n')

source = r'''
#include <algorithm>
#include <cassert>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#define BOARD_WAVESHARE_185B 1
struct String {
  std::string value;
  String(const char* text=""):value(text){}
  String(const std::string& text):value(text){}
  const char* c_str() const{return value.c_str();}
  bool operator==(const char* text)const{return value==text;}
  bool operator!=(const char* text)const{return value!=text;}
  bool startsWith(const char* text)const{return value.rfind(text,0)==0;}
  String operator+(const char* text)const{return String(value+text);}
};
size_t strlcpy(char* out,const char* in,size_t cap){
  const size_t n=strlen(in);if(cap){const size_t used=std::min(n,cap-1);memcpy(out,in,used);out[used]=0;}return n;
}
struct Print {
  std::string output;
  size_t remaining=SIZE_MAX;
  size_t write(const uint8_t* data,size_t n){n=std::min(n,remaining);output.append((const char*)data,n);remaining-=n;return n;}
  size_t print(const char* text){return write((const uint8_t*)text,strlen(text));}
  size_t println(const char* text){const auto n=print(text);return n+print("\n");}
  void printf(const char* format,...){char buf[1024];va_list args;va_start(args,format);vsnprintf(buf,sizeof(buf),format,args);va_end(args);print(buf);}
} Serial;
namespace sim {
std::map<std::string,std::shared_ptr<std::string>> files;
std::set<std::string> dirs;
bool failOpen=false,failInstall=false,cardLock=true,usb=false,drive=false,upload=false,node=false,ble=false,recon=false,saving=false,available=true;
size_t writeLimit=SIZE_MAX;
size_t readLimit=SIZE_MAX;
unsigned beeps=0,locks=0,unlocks=0,dispatched=0;
uint32_t now=1000;
}
constexpr const char* FILE_READ="r";
constexpr const char* FILE_WRITE="w";
constexpr const char* FILE_APPEND="a";
struct File {
  std::shared_ptr<std::string> data;
  size_t at=0;
  bool opened=false;
  explicit operator bool()const{return opened;}
  bool available()const{return opened&&at<data->size();}
  size_t size()const{return data->size();}
  int read(){return available()?uint8_t((*data)[at++]):-1;}
  size_t read(uint8_t* out,size_t n){n=std::min(n,sim::readLimit);size_t done=0;while(done<n&&available())out[done++]=uint8_t(read());sim::readLimit-=done;return done;}
  size_t write(const uint8_t* bytes,size_t n){
    if(!opened)return 0;n=std::min(n,sim::writeLimit);sim::writeLimit-=n;
    if(at+n>data->size())data->resize(at+n);memcpy(data->data()+at,bytes,n);at+=n;return n;
  }
  void close(){opened=false;}
};
struct Filesystem {
  bool exists(const String& path){return sim::files.count(path.value)||sim::dirs.count(path.value);}
  bool mkdir(const String& path){sim::dirs.insert(path.value);return true;}
  bool remove(const String& path){return sim::files.erase(path.value)!=0;}
  bool rename(const String& from,const String& to){
    if(sim::failInstall&&from.value.find(".part")!=std::string::npos)return false;
    auto found=sim::files.find(from.value);if(found==sim::files.end()||exists(to))return false;
    sim::files[to.value]=found->second;sim::files.erase(found);return true;
  }
  File open(const String& path,const char* mode=FILE_READ){
    if(sim::failOpen)return {};
    auto found=sim::files.find(path.value);
    if(mode==FILE_READ&&found==sim::files.end())return {};
    if(found==sim::files.end())sim::files[path.value]=std::make_shared<std::string>();
    auto data=sim::files[path.value];if(mode==FILE_WRITE)data->clear();
    return {data,mode==FILE_APPEND?data->size():0,true};
  }
} CardFS;
bool sdReady=true;
void* sdMutex=(void*)1;
constexpr int pdTRUE=1;
#define pdMS_TO_TICKS(value) (value)
int xSemaphoreTake(void*,unsigned){++sim::locks;return sim::cardLock?pdTRUE:0;}
void xSemaphoreGive(void*){++sim::unlocks;}
struct {bool running=false;} stopwatch;
uint32_t millis(){return sim::now;}
bool usbDriveOn(){return sim::usb;}
bool wardriveBusy(){return sim::drive;}
bool wardriveUploadBusy(){return sim::upload;}
bool nodeBusy(){return sim::node;}
bool bleLabOwnsRadio(){return sim::ble;}
bool reconOwnsRadio(){return sim::recon;}
bool reconStorageBusy(){return sim::saving;}
bool wardriveAvailable(){return sim::available;}
void audioBeep(){++sim::beeps;}
#include "bluejay.h"
#include "wardrive.h"
#include "bluejay_test.h"
dragon::wardrive::Fix sample;
bool present=true;
const dragon::wardrive::Fix& recordingFix(){return sample;}
'''
wardrive = (root / 'firmware/src/wardrive.cpp').read_text()
source += function(wardrive, 'bool located(uint32_t now)') + '\n'
source += function(wardrive, 'GpsFixSnapshot gpsFixSnapshot()') + '\n'
source += '#include "' + (root / 'firmware/src/bluejay.cpp').as_posix() + '"\n'
source += r'''
bool usbDriveCommand(const String&){return sim::usb;}
'''
main = (root / 'firmware/src/main.cpp').read_text()
prefix = main[main.index('static void command(const String& c)'):]
prefix = prefix[:prefix.index('#if BOARD_RADIO_AP_SURVEY_ONLY')]
source += prefix + '\n++sim::dispatched;\n}\n'
source += r'''
void fresh(){
  sample={};sample.latitude=48.1173;sample.longitude=11.5166667;sample.altitude=545.4;sample.hdop=0.9;
  sample.epoch=dragon::dateEpoch({2026,10,19,12,35,19});sample.positionAt=sample.qualityAt=sim::now;
  sample.position=sample.altitudeValid=true;sample.satellites=8;sample.quality=1;sample.rmcSecond=sample.ggaSecond=100;
}
void reset(){
  bluejayClose();sim::files.clear();sim::dirs.clear();sim::writeLimit=sim::readLimit=SIZE_MAX;
  sim::failOpen=sim::failInstall=sim::usb=sim::drive=sim::upload=sim::node=sim::ble=sim::recon=sim::saving=false;
  sim::available=sim::cardLock=true;sim::now=1000;sim::beeps=sim::locks=sim::unlocks=sim::dispatched=0;
  sdReady=true;sdMutex=(void*)1;stopwatch.running=false;Serial.output.clear();Serial.remaining=SIZE_MAX;present=true;fresh();
}
std::string& csv(){return *sim::files.at(dragon::bluejay::Path);}
int main(){
  bluejayTests();
  reset();sample.position=false;
  assert(bluejayOpen()&&bluejayBusy());assert(!bluejayLog());assert(bluejaySnapshot().count==0);
  fresh();assert(bluejayLog());assert(bluejaySnapshot().count==1&&sim::beeps==1);
  assert(csv().find("1,2026-10-19T12:35:19Z,48.1173000,11.5166667,")!=std::string::npos);
  sim::now+=dragon::wardrive::FixMaxAgeMs+1;
  assert(!bluejaySnapshot().fixed&&!bluejayLog());assert(sim::beeps==1);
  fresh();assert(bluejayLog());assert(bluejaySnapshot().count==2);
  bluejayClose();assert(!bluejayBusy());assert(bluejayOpen()&&bluejaySnapshot().count==2);
  for(bool* busy:{&stopwatch.running,&sim::drive,&sim::upload,&sim::node,&sim::ble,&sim::recon,&sim::saving,&sim::usb}){
    reset();*busy=true;assert(!bluejayOpen());*busy=false;assert(bluejayOpen());
    *busy=true;assert(!bluejayLog());assert(bluejaySnapshot().count==0);*busy=false;
  }
  reset();sim::available=false;assert(!bluejayOpen());
  reset();sdReady=false;assert(!bluejayOpen());assert(sim::files.empty());
  reset();sdMutex=nullptr;assert(!bluejayOpen());assert(sim::files.empty());
  reset();sim::cardLock=false;assert(!bluejayOpen());assert(sim::unlocks==0);
  reset();sim::failOpen=true;assert(!bluejayOpen());
  reset();sim::writeLimit=0;assert(!bluejayOpen());assert(!bluejaySnapshot().sd);
  reset();assert(bluejayLog());const std::string saved=csv();
  sim::writeLimit=5;assert(!bluejayLog());const std::string partial=csv();
  assert(partial.size()==saved.size()+5);sim::writeLimit=SIZE_MAX;
  assert(!bluejayLog());assert(csv()==partial); // Never append behind a torn row.
  Serial.output.clear();assert(bluejayCommand("bluejay dump"));assert(Serial.output.find(partial)!=std::string::npos);
  assert(bluejayClear());assert(csv()==std::string(dragon::bluejay::Columns)+"\n");assert(bluejaySnapshot().count==0);
  assert(bluejayLog());const std::string beforeClear=csv();
  sim::writeLimit=0;assert(!bluejayClear());assert(csv()==beforeClear);
  sim::writeLimit=SIZE_MAX;sim::failInstall=true;assert(!bluejayClear());assert(csv()==beforeClear);
  sim::failInstall=false;assert(bluejayClear());assert(bluejaySnapshot().count==0);
  assert(bluejayLog());bluejayClose();csv()="wrong,header\n";assert(!bluejayOpen());assert(csv()=="wrong,header\n");
  reset();assert(bluejayOpen());bluejayClose();csv()+=std::string(300,'x')+"\n";assert(!bluejayOpen());
  reset();assert(bluejayLog());
  for(const char* cmd:{"bluejay dump","bluejay geojson"}){
    Serial.output.clear();sim::cardLock=false;assert(bluejayCommand(cmd));
    assert(Serial.output.find("BLUEJAY_ERROR")!=std::string::npos);
    assert(Serial.output.find("_END")==std::string::npos);sim::cardLock=true;
  }
  for(const char* cmd:{"bluejay dump","bluejay geojson"}){
    Serial.output.clear();sim::failOpen=true;assert(bluejayCommand(cmd));
    assert(Serial.output.find("BLUEJAY_ERROR")!=std::string::npos);sim::failOpen=false;
  }
  Print complete;assert(streamGeoJsonUnlocked(complete));
  for(size_t capacity=0;capacity<complete.output.size();++capacity){
    Print shortOutput;shortOutput.remaining=capacity;assert(!streamGeoJsonUnlocked(shortOutput));
  }
  Print completeCsv;assert(streamCsvUnlocked(completeCsv));
  Print failedRead;sim::readLimit=10;assert(!streamCsvUnlocked(failedRead));
  assert(failedRead.output.find("BLUEJAY_CSV_END")==std::string::npos);sim::readLimit=SIZE_MAX;
  for(size_t capacity=0;capacity<completeCsv.output.size();++capacity){
    Print shortOutput;shortOutput.remaining=capacity;assert(!streamCsvUnlocked(shortOutput));
  }
  // Test the actual first command gate before earlier GPS/upload/tool handlers.
  for(const char* cmd:{"gps external off","wardrive start","badge erase","badusb run test"}){
    sim::dispatched=0;Serial.output.clear();command(cmd);
    assert(sim::dispatched==0&&Serial.output.find("BLUEJAY_BUSY")!=std::string::npos);
  }
  for(const char* cmd:{"status","scan status","screen bluejay","bluejay close"}){
    sim::dispatched=0;command(cmd);assert(sim::dispatched==1);
  }
  bluejayClose();sim::dispatched=0;command("gps external off");assert(sim::dispatched==1);
  // Emit the real export for Python's strict JSON parser and coordinate checks.
  printf("%s",complete.output.c_str());
  puts("BlueJay runtime tests passed");
}
'''
cpp = work / 'bluejay.cpp'
cpp.write_text(source)
binary = work / ('bluejay.exe' if sys.platform == 'win32' else 'bluejay')
subprocess.run(compiler + ['-std=c++17', '-O1', '-UNDEBUG', '-I' + str(work),
                          '-I' + str(root / 'firmware/include'), '-I' + str(root / 'tests'),
                          str(cpp), '-o', str(binary)], check=True, cwd=root)
result = subprocess.run([str(binary)], capture_output=True, text=True, cwd=root)
if result.returncode:
    print(result.stdout, end='')
    print(result.stderr, end='', file=sys.stderr)
    result.check_returncode()
geojson = result.stdout.split('BLUEJAY_GEOJSON_BEGIN\n', 1)[1].split('BLUEJAY_GEOJSON_END', 1)[0]
document = json.loads(geojson, parse_constant=lambda value: (_ for _ in ()).throw(ValueError(value)))
assert document['type'] == 'FeatureCollection'
assert document['features'][0]['geometry']['coordinates'] == [11.5166667, 48.1173]
assert document['features'][0]['properties']['id'] == 1
print('BlueJay format, GPS freshness, storage failure recovery, exports and command ownership tests passed')
