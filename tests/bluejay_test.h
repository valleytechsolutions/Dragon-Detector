#pragma once
#include "bluejay_format.h"
#include <cassert>
#include <cmath>
#include <cstring>
#include <string>
static void bluejayTests(){
  using namespace dragon::bluejay;
  char utc[21];
  formatUtc(0,utc,sizeof(utc));
  assert(utc[0]==0);
  // 2026-10-19 12:35:19 UTC from wardrive_test RMC/GGA pair epoch.
  formatUtc(dragon::dateEpoch({2026,10,19,12,35,19}),utc,sizeof(utc));
  assert(std::string(utc)=="2026-10-19T12:35:19Z");

  Sighting s{};
  assert(parseLine("1,2026-10-19T12:35:19Z,48.1173000,11.5166667,545.4,0.90,8",s));
  assert(s.id==1&&std::string(s.utc)=="2026-10-19T12:35:19Z");
  assert(std::abs(s.lat-48.1173)<1e-7&&std::abs(s.lon-11.5166667)<1e-7);
  assert(std::abs(s.alt_m-545.4f)<0.05f&&std::abs(s.hdop-0.9f)<0.05f&&s.sats==8);
  assert(!parseLine("bad",s));
  assert(!parseLine("",s));

  char row[128];
  size_t n=formatCsvLine(row,sizeof(row),s);
  assert(n&&std::string(row).find("1,2026-10-19T12:35:19Z,48.1173000,11.5166667,")!=std::string::npos);
  assert(std::string(row).back()=='\n');

  Sighting noAlt=s;noAlt.alt_m=NAN;
  char feature[256];
  n=formatFeature(feature,sizeof(feature),s,false);
  assert(n&&std::string(feature).find("\"coordinates\":[11.5166667,48.1173000]")!=std::string::npos);
  assert(std::string(feature).find("\"alt_m\":545.4")!=std::string::npos);
  n=formatFeature(feature,sizeof(feature),noAlt,true);
  assert(n&&feature[0]==','&&std::string(feature).find("alt_m")==std::string::npos);
  assert(std::string(Columns)=="id,utc,lat,lon,alt_m,hdop,sats");
  assert(std::string(Path)=="/dragon/bluejay/sightings.csv");

  // Imported/damaged rows must not emit invalid JSON or wrap record IDs.
  for(const char* invalid:{
      "1,2026-10-19T12:35:19Z,nan,11,5,0.9,8",
      "1,2026-10-19T12:35:19Z,48,inf,5,0.9,8",
      "1,2026-10-19T12:35:19Z,91,11,5,0.9,8",
      "1,2026-10-19T12:35:19Z,48,181,5,0.9,8",
      "1,2026-10-19T12:35:19Z,48,11,inf,0.9,8",
      "1,2026-10-19T12:35:19Z,48,11,5,nan,8",
      "1,2026-10-19T12:35:19Z,48,11,5,-0.9,8",
      "1,2026-02-30T12:35:19Z,48,11,5,0.9,8",
      "1,bad\"utc,48,11,5,0.9,8",
      "-1,2026-10-19T12:35:19Z,48,11,5,0.9,8",
      "4294967297,2026-10-19T12:35:19Z,48,11,5,0.9,8",
      "1,2026-10-19T12:35:19Z,48,11,5,0.9,100",
      "1,2026-10-19T12:35:19Z,48,11,5,0.9,-1",
      "1,2026-10-19T12:35:19Z,48,11,5,0.9,8,extra"}) {
    const Sighting previous=s;
    assert(!parseLine(invalid,s));
    assert(s.id==previous.id&&s.lat==previous.lat&&s.lon==previous.lon);
  }
  assert(parseLine("2,2026-10-19T12:35:19Z,48,11,nan,0.9,8\r\n",s));
  assert(std::isnan(s.alt_m)&&formatFeature(feature,sizeof(feature),s,false));
  s.hdop=NAN;
  assert(!formatFeature(feature,sizeof(feature),s,false));
  assert(!formatCsvLine(row,sizeof(row),s));
}
