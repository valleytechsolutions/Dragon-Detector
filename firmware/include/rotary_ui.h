#pragma once
#if defined(BOARD_CROWPANEL_21) || defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB) || defined(BOARD_CHAIN_CAPTAIN)
#if defined(BOARD_WATCHER) || defined(BOARD_WAVESHARE_P4_KNOB)
// A knob beside a touch screen: keypad focus moves, and touch takes over input.
#define ROTARY_TOUCH_UI 1
#endif
#include <lvgl.h>
#ifdef BOARD_WAVESHARE_P4_KNOB
bool uiP4ClockOwnsDial();
bool uiP4TurnClock(int steps);
bool uiP4DialInput(int steps,bool click);
#endif
#ifdef BOARD_CHAIN_CAPTAIN
bool uiCaptainInput(int steps,bool click,bool back);
// OK on the focused START, LAP / OPEN or SPLIT, timed from its press; false leaves it to LVGL.
bool uiCaptainStopwatch(uint64_t at);
// LVGL has not yet read the last key: the next one waits, so keys apply in the order pressed.
bool rotaryUiBusy();
#endif
void rotaryUiBegin();
void rotaryUiLoop();
void rotaryUiInput(int steps,bool click,bool back);
lv_obj_t* uiRotaryScope();
bool uiRotaryWake();
// A running node takes the knob: a click only shows how to leave, a hold asks to leave. True while one runs.
bool uiRotaryNode(bool click,bool back);
#ifdef ROTARY_TOUCH_UI
bool uiRotaryOpenMenu();
void rotaryUiTouch(bool down);
void rotaryUiReset();
void rotaryUiDiagnostics();
#endif
#endif
