// Shared CO5300/CST9217/AXP2101 adapter; variant wiring comes from board_pins.h.
#include "app.h"
#include "board_pins.h"
#include "touch_latch.h"
#ifdef BOARD_AMOLED_175C
#include "amoled175c_button.h"
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#include <esp_wifi.h>
#include <NimBLEDevice.h>
#endif
#include <lvgl.h>
#include <Wire.h>
#include <esp_heap_caps.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_co5300.h>
#ifdef BOARD_WAVESHARE_206
#include <SPI.h>
#include <esp32-hal-i2c.h>
#include "waveshare_206_touch.h"
#else
#include <TouchDrvCSTXXX.hpp>
#endif
#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>
#include <time.h>

static esp_lcd_panel_io_handle_t panelIo=nullptr;
static esp_lcd_panel_handle_t panel=nullptr;
#ifndef BOARD_WAVESHARE_206
static TouchDrvCST92xx touch;
#endif
static XPowersPMU power;
static bool touchReady=false,powerReady=false;
static volatile bool touchIrq=false;
static volatile uint32_t touchIrqs=0;
static uint32_t touchReads=0,touchDowns=0,touchUps=0,touchTimeouts=0,touchMaxReadUs=0;
static void IRAM_ATTR onTouch(){touchIrq=true;++touchIrqs;}
static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static uint32_t flushStarted=0,flushCount=0,flushTotalUs=0,flushMaxUs=0;

extern bool uiTouch(bool pressed,int x,int y);

// CO5300 only accepts windows that start on even and end on odd coordinates.
static void rounder(lv_disp_drv_t*,lv_area_t* area){
  area->x1&=~1;area->y1&=~1;area->x2|=1;area->y2|=1;
}
static void flush(lv_disp_drv_t* disp,const lv_area_t* area,lv_color_t* color_p){
  flushStarted=micros();
  // The completion callback releases LVGL's buffer only after DMA is finished.
  if(esp_lcd_panel_draw_bitmap(panel,area->x1,area->y1,area->x2+1,area->y2+1,color_p)!=ESP_OK)lv_disp_flush_ready(disp);
}
// LVGL reads touch once per UI pass, up to about 0.1 s apart on the radar, so
// the controller is also read while each display transfer is in flight
// (flushWait), and touchLatch queues what happened in between for LVGL.
static dragon::TouchLatch touchLatch;
#ifdef BOARD_WAVESHARE_206
static bool touchOk=true;
// FT3168 uses the FT5x06 register layout. A complete report includes the
// contact count and the event bits, so releases do not depend on interrupts.
// Polled at most every 10 ms.
static void touchPoll(){
  static uint32_t polledAt=0;static bool wasPressed=false;static dragon::Ft3168Contact contact;const uint32_t started=micros(),now=millis();
  if(touchReads&&now-polledAt<10)return;polledAt=now;
  uint8_t reg=0x02, packet[5]{};size_t count=0;
  touchOk=i2cWriteReadNonStop(0,TP_I2C_ADDR,&reg,1,packet,sizeof(packet),20,&count)==ESP_OK&&count==sizeof(packet);
  int x=touchLatch.x,y=touchLatch.y;
  bool pressed=contact.update(touchOk,touchOk&&dragon::ft3168Point(packet,sizeof(packet),x,y),now);
  ++touchReads;if(!touchOk)++touchTimeouts;touchMaxReadUs=std::max(touchMaxReadUs,uint32_t(micros()-started));
  if(pressed&&!wasPressed)++touchDowns;if(!pressed&&wasPressed)++touchUps;wasPressed=pressed;
  touchLatch.sample(pressed,x,y);
}
// A controller that stopped answering is retried only by LVGL's own reads.
static void flushWait(lv_disp_drv_t*){if(touchReady&&touchOk)touchPoll();}
static void touchRead(lv_indev_drv_t*,lv_indev_data_t* data){
  touchPoll();
  const auto step=touchLatch.read();
  data->point.x=step.x;data->point.y=step.y;data->state=step.pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
  data->continue_reading=step.more;
  if(!uiTouch(step.pressed,step.x,step.y))data->state=LV_INDEV_STATE_RELEASED;
}
#else
// The CST9217 sleeps between touches and NACKs polling, so only read after
// its interrupt. A missed release report is covered by the report timeout.
static void touchPoll(){
  static int16_t x[2],y[2];static bool pressed=false;static uint32_t lastReport=0;
  if(touchIrq){
    touchIrq=false;
    const uint32_t started=micros();++touchReads;
    if(touch.getPoint(x,y,1)>0){pressed=true;lastReport=millis();x[0]=constrain(x[0],0,SCREEN_RES-1);y[0]=constrain(y[0],0,SCREEN_RES-1);}
    else pressed=false;
    touchMaxReadUs=std::max(touchMaxReadUs,uint32_t(micros()-started));
  }else if(pressed && millis()-lastReport>200){pressed=false;++touchTimeouts;}
  else return;
  touchLatch.sample(pressed,x[0],y[0]);
}
static void flushWait(lv_disp_drv_t*){touchPoll();}
static void touchRead(lv_indev_drv_t*,lv_indev_data_t* data){
  static bool was=false;
  touchPoll();
  const auto step=touchLatch.read();
  if(step.pressed!=was){was=step.pressed;if(was){++touchDowns;Serial.printf("TOUCH %d %d\n",step.x,step.y);}else ++touchUps;}
  data->point.x=step.x;data->point.y=step.y;data->state=step.pressed?LV_INDEV_STATE_PRESSED:LV_INDEV_STATE_RELEASED;
  data->continue_reading=step.more;
  if(!uiTouch(step.pressed,step.x,step.y))data->state=LV_INDEV_STATE_RELEASED;
}
#endif
void amoledHardwareStatus(){Serial.printf("AMOLED_HARDWARE touch=%u pmu=%u irq=%lu reads=%lu downs=%lu ups=%lu timeouts=%lu read_max_us=%lu bus_hz=%lu flushes=%lu flush_total_us=%lu flush_max_us=%lu\n",touchReady,powerReady,touchIrqs,touchReads,touchDowns,touchUps,touchTimeouts,touchMaxReadUs,Wire.getClock(),flushCount,flushTotalUs,flushMaxUs);}
// 输入值为0-100
void set_brightness(uint8_t bri){if(panelIo){uint8_t value=uint16_t(constrain(bri,0,100))*255/100;esp_lcd_panel_io_tx_param(panelIo,0x02005100,&value,1);}}
int batteryPercent(){
  static uint32_t at=0;static int value=-1;
  if(!powerReady)return -1;
  if(!at || millis()-at>5000){at=millis();value=power.isBatteryConnect()?power.getBatteryPercent():-1;}
  return value;
}
bool batteryCharging(){return powerReady && power.isCharging();}
void scr_lvgl_init(){
  Wire.begin(IIC_SDA,IIC_SCL);Wire.setClock(400000);
#ifdef BOARD_WAVESHARE_206
  Wire.setTimeOut(20);
#endif
  powerReady=power.begin(Wire,AXP2101_SLAVE_ADDRESS,IIC_SDA,IIC_SCL);
  if(powerReady){power.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);power.clearIrqStatus();power.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);power.enableBattDetection();power.enableBattVoltageMeasure();power.enableVbusVoltageMeasure();}
#ifdef BOARD_WAVESHARE_206
  if(powerReady){
    power.disableTSPinMeasure();
    power.setChargeTargetVoltage(XPOWERS_AXP2101_CHG_VOL_4V2);
  }
#endif
  Serial.printf("PMU: %s\n",powerReady?"AXP2101 ready":"AXP2101 not found");

#ifdef BOARD_WAVESHARE_206
  constexpr size_t rows=32;
#else
  constexpr size_t rows=40;
#endif
  spi_bus_config_t bus{};bus.sclk_io_num=LCD_SCLK;bus.data0_io_num=LCD_SDIO0;bus.data1_io_num=LCD_SDIO1;
  bus.data2_io_num=LCD_SDIO2;bus.data3_io_num=LCD_SDIO3;bus.max_transfer_sz=SCREEN_WIDTH*rows*2;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
  esp_lcd_panel_io_spi_config_t io{};io.cs_gpio_num=LCD_CS;io.dc_gpio_num=-1;io.spi_mode=0;io.pclk_hz=40000000;
  io.trans_queue_depth=1;io.lcd_cmd_bits=32;io.lcd_param_bits=8;io.flags.quad_mode=true;io.user_ctx=&disp_drv;
  io.on_color_trans_done=[](esp_lcd_panel_io_handle_t,esp_lcd_panel_io_event_data_t*,void* ctx){
    uint32_t us=micros()-flushStarted;++flushCount;flushTotalUs+=us;flushMaxUs=std::max(flushMaxUs,us);
    lv_disp_flush_ready((lv_disp_drv_t*)ctx);return false;
  };
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST,&io,&panelIo));
  esp_lcd_panel_dev_config_t cfg{};cfg.reset_gpio_num=LCD_RESET;cfg.rgb_ele_order=LCD_RGB_ELEMENT_ORDER_RGB;cfg.bits_per_pixel=16;
#ifdef BOARD_WAVESHARE_206
  // Waveshare factory BSP, 3de8684. Native 410 x 502 window starts at column 22.
  static const uint8_t zero[]={0},qspi[]={0x80},scan[]={1,0xD1},control[]={0x20},hbm[]={0xFF};
  static const uint8_t columns[]={0,0x16,1,0xAF},rowsWindow[]={0,0,1,0xF5};
  static const co5300_lcd_init_cmd_t init[]={
    {0x11,nullptr,0,120},{0xC4,qspi,1,0},{0x44,scan,2,0},{0x35,zero,1,0},
    {0x53,control,1,10},{0x63,hbm,1,10},{0x51,zero,1,10},
    {0x2A,columns,4,0},{0x2B,rowsWindow,4,0}
  };
  static co5300_vendor_config_t vendor{};
  vendor.init_cmds=init;vendor.init_cmds_size=sizeof(init)/sizeof(init[0]);cfg.vendor_config=&vendor;
#endif
  ESP_ERROR_CHECK(esp_lcd_new_panel_co5300(panelIo,&cfg,&panel));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel,LCD_COL_OFFSET,0));
  ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel,false));ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel,true));set_brightness(50);
  Serial.printf("DISPLAY: CO5300 %dx%d\n",SCREEN_WIDTH,SCREEN_HEIGHT);

#ifndef BOARD_WAVESHARE_206
  touch.setPins(TP_RESET,TP_INT);
  touchReady=touch.begin(Wire,TP_I2C_ADDR,IIC_SDA,IIC_SCL);
  if(touchReady){touch.setMaxCoordinates(SCREEN_RES,SCREEN_RES);
#ifdef BOARD_AMOLED_216
  // Bench test on the 2.16 showed both axes inverted with the 1.75 mirroring, so it needs none.
  touch.setMirrorXY(false,false);
#else
  touch.setMirrorXY(true,true);
#endif
  pinMode(TP_INT,INPUT_PULLUP);attachInterrupt(digitalPinToInterrupt(TP_INT),onTouch,FALLING);Serial.printf("TOUCH: %s ready\n",touch.getModelName());}
  else Serial.println("TOUCH: CST9217 not found; side buttons remain available");

#else
  pinMode(TP_RESET,OUTPUT);digitalWrite(TP_RESET,LOW);delay(20);digitalWrite(TP_RESET,HIGH);delay(200);
  Wire.beginTransmission(TP_I2C_ADDR);touchReady=Wire.endTransmission()==0;
  if(touchReady){Wire.beginTransmission(TP_I2C_ADDR);Wire.write(0xA5);Wire.write(0);Wire.endTransmission();}
  Serial.printf("TOUCH: FT3168 %s\n",touchReady?"ready":"not found");
#endif
  auto* buffer=(lv_color_t*)heap_caps_malloc(rows*SCREEN_RES*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
  if(!buffer){Serial.println("Display buffer allocation failed");abort();}
  lv_init();
  lv_disp_draw_buf_init(&draw_buf,buffer,NULL,SCREEN_RES*rows);
  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res=SCREEN_WIDTH;disp_drv.ver_res=SCREEN_HEIGHT;
  disp_drv.flush_cb=flush;disp_drv.rounder_cb=rounder;disp_drv.wait_cb=flushWait;disp_drv.draw_buf=&draw_buf;
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type=LV_INDEV_TYPE_POINTER;indev_drv.read_cb=touchRead;
  lv_indev_drv_register(&indev_drv);
}

void boardBegin(){
  pinMode(BTN_PIN,INPUT_PULLUP);
#ifdef BOARD_WAVESHARE_206
  pinMode(10,INPUT); // SYS_OUT is high while PWR is pressed.
#endif
#ifdef BOARD_AMOLED_175C
  rtc_gpio_deinit(GPIO_NUM_3);pinMode(3,INPUT);
  Serial.printf("AMOLED_WAKE cause=%d epoch=%lu\n",esp_sleep_get_wakeup_cause(),wallTime());
#endif
}
#ifdef BOARD_AMOLED_175C
bool amoled175cSleep(unsigned seconds){
  // SYS_OUT is the inverted PWR button: GPIO3 is high while pressed.
  // Keep the PMU supply on so the ESP32 RTC timer continues across deep sleep.
  if(!powerReady||!panel||!panelIo||digitalRead(3)==HIGH)return false;
  if(esp_sleep_enable_ext0_wakeup(GPIO_NUM_3,1)!=ESP_OK)return false;
  if(seconds&&esp_sleep_enable_timer_wakeup(uint64_t(seconds)*1000000)!=ESP_OK){
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_EXT0);return false;
  }
  if(esp_lcd_panel_disp_on_off(panel,false)!=ESP_OK){
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);return false;
  }
  // DISPOFF alone leaves the panel running; SLPIN stops its internal supplies.
  if(esp_lcd_panel_io_tx_param(panelIo,0x02001000,nullptr,0)!=ESP_OK){
    esp_lcd_panel_disp_on_off(panel,true);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);return false;
  }
  detachInterrupt(TP_INT);if(touchReady)touch.sleep();
  digitalWrite(AUDIO_MUTE_PIN,LOW);
  esp_wifi_stop();NimBLEDevice::deinit(false);
  visitsPersist(); // devices still here after a short sleep do not alert again
  Serial.printf("AMOLED_SLEEP epoch=%lu timer=%u\n",wallTime(),seconds);
  Serial.flush();
  delay(120);
  esp_deep_sleep_start();return true;
}
#endif
void boardLoop(){
  static uint32_t polled=0;
  uint32_t now=millis();bool down=digitalRead(BTN_PIN)==LOW;
#ifdef BOARD_AMOLED_175C
  static dragon::Amoled175cButton boot;
  switch(boot.update(down,now)){
    case dragon::Amoled175cButtonEvent::Tap:uiAmoled175cKey(false);break;
    case dragon::Amoled175cButtonEvent::Sleep:uiAmoled175cSleep();break;
    default:break;
  }
#else
  static bool raw=false,stable=false;static uint32_t changed=0;
  if(down!=raw){raw=down;changed=now;}
  if(raw!=stable&&now-changed>=25){stable=raw;if(stable&&!uiStopwatchKey(true))uiShow("menu");}
#endif
#ifdef BOARD_WAVESHARE_206
  static bool powerRaw=false,powerStable=false;static uint32_t powerChanged=0;
  const bool powerDown=digitalRead(10)==HIGH;
  if(powerDown!=powerRaw){powerRaw=powerDown;powerChanged=now;}
  if(powerRaw!=powerStable&&now-powerChanged>=25){
    powerStable=powerRaw;if(powerStable&&!uiStopwatchKey(false))uiKey(true);
  }
#else
  if(powerReady&&now-polled>=50){
    polled=now;power.getIrqStatus();bool pressed=power.isPekeyShortPressIrq();power.clearIrqStatus();
#ifdef BOARD_AMOLED_175C
    if(pressed)uiAmoled175cKey(true);
#else
    if(pressed&&!uiStopwatchKey(false))uiKey(true);
#endif
  }
#endif
}
// Small checked I2C reads avoid accepting an uninitialized RTC date after a
// failed bus transaction. The 1.75C schematic does not populate the PCF85063
// fitted to the non-C 1.75. Probe it for hardware revisions that do provide one;
// never advertise an external RTC just because the ESP32 system clock is set.
// A detected PCF85063 stores UTC in 24-hour mode.
static bool rtcRead(uint8_t reg,uint8_t* data,size_t count){
  Wire.beginTransmission(0x51);Wire.write(reg);if(Wire.endTransmission(false)!=0)return false;
  if(Wire.requestFrom(uint8_t(0x51),uint8_t(count))!=count)return false;
  for(size_t i=0;i<count;++i)data[i]=Wire.read();return true;
}
static bool rtcWrite(uint8_t reg,const uint8_t* data,size_t count){Wire.beginTransmission(0x51);Wire.write(reg);Wire.write(data,count);return Wire.endTransmission()==0;}
void boardSensorsBegin(){
  uint8_t ctrl=0;rtcAvailable=false;
  for(unsigned attempt=0;attempt<3&&!rtcAvailable;++attempt){
    Wire.beginTransmission(0x51);
    if(Wire.endTransmission()==0)rtcAvailable=rtcRead(0,&ctrl,1);
    if(!rtcAvailable)delay(5);
  }
}
static int decodeBcd(uint8_t v){return (v&15)<=9&&(v>>4)<=9?(v>>4)*10+(v&15):-1;}
bool boardReadRtc(uint32_t& epoch){
  uint8_t ctrl=0,b[7]{};if(!rtcAvailable||!rtcRead(0,&ctrl,1)||(ctrl&0xa2)||!rtcRead(4,b,7)||(b[0]&0x80))return false;
  dragon::Calendar d{2000+decodeBcd(b[6]),decodeBcd(b[5]&31),decodeBcd(b[3]&63),decodeBcd(b[2]&63),decodeBcd(b[1]&127),decodeBcd(b[0]&127)};
  epoch=dragon::dateEpoch(d);return epoch!=0;
}
bool boardWriteRtc(uint32_t epoch){
  if(!rtcAvailable||!dragon::validEpoch(epoch))return false;time_t value=epoch;struct tm t{};gmtime_r(&value,&t);
  auto bcd=[](int v){return uint8_t((v/10)*16+v%10);};
  // Exit external-clock test/12h mode; preserve oscillator load calibration.
  uint8_t ctrl=0;if(!rtcRead(0,&ctrl,1))return false;ctrl=(ctrl&0x05)|0x20;
  if(!rtcWrite(0,&ctrl,1))return false;
  uint8_t b[]={bcd(t.tm_sec),bcd(t.tm_min),bcd(t.tm_hour),bcd(t.tm_mday),uint8_t(t.tm_wday),bcd(t.tm_mon+1),bcd(t.tm_year%100)};
  bool written=rtcWrite(4,b,7);ctrl&=~0x20;bool restarted=rtcWrite(0,&ctrl,1);
  uint32_t readback=0;return written&&restarted&&boardReadRtc(readback)&&readback>=epoch&&readback-epoch<=1;
}
void boardRtcDiagnostics(){
  uint8_t control=0,seconds=0;bool ok=rtcRead(0,&control,1)&&rtcRead(4,&seconds,1);
  Serial.printf("CLOCK_DIAGNOSTICS chip=PCF85063 io=%u control=%02x lost=%u\n",ok,control,(seconds&0x80)!=0);
}

#ifdef BOARD_WAVESHARE_206
#include "board_206_microphone.inc"
static SPIClass cardSpi(HSPI);
bool boardMountCard(){
  cardSpi.begin(2,3,1,17);
  return SD.begin(17,cardSpi,10000000,"/sdcard",12,false);
}
#endif
