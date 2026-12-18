"""Check Mosaico codec startup and NAND mounting with stubbed BSP calls."""

from pathlib import Path
import subprocess
import sys
import tempfile


root = Path(__file__).resolve().parents[1]
headers = {
    "Arduino.h": r"""
#pragma once
#include <cstdint>
struct portMUX_TYPE {};
#define portMUX_INITIALIZER_UNLOCKED {}
inline void portENTER_CRITICAL(portMUX_TYPE*) {}
inline void portEXIT_CRITICAL(portMUX_TYPE*) {}
inline uint32_t millis() { return 0; }
inline unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }
inline void vTaskDelay(unsigned) {}
constexpr int pdPASS = 1;
int xTaskCreate(void (*task)(void*), const char*, unsigned, void*, int, void*);
struct Logger { void printf(const char*, const char*) {} };
inline Logger Serial;
inline const char* esp_err_to_name(int) { return "test error"; }
""",
    "bsp/esp_mosaico.h": r"""
#pragma once
#include <cstddef>
struct Codec { bool open = false; };
using esp_codec_dev_handle_t = Codec*;
struct esp_codec_dev_sample_info_t { unsigned sample_rate, bits_per_sample, channel; };
constexpr int ESP_CODEC_DEV_OK = 0;
Codec* bsp_audio_codec_speaker_init();
Codec* bsp_audio_codec_microphone_init();
int esp_codec_dev_open(Codec*, esp_codec_dev_sample_info_t*);
int esp_codec_dev_close(Codec*);
int esp_codec_dev_set_out_vol(Codec*, int);
int esp_codec_dev_set_in_gain(Codec*, float);
int esp_codec_dev_set_out_mute(Codec*, bool);
int esp_codec_dev_read(Codec*, void*, size_t);
int esp_codec_dev_write(Codec*, void*, size_t);
""",
    "FS.h": r"""
#pragma once
#include <cstdint>
#include <memory>
class VFSImpl {
 public:
  void mountpoint(const char* value) { path = value; }
  const char* path = nullptr;
};
namespace fs {
using FSImplPtr = std::shared_ptr<VFSImpl>;
class FS {
 public:
  explicit FS(FSImplPtr impl) : _impl(impl) {}
  const char* mountedAt() const { return _impl->path; }
 protected:
  FSImplPtr _impl;
};
}
""",
    "vfs_api.h": '#include "FS.h"\n',
    "mosaico_nand_storage.h": r"""
#pragma once
#include <cstdint>
using esp_err_t = int;
constexpr esp_err_t ESP_OK = 0;
esp_err_t mosaico_nand_storage_mount(const void*);
esp_err_t mosaico_nand_storage_info(uint64_t*, uint64_t*, bool (*)(void*), void*);
""",
}

source = r"""
#include "Arduino.h"
#include "bsp/esp_mosaico.h"
#include "mosaico_storage.h"
#include <cassert>
#include <string_view>

bool toneOutputBegin();
bool audioInputReady();
bool audioInputEnable(bool);
size_t audioInputRead(void*, size_t, uint32_t);
void audioAmplifier(bool);
size_t voicePlaybackFill(int16_t*, size_t) { return 0; }

enum class Fault { None, MissingMic, MicOpen, MicGain, Worker };
Fault fault = Fault::None;
Codec speaker, mic;
bool workerStarted = false;
bool muted = false;
bool nandMounted = false;
bool failMount = true;

Codec* bsp_audio_codec_speaker_init() { return &speaker; }
Codec* bsp_audio_codec_microphone_init() { return fault == Fault::MissingMic ? nullptr : &mic; }
int esp_codec_dev_open(Codec* codec, esp_codec_dev_sample_info_t* format) {
  assert(format->sample_rate == 16000 && format->bits_per_sample == 16 && format->channel == 2);
  if (codec == &mic && fault == Fault::MicOpen) return -1;
  codec->open = true;
  return 0;
}
int esp_codec_dev_close(Codec* codec) {
  if (codec == &mic && fault == Fault::MicGain) assert(!speaker.open);
  codec->open = false;
  return 0;
}
int esp_codec_dev_set_out_vol(Codec* codec, int) { assert(codec == &speaker && codec->open); return 0; }
int esp_codec_dev_set_in_gain(Codec* codec, float) {
  assert(codec == &mic && codec->open);
  return fault == Fault::MicGain ? -1 : 0;
}
int esp_codec_dev_set_out_mute(Codec* codec, bool mute) {
  assert(codec == &speaker && codec->open);
  muted = mute;
  return 0;
}
int esp_codec_dev_read(Codec* codec, void*, size_t) { assert(codec == &mic && codec->open); return 0; }
int esp_codec_dev_write(Codec*, void*, size_t) { return 0; }
int xTaskCreate(void (*)(void*), const char*, unsigned, void*, int, void*) {
  if (fault == Fault::Worker) return 0;
  workerStarted = true;
  return pdPASS;
}

int mosaico_nand_storage_mount(const void* config) {
  assert(config == nullptr);
  if (failMount) return -1;
  nandMounted = true;
  return 0;
}
int mosaico_nand_storage_info(uint64_t* total, uint64_t* used, bool (*)(void*), void*) {
  if (!nandMounted) return -1;
  *total = 50;
  *used = 20;
  return 0;
}

int main(int argc, char** argv) {
  assert(argc == 2);
  std::string_view scenario = argv[1];
  if (scenario == "mic-missing") fault = Fault::MissingMic;
  if (scenario == "mic-open") fault = Fault::MicOpen;
  if (scenario == "mic-gain") fault = Fault::MicGain;
  if (scenario == "worker") {
    fault = Fault::Worker;
    assert(!toneOutputBegin() && !speaker.open && !mic.open && !audioInputReady());
    audioAmplifier(false);
    fault = Fault::None;
  }
  assert(toneOutputBegin() && speaker.open && workerStarted);
  const bool inputAvailable = fault == Fault::None;
  assert(audioInputReady() == inputAvailable && mic.open == inputAvailable);
  assert(audioInputEnable(true) == inputAvailable);
  int16_t sample = 0;
  assert(audioInputRead(&sample, sizeof(sample), 100) == (inputAvailable ? sizeof(sample) : 0));
  audioInputEnable(false);
  assert(audioInputRead(&sample, sizeof(sample), 100) == 0);
  audioAmplifier(false);
  assert(muted);
  audioAmplifier(true);
  assert(!muted);

  assert(!mosaicoFiles.begin() && mosaicoFiles.mountedAt() == nullptr);
  assert(mosaicoFiles.totalBytes() == 0 && mosaicoFiles.usedBytes() == 0);
  failMount = false;
  assert(mosaicoFiles.begin() && std::string_view(mosaicoFiles.mountedAt()) == "/nand");
  assert(mosaicoFiles.totalBytes() == 50 && mosaicoFiles.cardSize() == 50);
  assert(mosaicoFiles.usedBytes() == 20);
}
"""

with tempfile.TemporaryDirectory() as temporary:
    work = Path(temporary)
    for filename, contents in headers.items():
        header = work / filename
        header.parent.mkdir(parents=True, exist_ok=True)
        header.write_text(contents, encoding="utf-8")
    test = work / "backends.cpp"
    test.write_text(source, encoding="utf-8")
    binary = work / ("backends.exe" if sys.platform == "win32" else "backends")
    subprocess.run(
        [sys.executable, "-m", "ziglang", "c++", "-std=c++17", "-DBOARD_ESP_MOSAICO",
         f"-I{work}", f"-I{root / 'firmware/include'}", str(test),
         str(root / "firmware/src/audio_esp_mosaico.cpp"),
         str(root / "firmware/src/mosaico_storage.cpp"), "-o", str(binary)],
        check=True,
    )
    for scenario in ("normal", "mic-missing", "mic-open", "mic-gain", "worker"):
        subprocess.run([str(binary), scenario], check=True)

print("Mosaico speaker fallback, microphone gating, task retry and NAND mount recovery passed.")
