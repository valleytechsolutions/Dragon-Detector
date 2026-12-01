#pragma once
#include <Arduino.h>
#include "board_pins.h"
#include "bluejay_format.h"

struct BluejaySnapshot {
  bool available=false,open=false,present=false,fixed=false,sd=false;
  uint32_t count=0;
  unsigned satellites=0;
  char lastUtc[21]{};
  char message[120]{};
};

#if BOARD_HAS_GPS
void bluejayBegin();
bool bluejayAvailable();
bool bluejayBusy();
bool bluejayOpen();
void bluejayClose();
bool bluejayLog();
bool bluejayClear();
BluejaySnapshot bluejaySnapshot();
void bluejayStatus(char* out,size_t cap);
bool bluejayCommand(const String& command);
#else
inline void bluejayBegin(){}
inline bool bluejayAvailable(){return false;}
inline bool bluejayBusy(){return false;}
inline bool bluejayOpen(){return false;}
inline void bluejayClose(){}
inline bool bluejayLog(){return false;}
inline bool bluejayClear(){return false;}
inline BluejaySnapshot bluejaySnapshot(){return {};}
inline void bluejayStatus(char* out,size_t cap){if(out&&cap)snprintf(out,cap,"Requires a supported GPS and SD profile");}
inline bool bluejayCommand(const String&){return false;}
#endif
