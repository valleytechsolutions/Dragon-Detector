#pragma once
#include <Arduino.h>
#include <FS.h>
#include "board_pins.h"
#if BOARD_HAS_STORAGE
#if BOARD_HAS_NAND
#include "mosaico_storage.h"
#define CardFS mosaicoFiles
#elif defined(BOARD_SD_SPI)
#include <SD.h>
#define CardFS SD
#elif defined(BOARD_WAVESHARE_185B)
#include "sd_maintenance.h"
#define CardFS dragonSdMmc
#else
#include <SD_MMC.h>
#define CardFS SD_MMC
#endif
#endif
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "detection.h"
#include "tracking.h"
#include "monitor.h"
#include "contacts.h"
#include "dragon_version.h"
#include "traffic.h"
#include "wearable.h"
#include "audio_levels.h"
#include "nearby.h"
#include "alert_policy.h"
extern dragon::TrafficStatus trafficStatus;
unsigned recentDisconnects();

using dragon::Family;
using dragon::Confidence;
// count>1: the same title and address again, folded into this row (last = newest).
struct Alert { uint32_t at=0,last=0,tag=0; uint16_t count=1; char title[40]{},detail[128]{},mac[18]{}; }; // tag: incident rows
constexpr size_t MAX_ALERTS=40;
extern ContactStore contacts;
extern Alert alerts[MAX_ALERTS];
extern uint32_t alertTotal, wifiFrames,bleFrames,eapolFrames,queueDrops,malformedFrames;
extern uint32_t storageDrops;
extern uint32_t channelFrames[14],channelDwellMs[14],wifiListenMs,bleListenMs;
extern bool sdReady,loggingEnabled,captureEnabled,radioEnabled,blePhase;
extern uint8_t wifiChannel,channelLock;
extern bool activeBle;
extern bool axonPriority;
extern uint32_t axonAlertCount;
void axonStatus();
extern uint32_t radioMaxBatchUs,radioMaxLagMs,contactEvictions,contactCacheHits,contactCacheMisses;
extern uint16_t radioQueueHigh;
extern uint32_t radioHandled,radioLateHandled,radioLongBatches,advertisedFrames,advertisedMismatch;
unsigned radioPoolSize();
void radioDrain(); // queued observations only; no scheduling
void radarSignalStatus();
extern dragon::NearbyRadios nearby; // BLE addresses heard close; a count, never an alert
void nearbySet(bool on,int level);
bool nearbyCommand(const String& command);
void setActiveBle(bool enabled);
extern SemaphoreHandle_t sdMutex;
extern String sessionPath;
void macText(const uint8_t* mac,char* out);
void storageBegin();
void storageLoop();
void logContact(const Contact& c,const char* event);
void addAlert(const char* title,const char* detail,const uint8_t* mac=nullptr,bool coalesce=true,uint32_t tag=0);
// A silent repeat: counts on the newest matching row (any address when mac is
// null). No sound, card, USB line or SD line.
void alertRepeat(const char* title,const uint8_t* mac,uint32_t tag=0);
extern uint32_t alertRepeats;
bool alertCommand(const String& command); // alerts status / visits status
void writePcap(const uint8_t* data,size_t len,size_t original,uint64_t us);
bool setCapture(bool enabled);
void radioBegin();
void radioLoop();
void setRadio(bool enabled);
// Wi-Fi beacons into the AP table only, all channels, while the radar is
// paused; no detections or alerts. False when the radar is on or owned.
bool radioSurveyListen(bool on);
bool radioSurveyListening();
bool radioStandby();
void setRadioStandby(bool enabled);
void uiBegin();
void uiLoop();
void uiShow(const String& name);
void audioBegin();
void audioPlay(const String& path);
void audioRecord();
void audioStop();
void audioVolume(int value);
dragon::AudioLevel audioLevel();
void audioSetLevel(dragon::AudioLevel level);
enum class AudioMode:uint8_t {Idle,Playing,Recording,Error};
struct AppAudioStatus { AudioMode mode=AudioMode::Idle; char message[100]{}; uint32_t seconds=0; uint16_t peak=0; uint8_t volume=50; };
AppAudioStatus audioStatus();
void runSelfTests();
int batteryPercent(); // -1 when no battery or fuel gauge
bool batteryCharging();

extern int trackedContact;
extern bool candidatesOnly;
extern bool radarRecent;
bool radarVisible(const Contact& c,uint32_t now);
void trackContact(int index);
void badgeInit();
void badgeView(void* parent);
void badgeUnload();
void badgeLoop();
bool badgeCommand(const String& command);
void boardBegin();
void boardLoop();
void uiKey(bool home);
#if defined(BOARD_AMOLED_175C) || defined(BOARD_WAVESHARE_P4_KNOB)
void uiAmoled175cKey(bool primary);
void uiAmoled175cSleep(unsigned seconds=0);
#endif
#ifdef BOARD_WAVESHARE_P4_KNOB
// The knob's ESP32 radio chip (p4_coproc.cpp).
void p4CoprocStart();   // Load the onboard radio runtime on its worker task.
bool p4CoprocBusy();
bool p4CoprocReady();
const char* p4CoprocStateName();
void p4CoprocStatus();
void p4CoprocCommand(bool install);   // Compatibility with older USB command names.
#endif
bool uiCommand(const String& command);
void audioBeep();
extern bool alertSound,alertVibration;

extern dragon::DetectorSettings detector;
dragon::DeviceKey contactKey(const Contact& c);
enum DeviceRule:uint8_t { RuleNone=0,RuleIgnore=1,RuleWatch=2,RuleSnooze=4 };
uint8_t deviceRules(const dragon::DeviceKey& key);
bool toggleRule(const dragon::DeviceKey& key,DeviceRule flag);
bool ruleAt(size_t i,dragon::DeviceKey& key,uint8_t& flags);
void detectorBegin();
void detectorSave();
void setAdultMode(bool enabled);
void detectorLoop();
bool detectorCommand(const String& command);
// One notification per device visit, or per incident quiet period; repeats are silent.
bool emitDetection(Contact& c,Family family,Confidence confidence,const char* evidence,const dragon::Incident* incident=nullptr);
void historyRefresh(Contact& c,Family family,Confidence confidence,const char* evidence); // at most once a second
void visitTouch(const dragon::DeviceKey& key,uint32_t now); // every packet; extends a running visit only
void visitExpire(uint32_t now);
void visitListen(bool wifi,bool ble,uint32_t now); // which radios the radar is listening on now
void visitsPersist(); // RTC copy of running visits for deep sleep / reset
uint16_t alertRevision(); // changes with settings, rules and radio mode
void uiNotify(const char* title,const char* detail,const dragon::DeviceKey* key,bool watched);
void displayMac(const uint8_t* mac,char* out);
String displayName(const char* name);
bool huntDevice(const dragon::DeviceKey& key,uint8_t channel=0);
int findContact(const dragon::DeviceKey& key);
struct HistoryRecord {
  uint32_t magic=0,sequence=0,firstEpoch=0,lastEpoch=0,firstUptime=0,lastUptime=0,boot=0,encounters=0;
  dragon::DeviceKey key;
  uint8_t family=0,confidence=0,channel=0,reserved=0;
  int16_t peak=-127,rssi=-127;
  char name[64]{},evidence[128]{};
  uint32_t checksum=0;
};
constexpr size_t HISTORY_LIMIT=512,RULE_LIMIT=64;
extern HistoryRecord* historyRecords;
extern size_t historyCount;
extern bool historyReady;
void historyObserve(const Contact& c,Family family,Confidence confidence,const char* evidence);
void historyClear();
bool historyExport();
uint32_t wallTime();
void setWallTime(uint32_t epoch);
bool foxTransmit();
void setFoxTransmit(bool enabled);

void audioLoop();
void audioSave();
void audioAlert(Family family);
bool audioReady();
bool audioCommand(const String& command);
extern bool huntSound;
extern int audioFocus;

extern dragon::Stopwatch stopwatch;
extern uint8_t displayRotation;
extern int clockOffsetMinutes;
extern bool rtcAvailable;
void wearableBegin();
bool wearableCommand(const String& command);
uint64_t stopwatchNow();
bool configureClock(uint32_t epoch);
void configureClockOffset(int minutes);
void clockLocal(dragon::Calendar& date);
bool configureOrientation(int degrees); // saved clockwise angle
void boardSensorsBegin();
bool boardReadRtc(uint32_t& epoch);
bool boardWriteRtc(uint32_t epoch);
void boardRtcDiagnostics();
bool uiStopwatchKey(bool start,uint64_t at=0);
