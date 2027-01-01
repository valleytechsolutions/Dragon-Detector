#pragma once
#include "detection.h"
#ifdef BOARD_CHAIN_CAPTAIN
#include <Arduino.h>
void chainBegin();
void chainLoop();
void chainDetection(dragon::Family family);
bool chainCommand(const String& command);
String chainSummary();
uint8_t chainBrightness();
bool captainAudioBegin();
void captainTone(uint16_t hz,uint16_t ms,uint8_t volume);
// OK, PREV and NEXT presses lost because the key queue was full.
uint32_t captainInputDrops();
#else
inline void chainDetection(dragon::Family){}
#endif
