#pragma once
// Pure helpers for BlueJay sighting CSV / GeoJSON. Shared by firmware and host tests.
#include "wardrive_format.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace dragon::bluejay {
constexpr const char* Columns = "id,utc,lat,lon,alt_m,hdop,sats";
constexpr const char* Directory = "/dragon/bluejay";
constexpr const char* Path = "/dragon/bluejay/sightings.csv";

struct Sighting {
  uint32_t id = 0;
  char utc[21]{}; // YYYY-MM-DDTHH:MM:SSZ
  double lat = 0, lon = 0;
  float alt_m = NAN, hdop = NAN;
  uint32_t sats = 0;
};

inline void formatUtc(uint32_t epoch, char* out, size_t cap) {
  if (!out || !cap) return;
  if (!epoch) { out[0] = 0; return; }
  Calendar d = dragon::wardrive::calendar(epoch);
  std::snprintf(out, cap, "%04d-%02d-%02dT%02d:%02d:%02dZ",
                d.year, d.month, d.day, d.hour, d.minute, d.second);
}

inline bool parseLine(const char* line, Sighting& s) {
  if (!line || !*line) return false;
  unsigned long id = 0, sats = 0;
  char utc[21]{};
  float alt = NAN, hdop = NAN;
  double lat = 0, lon = 0;
  int n = std::sscanf(line, "%lu,%20[^,],%lf,%lf,%f,%f,%lu",
                      &id, utc, &lat, &lon, &alt, &hdop, &sats);
  if (n != 7 || !id || !utc[0]) return false;
  s.id = uint32_t(id);
  std::memcpy(s.utc, utc, sizeof(s.utc));
  s.lat = lat;
  s.lon = lon;
  s.alt_m = alt;
  s.hdop = hdop;
  s.sats = uint32_t(sats);
  return true;
}

inline size_t formatCsvLine(char* out, size_t cap, const Sighting& s) {
  if (!out || cap < 48) return 0;
  int n = std::snprintf(out, cap, "%lu,%s,%.7f,%.7f,%.1f,%.2f,%lu\n",
                        (unsigned long)s.id, s.utc, s.lat, s.lon,
                        s.alt_m, s.hdop, (unsigned long)s.sats);
  return n > 0 && size_t(n) < cap ? size_t(n) : 0;
}

inline size_t formatFeature(char* out, size_t cap, const Sighting& s, bool leadingComma) {
  if (!out || cap < 96) return 0;
  int n = std::snprintf(
      out, cap,
      "%s{\"type\":\"Feature\",\"geometry\":{\"type\":\"Point\","
      "\"coordinates\":[%.7f,%.7f]},\"properties\":{\"id\":%lu,"
      "\"utc\":\"%s\",\"hdop\":%.2f,\"sats\":%lu",
      leadingComma ? "," : "", s.lon, s.lat, (unsigned long)s.id, s.utc, s.hdop,
      (unsigned long)s.sats);
  if (n <= 0 || size_t(n) >= cap) return 0;
  size_t used = size_t(n);
  if (!std::isnan(s.alt_m)) {
    int a = std::snprintf(out + used, cap - used, ",\"alt_m\":%.1f", s.alt_m);
    if (a <= 0 || size_t(a) >= cap - used) return 0;
    used += size_t(a);
  }
  if (used + 3 > cap) return 0;
  out[used++] = '}';
  out[used++] = '}';
  out[used] = 0;
  return used;
}
}  // namespace dragon::bluejay
