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

inline bool validUtc(const char* text) {
  if (!text || std::strlen(text) != 20) return false;
  for (unsigned i = 0; i < 20; ++i) {
    const char separator = i == 4 || i == 7 ? '-' : i == 10 ? 'T' : i == 13 || i == 16 ? ':' : i == 19 ? 'Z' : 0;
    if (separator ? text[i] != separator : text[i] < '0' || text[i] > '9') return false;
  }
  Calendar d;
  return std::sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2dZ", &d.year, &d.month, &d.day,
                     &d.hour, &d.minute, &d.second) == 6 && validDate(d);
}

inline bool valid(const Sighting& s) {
  return s.id && validUtc(s.utc) && std::isfinite(s.lat) && s.lat >= -90 && s.lat <= 90 &&
         std::isfinite(s.lon) && s.lon >= -180 && s.lon <= 180 &&
         (std::isfinite(s.alt_m) || std::isnan(s.alt_m)) &&
         std::isfinite(s.hdop) && s.hdop >= 0 && s.sats <= 99;
}

inline bool unsignedField(const char* text, uint32_t& value, uint32_t maximum) {
  value = 0;
  if (!text || !*text) return false;
  for (; *text; ++text) {
    if (*text < '0' || *text > '9') return false;
    const unsigned digit = unsigned(*text - '0');
    if (digit > maximum || value > (maximum - digit) / 10) return false;
    value = value * 10 + digit;
  }
  return true;
}

inline bool parseLine(const char* line, Sighting& s) {
  if (!line || !*line) return false;
  const char* comma = std::strchr(line, ',');
  const char* lastComma = std::strrchr(line, ',');
  if (!comma || !lastComma) return false;
  uint32_t id = 0, sats = 0;
  char idText[11]{};
  const size_t idLength = size_t(comma - line);
  if (!idLength || idLength >= sizeof(idText)) return false;
  std::memcpy(idText, line, idLength);
  char satsText[3]{};
  size_t satsLength = std::strcspn(lastComma + 1, "\r\n");
  if (!satsLength || satsLength >= sizeof(satsText)) return false;
  std::memcpy(satsText, lastComma + 1, satsLength);
  if (!unsignedField(idText, id, UINT32_MAX) || !id ||
      !unsignedField(satsText, sats, 99)) return false;
  char utc[21]{};
  float alt = NAN, hdop = NAN;
  double lat = 0, lon = 0;
  int used = 0;
  int n = std::sscanf(comma + 1, "%20[^,],%lf,%lf,%f,%f,%*u%n",
                      utc, &lat, &lon, &alt, &hdop, &used);
  if (n != 5 || !used) return false;
  const char* tail = comma + 1 + used;
  while (*tail == '\r' || *tail == '\n') ++tail;
  if (*tail) return false;
  Sighting candidate;
  candidate.id = uint32_t(id);
  std::memcpy(candidate.utc, utc, sizeof(candidate.utc));
  candidate.lat = lat;
  candidate.lon = lon;
  candidate.alt_m = alt;
  candidate.hdop = hdop;
  candidate.sats = uint32_t(sats);
  if (!valid(candidate)) return false;
  s = candidate;
  return true;
}

inline size_t formatCsvLine(char* out, size_t cap, const Sighting& s) {
  if (!out || cap < 48 || !valid(s)) return 0;
  int n = std::snprintf(out, cap, "%lu,%s,%.7f,%.7f,%.1f,%.2f,%lu\n",
                        (unsigned long)s.id, s.utc, s.lat, s.lon,
                        s.alt_m, s.hdop, (unsigned long)s.sats);
  return n > 0 && size_t(n) < cap ? size_t(n) : 0;
}

inline size_t formatFeature(char* out, size_t cap, const Sighting& s, bool leadingComma) {
  if (!out || cap < 96 || !valid(s)) return 0;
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
