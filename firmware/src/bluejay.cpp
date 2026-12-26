#include "bluejay.h"
#if BOARD_HAS_GPS
#include "app.h"
#include "wardrive.h"
#include "wardrive_upload.h"
#include "node_mode.h"
#include "ble_lab.h"
#include "recon.h"
#include "usb_drive.h"
#include "storage_replace.h"
#include <algorithm>
#include <cmath>

namespace {
using dragon::bluejay::Sighting;
using dragon::bluejay::Columns;
using dragon::bluejay::Directory;
using dragon::bluejay::Path;

bool sessionOpen=false;
bool storeReady=false;
uint32_t nextId=1,count=0;
Sighting last{};
bool hasLast=false;
char notice[120]="Insert FAT32 SD; GPS profile required";

template<typename Fn>
bool withCard(Fn fn){
  if(usbDriveOn()){storeReady=false;strlcpy(notice,"Close USB disk mode first",sizeof(notice));return false;}
  if(!sdReady||!sdMutex){storeReady=false;strlcpy(notice,"Insert a working FAT32 SD card",sizeof(notice));return false;}
  if(xSemaphoreTake(sdMutex,pdMS_TO_TICKS(3000))!=pdTRUE){strlcpy(notice,"SD busy; retry when saving finishes",sizeof(notice));return false;}
  bool ok=fn();
  xSemaphoreGive(sdMutex);
  return ok;
}

bool writeHeaderUnlocked(const char* path){
  if(!CardFS.exists(Directory)&&!CardFS.mkdir(Directory))return false;
  File f=CardFS.open(path,FILE_WRITE);
  if(!f)return false;
  const size_t length=strlen(Columns);
  const bool ok=f.write((const uint8_t*)Columns,length)==length&&f.write((const uint8_t*)"\n",1)==1;
  f.close();
  return ok;
}

// Generated records always end in a newline. Refuse truncated/overlong records
// before appending so a failed write can never swallow the next sighting.
bool readLine(File& f,char* line,size_t cap){
  size_t used=0;
  while(f.available()){
    const int c=f.read();if(c<0)return false;
    if(c=='\n'){if(used&&line[used-1]=='\r')--used;line[used]=0;return true;}
    if(used+1>=cap)return false;
    line[used++]=char(c);
  }
  return false;
}

bool loadStoreUnlocked(){
  storeReady=false;count=0;nextId=1;hasLast=false;last={};
  if(!CardFS.exists(Directory)&&!CardFS.mkdir(Directory)){
    strlcpy(notice,"Cannot create /dragon/bluejay on SD",sizeof(notice));
    return false;
  }
  if(!dragon::recoverFile(CardFS,String(Path))){strlcpy(notice,"Cannot recover sightings.csv",sizeof(notice));return false;}
  if(!CardFS.exists(Path)){
    if(!writeHeaderUnlocked(Path)){strlcpy(notice,"Cannot create sightings.csv",sizeof(notice));return false;}
    storeReady=true;strlcpy(notice,"BlueJay ready; log a sighting with a fresh GPS fix",sizeof(notice));
    return true;
  }
  File f=CardFS.open(Path,FILE_READ);
  if(!f){strlcpy(notice,"Cannot open sightings.csv",sizeof(notice));return false;}
  char line[128];
  if(!readLine(f,line,sizeof(line))||strcmp(line,Columns)){
    f.close();strlcpy(notice,"Invalid CSV header; back up or clear the BlueJay log",sizeof(notice));return false;
  }
  while(f.available()){
    Sighting s;
    if(!readLine(f,line,sizeof(line))||!dragon::bluejay::parseLine(line,s)||s.id==UINT32_MAX){
      f.close();strlcpy(notice,"Invalid or full CSV; back up or clear the BlueJay log",sizeof(notice));return false;
    }
    ++count;
    if(s.id>=nextId)nextId=s.id+1;
    last=s;hasLast=true;
  }
  f.close();
  storeReady=true;
  snprintf(notice,sizeof(notice),"BlueJay ready; %lu sighting%s on SD",(unsigned long)count,count==1?"":"s");
  return true;
}

bool ensureStore(){
  if(storeReady&&sdReady&&!usbDriveOn())return true;
  return withCard([]{return loadStoreUnlocked();});
}

bool appendUnlocked(Sighting& s){
  if(!storeReady&&!loadStoreUnlocked())return false;
  if(nextId==UINT32_MAX){strlcpy(notice,"Sighting ID limit reached; back up and clear the log",sizeof(notice));return false;}
  File f=CardFS.open(Path,FILE_APPEND);
  if(!f){strlcpy(notice,"Cannot append sightings.csv",sizeof(notice));return false;}
  s.id=nextId;
  char row[128];
  size_t n=dragon::bluejay::formatCsvLine(row,sizeof(row),s);
  bool ok=n&&f.write((const uint8_t*)row,n)==n;
  f.close();
  if(!ok){storeReady=false;strlcpy(notice,"Sighting write failed; back up and check the log",sizeof(notice));return false;}
  ++nextId;++count;last=s;hasLast=true;
  snprintf(notice,sizeof(notice),"Logged #%lu at %s",(unsigned long)s.id,s.utc);
  return true;
}

bool clearUnlocked(){
  const String staged=String(Path)+".part";
  if(!writeHeaderUnlocked(staged.c_str())||!dragon::replaceFile(CardFS,staged,String(Path))){
    CardFS.remove(staged);storeReady=false;strlcpy(notice,"Could not clear sightings.csv; old log retained",sizeof(notice));return false;
  }
  count=0;nextId=1;hasLast=false;last={};
  storeReady=true;strlcpy(notice,"Sightings cleared",sizeof(notice));return true;
}

bool printChecked(Print& out,const char* text){
  const size_t length=strlen(text);
  return out.write((const uint8_t*)text,length)==length;
}

bool streamCsvUnlocked(Print& out){
  if(!dragon::recoverFile(CardFS,String(Path)))return false;
  File f=CardFS.open(Path,FILE_READ);
  if(!f)return false;
  if(!printChecked(out,"BLUEJAY_CSV_BEGIN\n")){f.close();return false;}
  uint8_t buf[512];size_t remaining=f.size();bool endsWithNewline=true;
  bool ok=true;
  while(remaining){
    const size_t requested=std::min(remaining,sizeof(buf));
    const size_t n=f.read(buf,requested);
    if(!n||n>requested||out.write(buf,n)!=n){ok=false;break;}
    endsWithNewline=buf[n-1]=='\n';remaining-=n;
  }
  f.close();
  if(ok&&!endsWithNewline)ok=printChecked(out,"\n");
  if(ok)ok=printChecked(out,"BLUEJAY_CSV_END\n");
  return ok;
}

bool streamGeoJsonUnlocked(Print& out){
  File f=CardFS.open(Path,FILE_READ);
  if(!f)return false;
  char line[128];
  if(!readLine(f,line,sizeof(line))||strcmp(line,Columns)){f.close();return false;}
  if(!printChecked(out,"BLUEJAY_GEOJSON_BEGIN\n")||!printChecked(out,"{\"type\":\"FeatureCollection\",\"features\":[")){
    f.close();return false;
  }
  bool first=true;
  while(f.available()){
    Sighting s;
    if(!readLine(f,line,sizeof(line))||!dragon::bluejay::parseLine(line,s)){f.close();return false;}
    char feature[256];
    size_t n=dragon::bluejay::formatFeature(feature,sizeof(feature),s,!first);
    if(!n){f.close();return false;}
    first=false;
    if(out.write((const uint8_t*)feature,n)!=n){f.close();return false;}
  }
  f.close();
  return printChecked(out,"\n]}\n")&&printChecked(out,"BLUEJAY_GEOJSON_END\n");
}
}

void bluejayBegin(){
  if(sdReady)ensureStore();
  else strlcpy(notice,"Insert FAT32 SD for BlueJay sightings",sizeof(notice));
}

bool bluejayAvailable(){return wardriveAvailable();}
bool bluejayBusy(){return sessionOpen;}

bool bluejayOpen(){
  if(stopwatch.running){strlcpy(notice,"Pause the timer before opening BlueJay",sizeof(notice));return false;}
  if(wardriveBusy()||wardriveUploadBusy()){strlcpy(notice,"Finish the GPS wardrive first",sizeof(notice));return false;}
  if(nodeBusy()){strlcpy(notice,"Stop the wardriving node first",sizeof(notice));return false;}
  if(bleLabOwnsRadio()||reconOwnsRadio()||reconStorageBusy()){strlcpy(notice,"Stop other radio sessions first",sizeof(notice));return false;}
  if(!bluejayAvailable()){strlcpy(notice,"Connect a powered GPS with valid NMEA data first",sizeof(notice));return false;}
  if(!ensureStore())return false;
  if(sessionOpen)return true;
  sessionOpen=true;
  strlcpy(notice,"BlueJay open; LOG stores a fresh GPS fix",sizeof(notice));
  return true;
}

void bluejayClose(){sessionOpen=false;storeReady=false;}

bool bluejayLog(){
  if(!bluejayOpen())return false;
  auto fix=gpsFixSnapshot();
  if(!fix.fixed){strlcpy(notice,"NO FIX: wait for a fresh GPS position",sizeof(notice));return false;}
  Sighting s{};
  dragon::bluejay::formatUtc(fix.epoch,s.utc,sizeof(s.utc));
  if(!s.utc[0]){strlcpy(notice,"NO FIX: GPS time missing",sizeof(notice));return false;}
  s.lat=fix.latitude;s.lon=fix.longitude;
  s.alt_m=fix.altitudeValid?float(fix.altitude):NAN;
  s.hdop=float(fix.hdop);s.sats=fix.satellites;
  bool ok=withCard([&]{return appendUnlocked(s);});
  if(ok){
#if BOARD_HAS_AUDIO
    audioBeep();
#endif
  }
  return ok;
}

bool bluejayClear(){
  return withCard([]{return clearUnlocked();});
}

BluejaySnapshot bluejaySnapshot(){
  BluejaySnapshot s;
  auto fix=gpsFixSnapshot();
  s.available=bluejayAvailable();s.open=sessionOpen;s.present=fix.present;s.fixed=fix.fixed;
  s.sd=sdReady&&storeReady;s.count=count;s.satellites=fix.satellites;
  if(hasLast)strlcpy(s.lastUtc,last.utc,sizeof(s.lastUtc));
  strlcpy(s.message,notice,sizeof(s.message));
  return s;
}

void bluejayStatus(char* out,size_t cap){
  auto s=bluejaySnapshot();
  snprintf(out,cap,"%s\n\nGPS: %s / %u satellites\nSightings: %lu\nLast: %s\n\nSD %s\n%s",
           s.open?"BLUEJAY OPEN":"BLUEJAY IDLE",
           s.fixed?"FIX":s.present?"waiting":"no data",s.satellites,
           (unsigned long)s.count,s.lastUtc[0]?s.lastUtc:"(none)",
           Path,s.message);
}

bool bluejayCommand(const String& c){
  if(c=="bluejay status"){
    char text[420];bluejayStatus(text,sizeof(text));Serial.println(text);
    auto fix=gpsFixSnapshot();
    if(fix.fixed)Serial.printf("GPS_FIX %.7f %.7f %.2f epoch=%lu hdop=%.2f\n",fix.latitude,fix.longitude,fix.altitude,(unsigned long)fix.epoch,fix.hdop);
    Serial.println("BLUEJAY_END");return true;
  }
  if(c=="bluejay open"){Serial.println(bluejayOpen()?"BLUEJAY_OK open":"BLUEJAY_ERROR open failed; see status");return true;}
  if(c=="bluejay close"){bluejayClose();Serial.println("BLUEJAY_OK closed");return true;}
  if(c=="bluejay log"){Serial.println(bluejayLog()?"BLUEJAY_OK logged":"BLUEJAY_ERROR log failed; see status");return true;}
  if(c=="bluejay clear DELETE"){Serial.println(bluejayClear()?"BLUEJAY_OK cleared":"BLUEJAY_ERROR clear failed");return true;}
  if(c=="bluejay dump"){
    if(!withCard([]{return streamCsvUnlocked(Serial);}))Serial.println("BLUEJAY_ERROR export failed");
    return true;
  }
  if(c=="bluejay geojson"){
    if(!ensureStore()){Serial.println("BLUEJAY_ERROR storage");return true;}
    if(!withCard([]{return streamGeoJsonUnlocked(Serial);}))Serial.println("BLUEJAY_ERROR export failed");
    return true;
  }
  return false;
}
#endif
