#include "bluejay.h"
#if BOARD_HAS_GPS
#include "app.h"
#include "wardrive.h"
#include "wardrive_upload.h"
#include "node_mode.h"
#include "ble_lab.h"
#include "recon.h"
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
  if(!sdReady||!sdMutex)return false;
  if(xSemaphoreTake(sdMutex,pdMS_TO_TICKS(3000))!=pdTRUE)return false;
  bool ok=fn();
  xSemaphoreGive(sdMutex);
  return ok;
}

bool writeHeaderUnlocked(){
  if(!CardFS.exists(Directory)&&!CardFS.mkdir(Directory))return false;
  File f=CardFS.open(Path,FILE_WRITE);
  if(!f)return false;
  f.println(Columns);
  f.close();
  return true;
}

bool loadStoreUnlocked(){
  storeReady=false;count=0;nextId=1;hasLast=false;last={};
  if(!CardFS.exists(Directory)&&!CardFS.mkdir(Directory)){
    strlcpy(notice,"Cannot create /dragon/bluejay on SD",sizeof(notice));
    return false;
  }
  if(!CardFS.exists(Path)){
    if(!writeHeaderUnlocked()){strlcpy(notice,"Cannot create sightings.csv",sizeof(notice));return false;}
    storeReady=true;strlcpy(notice,"BlueJay ready; log a sighting with a fresh GPS fix",sizeof(notice));
    return true;
  }
  File f=CardFS.open(Path,FILE_READ);
  if(!f){strlcpy(notice,"Cannot open sightings.csv",sizeof(notice));return false;}
  f.readStringUntil('\n');
  while(f.available()){
    String line=f.readStringUntil('\n');
    Sighting s;
    if(!dragon::bluejay::parseLine(line.c_str(),s))continue;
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
  if(storeReady)return true;
  return withCard([]{return loadStoreUnlocked();});
}

bool appendUnlocked(Sighting& s){
  if(!storeReady&&!loadStoreUnlocked())return false;
  File f=CardFS.open(Path,FILE_APPEND);
  if(!f){strlcpy(notice,"Cannot append sightings.csv",sizeof(notice));return false;}
  s.id=nextId;
  char row[128];
  size_t n=dragon::bluejay::formatCsvLine(row,sizeof(row),s);
  bool ok=n&&f.write((const uint8_t*)row,n)==n;
  f.close();
  if(!ok){strlcpy(notice,"Sighting write failed",sizeof(notice));return false;}
  ++nextId;++count;last=s;hasLast=true;
  snprintf(notice,sizeof(notice),"Logged #%lu at %s",(unsigned long)s.id,s.utc);
  return true;
}

bool clearUnlocked(){
  if(!CardFS.remove(Path)&&CardFS.exists(Path)){strlcpy(notice,"Could not clear sightings.csv",sizeof(notice));return false;}
  count=0;nextId=1;hasLast=false;last={};
  if(!writeHeaderUnlocked()){storeReady=false;strlcpy(notice,"Cleared but header rewrite failed",sizeof(notice));return false;}
  storeReady=true;strlcpy(notice,"Sightings cleared",sizeof(notice));return true;
}

void streamCsvUnlocked(Print& out){
  File f=CardFS.open(Path,FILE_READ);
  if(!f)return;
  uint8_t buf[512];size_t n;
  while((n=f.read(buf,sizeof(buf)))>0)out.write(buf,n);
  f.close();
}

void streamGeoJsonUnlocked(Print& out){
  out.print("{\"type\":\"FeatureCollection\",\"features\":[");
  File f=CardFS.open(Path,FILE_READ);
  if(f){
    f.readStringUntil('\n');
    bool first=true;
    while(f.available()){
      Sighting s;
      if(!dragon::bluejay::parseLine(f.readStringUntil('\n').c_str(),s))continue;
      char feature[256];
      size_t n=dragon::bluejay::formatFeature(feature,sizeof(feature),s,!first);
      if(!n)continue;
      first=false;
      out.print(feature);
    }
    f.close();
  }
  out.print("\n]}\n");
}
}

void bluejayBegin(){
  if(sdReady)ensureStore();
  else strlcpy(notice,"Insert FAT32 SD for BlueJay sightings",sizeof(notice));
}

bool bluejayAvailable(){return wardriveAvailable();}
bool bluejayBusy(){return sessionOpen;}

bool bluejayOpen(){
  if(sessionOpen)return true;
  if(stopwatch.running){strlcpy(notice,"Pause the timer before opening BlueJay",sizeof(notice));return false;}
  if(wardriveBusy()||wardriveUploadBusy()){strlcpy(notice,"Finish the GPS wardrive first",sizeof(notice));return false;}
  if(nodeBusy()){strlcpy(notice,"Stop the wardriving node first",sizeof(notice));return false;}
  if(bleLabOwnsRadio()||reconOwnsRadio()||reconStorageBusy()){strlcpy(notice,"Stop other radio sessions first",sizeof(notice));return false;}
  if(!bluejayAvailable()){strlcpy(notice,"Connect a powered GPS with valid NMEA data first",sizeof(notice));return false;}
  if(!ensureStore())return false;
  sessionOpen=true;
  strlcpy(notice,"BlueJay open; LOG stores a fresh GPS fix",sizeof(notice));
  return true;
}

void bluejayClose(){sessionOpen=false;}

bool bluejayLog(){
  if(!sessionOpen&&!bluejayOpen())return false;
  if(!ensureStore())return false;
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
  if(!ensureStore())return false;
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
    if(!ensureStore()){Serial.println("BLUEJAY_ERROR storage");return true;}
    Serial.println("BLUEJAY_CSV_BEGIN");
    withCard([]{streamCsvUnlocked(Serial);return true;});
    Serial.println("BLUEJAY_CSV_END");return true;
  }
  if(c=="bluejay geojson"){
    if(!ensureStore()){Serial.println("BLUEJAY_ERROR storage");return true;}
    Serial.println("BLUEJAY_GEOJSON_BEGIN");
    withCard([]{streamGeoJsonUnlocked(Serial);return true;});
    Serial.println("BLUEJAY_GEOJSON_END");return true;
  }
  return false;
}
#endif
