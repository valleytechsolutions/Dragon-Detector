"""Run the production badge loader against old and native C5 files."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
work = root / '.work/c5-badge-test'
work.mkdir(parents=True, exist_ok=True)
badge = (root / 'firmware/src/badge.cpp').read_text()
loader = badge[badge.index('static bool ready='):badge.index('void badgeInit()')]
source = r'''
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <vector>
#define BOARD_WAVESHARE_C5_169
#define SCREEN_RES 240
#define SCREEN_WIDTH 240
#define SCREEN_HEIGHT 280
#define LV_IMG_CF_TRUE_COLOR 1
struct lv_obj_t {};
struct Preferences {};
struct lv_img_dsc_t {
  struct { int cf,w,h; } header;
  size_t data_size;
  const unsigned char* data;
};
void lv_img_cache_invalidate_src(void*) {}
void lv_img_set_src(lv_obj_t*,const void*) {}
void* ps_malloc(size_t n) { return malloc(n); }
static std::vector<unsigned char> fileBytes;
struct File {
  bool opened=false;
  size_t cursor=0;
  explicit operator bool() const { return opened; }
  size_t size() const { return fileBytes.size(); }
  size_t read(unsigned char* out,size_t count) {
    count=std::min(count,fileBytes.size()-cursor);
    memcpy(out,fileBytes.data()+cursor,count);cursor+=count;return count;
  }
  void close() {}
};
struct FS {
  bool exists(const char*) { return !fileBytes.empty(); }
  File open(const char*) { return {true,0}; }
} LittleFS;
bool badgeStockPixels(unsigned char* out,size_t n) { memset(out,0x33,n);return true; }
''' + loader + r'''
static void makeBadge(int width,int height) {
  fileBytes.assign(8+size_t(width)*height*2,0x77);
  memcpy(fileBytes.data(),"DDB1",4);
  fileBytes[4]=width;fileBytes[5]=width>>8;
  fileBytes[6]=height;fileBytes[7]=height>>8;
}
static void assertCentered(unsigned char value) {
  for(size_t i=0;i<240*280*2;i++) {
    const size_t row=i/(240*2);
    assert(pixels[i]==(row>=20 && row<260?value:0));
  }
}
int main() {
  ready=true;
  makeBadge(240,280);auto saved=fileBytes;
  assert(load());assert(fileBytes==saved);
  assert(image.header.w==240 && image.header.h==280);
  for(size_t i=0;i<image.data_size;i++)assert(pixels[i]==0x77);
  makeBadge(240,240);saved=fileBytes;
  assert(load());assertCentered(0x77);assert(fileBytes==saved);
  fileBytes.resize(30);saved=fileBytes;
  assert(load());assertCentered(0x33);assert(fileBytes==saved);
  makeBadge(280,240);assert(load());assertCentered(0x33);
  fileBytes.clear();assert(load());assertCentered(0x33);
  free(pixels);
}
'''
(work/'badge.cpp').write_text(source)
exe = work / ('badge.exe' if sys.platform=='win32' else 'badge')
subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-UNDEBUG',str(work/'badge.cpp'),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
print('PASS C5 native and legacy badges, black padding, invalid-file fallback, and saved-file preservation')
