#ifdef BOARD_ESP_MOSAICO
#include <Arduino.h>
#include <bsp/esp_mosaico.h>
#include <atomic>
#include <cmath>

size_t voicePlaybackFill(int16_t* stereo,size_t frames);

namespace {
esp_codec_dev_handle_t speaker=nullptr,microphone=nullptr;
std::atomic<bool> inputEnabled{false};
bool speakerReady=false;
bool microphoneReady=false;
portMUX_TYPE toneLock=portMUX_INITIALIZER_UNLOCKED;
uint16_t frequency=0;uint8_t gain=0;uint32_t until=0;
void outputTask(void*){
  int16_t samples[512];float phase=0,amplitude=0;
  for(;;){
    if(!voicePlaybackFill(samples,256)){
      portENTER_CRITICAL(&toneLock);auto hz=frequency;auto volume=gain;auto end=until;portEXIT_CRITICAL(&toneLock);
      if(int32_t(millis()-end)>=0)hz=0;
      const float target=hz?volume*163.0f:0;
      for(unsigned i=0;i<256;++i){amplitude+=(target-amplitude)*0.015f;phase+=hz*6.283185307f/16000;if(phase>6.283185307f)phase-=6.283185307f;const int16_t value=int16_t(sinf(phase)*amplitude);samples[2*i]=samples[2*i+1]=value;}
    }
    if(esp_codec_dev_write(speaker,samples,sizeof(samples))!=ESP_CODEC_DEV_OK)vTaskDelay(pdMS_TO_TICKS(10));
  }
}
}
bool toneOutputBegin(){
  if(speakerReady)return true;
  speaker=bsp_audio_codec_speaker_init();
  if(!speaker)return false;
  microphone=bsp_audio_codec_microphone_init();
  esp_codec_dev_sample_info_t sample{};sample.sample_rate=16000;sample.bits_per_sample=16;sample.channel=2;
  // The ADC and DAC share the codec. Finish ADC setup or cleanup before starting output.
  if(microphone&&esp_codec_dev_open(microphone,&sample)==ESP_CODEC_DEV_OK){
    microphoneReady=esp_codec_dev_set_in_gain(microphone,24.0f)==ESP_CODEC_DEV_OK;
    if(!microphoneReady)esp_codec_dev_close(microphone);
  }
  if(esp_codec_dev_open(speaker,&sample)==ESP_CODEC_DEV_OK&&
     esp_codec_dev_set_out_vol(speaker,60)==ESP_CODEC_DEV_OK&&
     xTaskCreate(outputTask,"mosaico-audio",4096,nullptr,2,nullptr)==pdPASS){speakerReady=true;return true;}
  if(microphoneReady)esp_codec_dev_close(microphone);
  microphoneReady=false;
  esp_codec_dev_close(speaker);
  return false;
}
void toneOutput(uint16_t hz,uint16_t ms,uint8_t volume){portENTER_CRITICAL(&toneLock);frequency=hz;gain=volume;until=millis()+ms;portEXIT_CRITICAL(&toneLock);}
bool audioInputReady(){return microphoneReady;}
bool audioInputEnable(bool enabled){inputEnabled=enabled&&microphoneReady;return microphoneReady;}
size_t audioInputRead(void* data,size_t bytes,uint32_t){return inputEnabled&&esp_codec_dev_read(microphone,data,bytes)==ESP_CODEC_DEV_OK?bytes:0;}
void audioAmplifier(bool enabled){if(speakerReady)esp_codec_dev_set_out_mute(speaker,!enabled);}
#endif
