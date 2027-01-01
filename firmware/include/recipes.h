#pragma once
#include <Arduino.h>
#ifndef BOARD_RADAR_LITE
bool recipeCommand(const String&);void recipeLoop();void recipeStop();bool recipeActive();void recipeStatus(char*,size_t);
void recipeModeChosen(); // a mode the user just chose ends a running recipe and is kept
#else
inline bool recipeCommand(const String&){return false;}inline void recipeLoop(){}inline void recipeStop(){}inline void recipeModeChosen(){}inline bool recipeActive(){return false;}
#endif
