// ES7210: same 16 kHz, two-channel slave setup as the P4 recorder.
// Wiring: Waveshare ESP32-S3-Touch-AMOLED-2.06, GPIO42 I2S input.
namespace {
struct CodecWrite {uint8_t reg,value;};
constexpr uint8_t MicAddress=0x40;
constexpr CodecWrite micStartup[]={
  {0x00,0xFF},{0x00,0x41},{0x01,0x3F},{0x09,0x30},{0x0A,0x30},{0x23,0x2A},{0x22,0x0A},{0x20,0x0A},{0x21,0x2A},
  {0x40,0x43},{0x41,0x70},{0x42,0x70},{0x07,0x20},{0x02,0xC1},{0x01,0x34},{0x4B,0x00},{0x4C,0xFF},
  {0x43,0x18},{0x44,0x18},{0x45,0x00},{0x46,0x00},{0x12,0x00},{0x11,0x60},
};
// Power up: clocks for ADC 1/2, analog on, per-microphone power, then a state-machine restart.
constexpr CodecWrite micRun[]={
  {0x01,0x34},{0x06,0x00},{0x40,0x43},{0x47,0x08},{0x48,0x08},{0x49,0x08},{0x4A,0x08},{0x4B,0x00},{0x4C,0xFF},
  {0x43,0x18},{0x44,0x18},{0x40,0x43},{0x00,0x71},{0x00,0x41},
};
// Everything off: microphone power, bias and analog, all clocks.
constexpr CodecWrite micOff[]={
  {0x47,0xFF},{0x48,0xFF},{0x49,0xFF},{0x4A,0xFF},{0x4B,0xFF},{0x4C,0xFF},{0x40,0xC0},{0x01,0x7F},{0x06,0x07},
};
bool micWrite(uint8_t reg,uint8_t value){Wire.beginTransmission(MicAddress);Wire.write(reg);Wire.write(value);return Wire.endTransmission()==0;}
bool micRead(uint8_t reg,uint8_t& value){
  Wire.beginTransmission(MicAddress);Wire.write(reg);
  if(Wire.endTransmission(false)!=0||Wire.requestFrom(MicAddress,uint8_t(1))!=1)return false;
  value=Wire.read();return true;
}
bool micReady=false;uint32_t micStarts=0,micFailures=0;

}
bool amoled206MicBegin(){
  micReady=false;++micStarts;
  for(const auto& w:micStartup)if(!micWrite(w.reg,w.value)){++micFailures;return false;}
  uint8_t mode=0;if(!micRead(0x08,mode)||!micWrite(0x08,mode&~0x01)){++micFailures;return false;} // bit 0 clear: I2S slave
  for(const auto& w:micRun)if(!micWrite(w.reg,w.value)){++micFailures;return false;}
  micReady=true;return true;
}
void amoled206MicEnd(){for(const auto& w:micOff)micWrite(w.reg,w.value);micReady=false;}
