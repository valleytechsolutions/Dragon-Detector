#include "app.h"
#ifdef BOARD_WAVESHARE_C5_169
#include <Wire.h>
#include <lvgl.h>
#include <driver/spi_master.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_heap_caps.h>
#include <time.h>

extern bool uiTouch(bool,int,int);

// Wiring and panel offset: Waveshare ESP32-C5-Touch-LCD-1.69 BSP.
namespace {
constexpr uint8_t Expander=0x20, Rtc=0x51, Gauge=0x55;
esp_lcd_panel_handle_t panel=nullptr;
SemaphoreHandle_t transferDone=nullptr;
lv_disp_draw_buf_t drawBuffer;
lv_disp_drv_t displayDriver;
uint32_t flushes=0,touchErrors=0,touchPresses=0;
uint32_t touchReads=0,touchReleases=0;
int16_t touchX=0,touchY=0;
uint8_t touchPoints=0,touchEvent=0;
struct TouchSample {int16_t x=0,y=0;bool down=false;};
constexpr uint8_t TouchQueueSize=8;
TouchSample latestTouch,touchEdges[TouchQueueSize];
uint8_t touchHead=0,touchCount=0;
uint32_t touchOverflow=0;
bool injected=false,injectedPress=false;int injectedX=0,injectedY=0;
bool touchReady=false;
uint8_t expanderOutput=2;
int battery=-1;
bool charging=false;
bool readRegisters(uint8_t address,uint8_t reg,uint8_t* bytes,size_t size){
  Wire.beginTransmission(address);Wire.write(reg);
  if(Wire.endTransmission(false)!=0)return false;
  if(Wire.requestFrom(address,uint8_t(size))!=size){while(Wire.available())Wire.read();return false;}
  for(size_t i=0;i<size;++i)bytes[i]=Wire.read();return true;
}
bool writeRegisters(uint8_t address,uint8_t reg,const uint8_t* bytes,size_t size){
  Wire.beginTransmission(address);Wire.write(reg);Wire.write(bytes,size);return Wire.endTransmission()==0;
}
bool writeRegister(uint8_t address,uint8_t reg,uint8_t value){return writeRegisters(address,reg,&value,1);}
void sampleTouch(){
  static uint32_t lastPoll=0,lastGood=0;
  const uint32_t now=millis();
  if(injected||now-lastPoll<12)return;
  lastPoll=now;
  ++touchReads;
  auto next=latestTouch;
  uint8_t bytes[6]{};
  if(readRegisters(TP_I2C_ADDR,1,bytes,sizeof(bytes))){
    lastGood=now;
    touchReady=true;
    touchPoints=bytes[1]&15;
    touchEvent=bytes[2]>>6;
    const int x=((bytes[2]&15)<<8)|bytes[3];
    const int y=((bytes[4]&15)<<8)|bytes[5];
    next.down=touchPoints==1&&x<SCREEN_RES&&y<SCREEN_HEIGHT;
    if(next.down){next.x=int16_t(x);next.y=int16_t(y);}
  }else{
    ++touchErrors;
    if(now-lastGood<80)return;
    next.down=false;
  }
  if(next.down!=latestTouch.down){
    if(touchCount==TouchQueueSize){
      touchHead=(touchHead+1)%TouchQueueSize;
      --touchCount;
      ++touchOverflow;
    }
    touchEdges[(touchHead+touchCount)%TouchQueueSize]=next;
    ++touchCount;
  }
  latestTouch=next;
}
bool transferComplete(esp_lcd_panel_io_handle_t,esp_lcd_panel_io_event_data_t*,void*){
  BaseType_t wake=pdFALSE;xSemaphoreGiveFromISR(transferDone,&wake);return wake==pdTRUE;
}
void flush(lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels){
  esp_err_t result=esp_lcd_panel_draw_bitmap(panel,area->x1,area->y1,area->x2+1,area->y2+1,pixels);
  if(result!=ESP_OK||xSemaphoreTake(transferDone,pdMS_TO_TICKS(1000))!=pdTRUE){
    Serial.println("FATAL C5 display transfer did not finish");abort();
  }
  ++flushes;lv_disp_flush_ready(driver);
  // Preserve taps that begin and end before LVGL finishes painting the frame.
  sampleTouch();
}
void readTouch(lv_indev_drv_t*,lv_indev_data_t* data){
  static bool down=false;
  TouchSample point;
  if(injected){
    point={int16_t(injectedX),int16_t(injectedY),injectedPress};
    if(!point.down)injected=false;
  }else{
    sampleTouch();
    point=latestTouch;
    if(touchCount){
      point=touchEdges[touchHead];
      touchHead=(touchHead+1)%TouchQueueSize;
      data->continue_reading=--touchCount>0;
    }
  }
  if(point.down&&!down)++touchPresses;
  if(!point.down&&down)++touchReleases;
  down=point.down;touchX=point.x;touchY=point.y;
  data->point.x=point.x;data->point.y=point.y;
  data->state=point.down?LV_INDEV_STATE_PR:LV_INDEV_STATE_REL;
  if(!uiTouch(point.down,point.x,point.y))data->state=LV_INDEV_STATE_REL;
}
int fromBcd(uint8_t v){return (v&15)<=9&&(v>>4)<=9?(v>>4)*10+(v&15):-1;}
uint8_t toBcd(unsigned v){return (v/10)*16+v%10;}
}
void testTouch(int x,int y,bool pressed){touchHead=touchCount=0;injected=true;injectedX=x;injectedY=y;injectedPress=pressed;}
void c5AudioPower(bool enabled){
  expanderOutput=enabled?(expanderOutput|1):(expanderOutput&~1);
  writeRegister(Expander,1,expanderOutput);
}
void boardBegin(){
  heap_caps_malloc_extmem_enable(1024);
  pinMode(BTN_PIN,INPUT_PULLUP);pinMode(TP_INT,INPUT_PULLUP);
  Wire.begin(IIC_SDA,IIC_SCL,400000);Wire.setTimeOut(15);
  // TCA9554 P0 enables the speaker; P1 resets touch. Preserve other outputs.
  uint8_t config=0xff;readRegisters(Expander,3,&config,1);
  readRegisters(Expander,1,&expanderOutput,1);expanderOutput&=~3;
  writeRegister(Expander,1,expanderOutput);writeRegister(Expander,3,config&~3);
  delay(20);expanderOutput|=2;writeRegister(Expander,1,expanderOutput);delay(100);
  uint8_t chip=0;touchReady=readRegisters(TP_I2C_ADDR,0xa7,&chip,1);
  writeRegister(TP_I2C_ADDR,0xfe,1); // CST816S: disable automatic sleep.
  Serial.printf("C5_BOARD touch=%u chip=%02x flash=%u psram=%u\n",touchReady,chip,ESP.getFlashChipSize(),ESP.getPsramSize());
}
void set_brightness(uint8_t value){ledcWrite(LCD_BACKLIGHT,unsigned(constrain(value,0,100))*255/100);}
void scr_lvgl_init(){
  constexpr unsigned Rows=10,Bytes=SCREEN_RES*Rows*sizeof(lv_color_t);
  auto* pixels=(lv_color_t*)heap_caps_calloc(1,Bytes,MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
  transferDone=xSemaphoreCreateBinary();
  if(!pixels||!transferDone){Serial.println("FATAL C5 display allocation");abort();}
  spi_bus_config_t bus{};bus.sclk_io_num=LCD_SCLK;bus.mosi_io_num=LCD_MOSI;bus.miso_io_num=-1;
  bus.quadwp_io_num=-1;bus.quadhd_io_num=-1;bus.max_transfer_sz=Bytes;
  ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST,&bus,SPI_DMA_CH_AUTO));
  esp_lcd_panel_io_spi_config_t io{};io.dc_gpio_num=LCD_DC;io.cs_gpio_num=LCD_CS;io.pclk_hz=40000000;
  io.lcd_cmd_bits=8;io.lcd_param_bits=8;io.spi_mode=0;io.trans_queue_depth=1;io.on_color_trans_done=transferComplete;
  esp_lcd_panel_io_handle_t handle=nullptr;
  ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST,&io,&handle));
  esp_lcd_panel_dev_config_t config{};config.reset_gpio_num=-1;config.rgb_ele_order=LCD_RGB_ELEMENT_ORDER_RGB;config.bits_per_pixel=16;
  ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(handle,&config,&panel));
  ESP_ERROR_CHECK(esp_lcd_panel_reset(panel));ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
  ESP_ERROR_CHECK(esp_lcd_panel_invert_color(panel,true));ESP_ERROR_CHECK(esp_lcd_panel_set_gap(panel,0,20));
  ESP_ERROR_CHECK(esp_lcd_panel_mirror(panel,false,false));
  ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(panel,true));
  ledcAttach(LCD_BACKLIGHT,5000,8);set_brightness(50);
  lv_init();lv_disp_draw_buf_init(&drawBuffer,pixels,nullptr,SCREEN_RES*Rows);
  lv_disp_drv_init(&displayDriver);displayDriver.hor_res=SCREEN_RES;displayDriver.ver_res=SCREEN_HEIGHT;
  displayDriver.draw_buf=&drawBuffer;displayDriver.flush_cb=flush;lv_disp_drv_register(&displayDriver);
  static lv_indev_drv_t input;
  lv_indev_drv_init(&input);
  input.type=LV_INDEV_TYPE_POINTER;
  input.read_cb=readTouch;
  if(auto* pointer=lv_indev_drv_register(&input))lv_timer_set_period(pointer->driver->read_timer,16);
  Serial.println("DISPLAY ST7789V2 240x280 SPI=40000000");
}
void boardLoop(){
  static bool raw=false,stable=false;static uint32_t changed=0,pressedAt=0,gaugeAt=0;static uint64_t changedUs=0,pressedUs=0;
  uint32_t now=millis();bool pressed=digitalRead(BTN_PIN)==LOW;
  if(pressed!=raw){raw=pressed;changed=now;changedUs=stopwatchNow();}
  if(raw!=stable&&now-changed>=25){stable=raw;if(stable){pressedAt=now;pressedUs=changedUs;}
    else if(now-pressedAt>=800)uiShow("radar");
    // A tap is known only at release (a hold opens the radar); the stopwatch takes the press time.
    else if(!uiStopwatchKey(true,pressedUs))uiShow("menu");
  }
  if(now-gaugeAt>=2000){gaugeAt=now;uint8_t soc[2]{},current[2]{},voltage[2]{};
    if(readRegisters(Gauge,0x2c,soc,2)&&readRegisters(Gauge,8,voltage,2)){
      unsigned mv=voltage[0]|(voltage[1]<<8),percent=soc[0]|(soc[1]<<8);
      battery=mv>=2500&&mv<=4500&&percent<=100?int(percent):-1;
    }else battery=-1;
    charging=battery>=0&&readRegisters(Gauge,0x0c,current,2)&&int16_t(current[0]|(current[1]<<8))>0;
  }
}
int batteryPercent(){return battery;}
bool batteryCharging(){return charging;}
void boardSensorsBegin(){uint8_t control=0;rtcAvailable=readRegisters(Rtc,0,&control,1);}
bool boardReadRtc(uint32_t& epoch){
  uint8_t control=0,b[7]{};
  if(!rtcAvailable||!readRegisters(Rtc,0,&control,1)||(control&0xa2)||!readRegisters(Rtc,4,b,7)||(b[0]&0x80))return false;
  int year=fromBcd(b[6]);if(year<0)return false;
  dragon::Calendar date{2000+year,fromBcd(b[5]&31),fromBcd(b[3]&63),fromBcd(b[2]&63),fromBcd(b[1]&127),fromBcd(b[0]&127)};
  epoch=dragon::dateEpoch(date);return epoch!=0;
}
bool boardWriteRtc(uint32_t epoch){
  if(!rtcAvailable||!dragon::validEpoch(epoch))return false;
  time_t value=epoch;tm date{};gmtime_r(&value,&date);uint8_t control=0;
  if(!readRegisters(Rtc,0,&control,1))return false;control=(control&5)|0x20;
  if(!writeRegister(Rtc,0,control))return false;
  uint8_t b[]{toBcd(date.tm_sec),toBcd(date.tm_min),toBcd(date.tm_hour),toBcd(date.tm_mday),uint8_t(date.tm_wday),toBcd(date.tm_mon+1),toBcd(date.tm_year%100)};
  bool written=writeRegisters(Rtc,4,b,7);bool restarted=writeRegister(Rtc,0,control&~0x20);
  uint32_t check=0;return written&&restarted&&boardReadRtc(check)&&check>=epoch&&check-epoch<=1;
}
void boardRtcDiagnostics(){
  uint8_t b[5]{};bool ok=readRegisters(Rtc,0,b,sizeof(b));
  Serial.printf("CLOCK_DIAGNOSTICS chip=PCF85063 io=%u control=%02x lost=%u\n",ok,b[0],(b[4]&0x80)!=0);
}
void c5HardwareStatus(){
  Serial.printf("C5_STATUS width=240 height=280 flushes=%lu touch=%u presses=%lu errors=%lu flash=%u psram=%u heap=%u largest=%u minimum=%u\n",flushes,touchReady,touchPresses,touchErrors,ESP.getFlashChipSize(),ESP.getPsramSize(),ESP.getFreeHeap(),heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL|MALLOC_CAP_8BIT),ESP.getMinFreeHeap());
  Serial.printf("C5_TOUCH reads=%lu releases=%lu x=%d y=%d points=%u event=%u irq=%u dropped_edges=%lu\n",touchReads,touchReleases,touchX,touchY,touchPoints,touchEvent,digitalRead(TP_INT),touchOverflow);
}
#endif
