#ifdef BOARD_ESP_MOSAICO
#include "app.h"
#include "mosaico_input.h"
#include "touch_latch.h"
#include "recon.h"
#include "wardrive.h"
#include "wardrive_upload.h"
#include "node_mode.h"
#include "voice_recorder.h"
#include <lvgl.h>
#include <bsp/esp_mosaico.h>
#include <esp_heap_caps.h>
#include <esp_sleep.h>
#include <cinttypes>

extern bool uiTouch(bool,int,int);
extern void uiMosaicoCancelTouch();
extern void audioAmplifier(bool);
bool alertSound=true,alertVibration=true;
namespace {
esp_lcd_panel_handle_t panel=nullptr;
esp_lcd_touch_handle_t touch=nullptr;
SemaphoreHandle_t transferDone=nullptr;
lv_disp_draw_buf_t drawBuffer;
lv_disp_drv_t displayDriver;
bsp_board_variant_t revision;
int battery=-1;
bool charging=false;
uint32_t flushCount=0,touchErrors=0;
lv_indev_t* pointer=nullptr;
dragon::MosaicoPointer contact;
uint32_t touchAttemptAt=0,touchAttempts=0,touchRecoveries=0;
bool touchAttempted=false;
esp_err_t touchLastError=ESP_OK;
dragon::TouchLatch latch;   // what the controller showed between two LVGL reads
bool touchCancelled=false;  // a cancelled gesture that the next LVGL read passes on
uint32_t touchPolledAt=0;
bool sensorsAttempted=false,batteryReady=false,imuReady=false,magReady[2]{};
uint32_t sensorsAttemptAt=0;
uint32_t motorUntil=0;
bool transferComplete(esp_lcd_panel_io_handle_t,esp_lcd_panel_io_event_data_t*,void*){
  BaseType_t wake=pdFALSE;xSemaphoreGiveFromISR(transferDone,&wake);return wake==pdTRUE;
}
// LVGL reads touch once per UI pass, and a pass that redraws much of the
// 480x480 screen can outlast a quick tap, so the controller is also read while
// each display transfer is in flight (at most every 10 ms) and latch queues
// what it showed for LVGL's next reads. A cancelled gesture drops the queue and
// starts it with a release, so LVGL's wait for a lift ends before a new touch.
void clearTouches(){const int16_t x=latch.x,y=latch.y;latch=dragon::TouchLatch{};latch.x=x;latch.y=y;latch.push(false);}
void touchPoll(uint32_t now){
  touchPolledAt=now;
  uint16_t x=0,y=0;bool down=false;
  auto sample=dragon::MosaicoPointer::Sample::Idle;
  if(touch){
    const esp_err_t result=esp_lcd_touch_read_data(touch);
    if(result==ESP_OK){
      esp_lcd_touch_point_data_t point{};
      uint8_t count=0;
      touchLastError=esp_lcd_touch_get_data(touch,&point,&count,1);
      if(touchLastError==ESP_OK){sample=dragon::MosaicoPointer::Sample::Report;if(count){x=point.x;y=point.y;down=true;}}
      else sample=dragon::MosaicoPointer::Sample::Fault;
    }
    else if(result!=ESP_ERR_NOT_FINISHED){touchLastError=result;sample=dragon::MosaicoPointer::Sample::Fault;}
  }
  const auto state=contact.update(sample,down,x,y,now);touchErrors=contact.errors;
  if(state.cancel){clearTouches();touchCancelled=true;}
  else latch.sample(state.down,state.x,state.y);
}
// A controller in a sustained fault is read again only by LVGL's own reads.
void touchWhileFlushing(){const uint32_t now=millis();if(touch&&!contact.sustainedFault(now)&&uint32_t(now-touchPolledAt)>=10)touchPoll(now);}
void flush(lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels){
  ESP_ERROR_CHECK(esp_lcd_panel_draw_bitmap(panel,area->x1,area->y1,area->x2+1,area->y2+1,pixels));
  touchWhileFlushing();
  if(xSemaphoreTake(transferDone,pdMS_TO_TICKS(1000))!=pdTRUE){Serial.println("FATAL Mosaico display transfer timeout");abort();}
  ++flushCount;lv_disp_flush_ready(driver);
}
void roundArea(lv_disp_drv_t*,lv_area_t* area){
  // The panel needs four-column alignment. Software rotation can swap the axes.
  area->x1&=~3;area->y1&=~3;area->x2|=3;area->y2|=3;
}
void tryTouch(uint32_t now){
  if(touchAttempted&&uint32_t(now-touchAttemptAt)<2000)return;
  touchAttempted=true;touchAttemptAt=now;++touchAttempts;
  if(touch&&contact.sustainedFault(now))contact.cancel(true);
  // Re-enter the controller's report page without resetting the shared bus or
  // deleting the BSP-owned handle. Startup failures leave no handle and retry.
  touchLastError=touch?esp_lcd_touch_exit_sleep(touch):bsp_touch_new(BSP_DISPLAY_ROTATE_0,&touch);
  if(touchLastError==ESP_OK&&touchAttempts>1)++touchRecoveries;
}
void readTouch(lv_indev_drv_t*,lv_indev_data_t* data){
  touchPoll(millis());
  if(touchCancelled){touchCancelled=false;uiMosaicoCancelTouch();if(pointer)lv_indev_wait_release(pointer);}
  const auto step=latch.read();
  data->point.x=step.x;data->point.y=step.y;data->continue_reading=step.more;
  data->state=step.pressed?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;
  if(!uiTouch(step.pressed,step.x,step.y))data->state=LV_INDEV_STATE_REL;
}
}
// A new view drops what the old one had queued.
void mosaicoResetPointer(){contact.viewChanged();clearTouches();uiMosaicoCancelTouch();if(pointer)lv_indev_wait_release(pointer);}
void boardBegin(){
  ESP_ERROR_CHECK(bsp_board_variant_get(&revision));
  ESP_ERROR_CHECK(bsp_power_init());
  ESP_ERROR_CHECK(bsp_power_set_vcc_3v3(true));
  ESP_ERROR_CHECK(bsp_i2c_init());
  pinMode(BTN_PIN,INPUT_PULLUP);
  ESP_ERROR_CHECK(bsp_motor_init());
  Serial.printf("BOARD_READY ESP-Mosaico revision=%s native_radio=1 storage=NAND\n",revision==BSP_BOARD_VARIANT_V1_0?"1.0":"1.1/1.2");
}
void set_brightness(uint8_t percent){if(panel)bsp_display_brightness_set(std::min<unsigned>(percent,100));}
void scr_lvgl_init(){
  transferDone=xSemaphoreCreateBinary();if(!transferDone)abort();
  const bsp_display_config_t config=BSP_DISPLAY_DEFAULT_CONFIG();
  ESP_ERROR_CHECK(bsp_display_new(&config,&panel));
  esp_lcd_panel_io_callbacks_t callbacks{};callbacks.on_color_trans_done=transferComplete;
  ESP_ERROR_CHECK(esp_lcd_panel_io_register_event_callbacks(bsp_display_get_panel_io(),&callbacks,nullptr));
  tryTouch(millis());
  if(touchLastError!=ESP_OK)Serial.printf("MOSAICO_TOUCH init_failed=%s; retrying\n",esp_err_to_name(touchLastError));
  constexpr size_t Rows=8,Pixels=SCREEN_WIDTH*Rows;
  auto* a=static_cast<lv_color_t*>(heap_caps_malloc(Pixels*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
  auto* b=static_cast<lv_color_t*>(heap_caps_malloc(Pixels*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA));
  if(!a||!b){Serial.println("FATAL Mosaico DMA buffers");abort();}
  lv_init();lv_disp_draw_buf_init(&drawBuffer,a,b,Pixels);
  lv_disp_drv_init(&displayDriver);displayDriver.hor_res=SCREEN_WIDTH;displayDriver.ver_res=SCREEN_HEIGHT;
  displayDriver.draw_buf=&drawBuffer;displayDriver.flush_cb=flush;displayDriver.rounder_cb=roundArea;lv_disp_drv_register(&displayDriver);
  static lv_indev_drv_t input;lv_indev_drv_init(&input);input.type=LV_INDEV_TYPE_POINTER;input.read_cb=readTouch;
  pointer=lv_indev_drv_register(&input);if(pointer)lv_timer_set_period(pointer->driver->read_timer,12);
  ESP_ERROR_CHECK(bsp_display_on());set_brightness(60);
}
void boardLoop(){
  static bool raw=false,stable=false;static uint32_t changed=0,pressedAt=0,gaugeAt=0;
  const uint32_t now=millis();const bool pressed=digitalRead(BTN_PIN)==LOW;
  if(!touch||contact.sustainedFault(now))tryTouch(now);
  static uint32_t lastAlert=0,lastFeedback=0;
  if(alertTotal!=lastAlert){lastAlert=alertTotal;
    if(alertVibration&&!detector.quiet&&(!lastFeedback||now-lastFeedback>=10000)){
      lastFeedback=now;bsp_motor_set_strength(40);motorUntil=now+80;
    }
  }
  if(pressed!=raw){raw=pressed;changed=now;}
  if(raw!=stable&&now-changed>=25){stable=raw;if(stable)pressedAt=now;
    else if(now-pressedAt>=800)uiShow("clock");
    else if(!uiStopwatchKey(true,stopwatchNow()))uiShow("menu");
  }
  if(motorUntil&&int32_t(now-motorUntil)>=0){bsp_motor_set(false);motorUntil=0;}
  if(now-gaugeAt>=2000){gaugeAt=now;bsp_battery_status_t status{};
    if(bsp_battery_read(&status)==ESP_OK&&status.voltage_mv>=2500&&status.voltage_mv<=4500&&status.state_of_charge<=100){battery=status.state_of_charge;charging=status.current_ma>0;}
    else {battery=-1;charging=false;}
  }
}
int batteryPercent(){return battery;}
bool batteryCharging(){return charging;}
void boardSensorsBegin(){
  rtcAvailable=false;
  const uint32_t now=millis();
  if(sensorsAttempted&&uint32_t(now-sensorsAttemptAt)<10000)return;
  sensorsAttempted=true;sensorsAttemptAt=now;
  if(!batteryReady)batteryReady=bsp_battery_init()==ESP_OK;
  if(!imuReady)imuReady=bsp_imu_get_handle()!=nullptr||bsp_imu_init()==ESP_OK;
  for(unsigned i=0;i<2;++i)if(!magReady[i])magReady[i]=bsp_magnetometer_init(static_cast<bsp_magnetometer_t>(i))==ESP_OK;
  Serial.printf("MOSAICO_SENSORS battery=%u imu=%u magnetometer0=%u magnetometer1=%u\n",batteryReady,imuReady,magReady[0],magReady[1]);
}
bool boardReadRtc(uint32_t&){return false;}
bool boardWriteRtc(uint32_t){return false;}
void boardRtcDiagnostics(){Serial.println("CLOCK_DIAGNOSTICS external_rtc=0 source=system usb_sync=1 wifi_sync=1");}
void mosaicoHardwareStatus(){
  Serial.printf("MOSAICO_STATUS size=480x480 flushes=%" PRIu32 " touch_errors=%" PRIu32
    " flash=%" PRIu32 " psram=%" PRIu32 " heap=%" PRIu32 "\n",
    flushCount,touchErrors,ESP.getFlashChipSize(),ESP.getPsramSize(),ESP.getFreeHeap());
  Serial.printf("MOSAICO_TOUCH ready=%u attempts=%" PRIu32 " recoveries=%" PRIu32 " cancelled=%" PRIu32 " awaiting_lift=%u last_error=%d\n",
    bool(touch),touchAttempts,touchRecoveries,contact.cancellations,contact.awaitingLift(),int(touchLastError));
  Serial.println("MOSAICO_CAPABILITIES external_rtc=0 sd=0 nand=1 native_radio=1 usb_files=1 usb_disk=0 module_apps=0 power_off=1 sleep=0");
  boardSensorsBegin();
  float ax=0,ay=0,az=0,gx=0,gy=0,gz=0;
  const bool started=imuReady&&bsp_imu_start(nullptr)==ESP_OK;
  if(started)delay(15);
  const bool accel=started&&bsp_imu_get_accel(&ax,&ay,&az)==ESP_OK;
  const bool gyro=started&&bsp_imu_get_gyro(&gx,&gy,&gz)==ESP_OK;
  if(started)bsp_imu_stop();
  Serial.printf("MOSAICO_IMU accel_valid=%u gyro_valid=%u accel_g=%.3f,%.3f,%.3f gyro_dps=%.3f,%.3f,%.3f\n",accel,gyro,double(ax),double(ay),double(az),double(gx),double(gy),double(gz));
  for(unsigned i=0;i<2;++i){struct bmm150_mag_data value{};
    const bool valid=magReady[i]&&bsp_magnetometer_read(static_cast<bsp_magnetometer_t>(i),&value)==ESP_OK;
    Serial.printf("MOSAICO_MAGNETOMETER id=%u valid=%u field_ut=%.3f,%.3f,%.3f\n",i,valid,double(value.x),double(value.y),double(value.z));
  }
}
bool mosaicoPowerOff(){
  if(stopwatch.running||reconRecording()||reconStorageBusy()||reconOwnsRadio()||wardriveBusy()||wardriveUploadBusy()||nodeBusy()||voiceRecording())return false;
  extern bool watcherCloseStorage();
  const bool wasLogging=loggingEnabled,wasRadio=radioEnabled;
  if(!voiceShutdown(1000)||!watcherCloseStorage())return false;
  if(bsp_nand_flash_enter_power_save()!=ESP_OK){loggingEnabled=wasLogging;return false;}
  audioStop();audioAmplifier(false);bsp_motor_set(false);motorUntil=0;setRadio(false);
  // BSP owns revision-aware power wiring and keeps GPIO57 open-drain. Never
  // drive it high. USB can keep the system powered despite this request.
  const esp_err_t result=bsp_power_set_shutdown(true);
  if(result==ESP_OK)delay(500);
  const esp_err_t released=bsp_power_set_shutdown(false),storageWake=bsp_nand_flash_exit_power_save();
  loggingEnabled=wasLogging&&storageWake==ESP_OK;setRadio(wasRadio);audioAmplifier(true);
  Serial.printf("MOSAICO_POWER still_on=1 shutdown=%d released=%d storage_wake=%d\n",int(result),int(released),int(storageWake));
  return false; // Battery power-off does not return; continued execution is failure.
}
#endif
