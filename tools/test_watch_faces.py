"""Run the production watch page dots and between-second repaint choice on the host."""
from pathlib import Path
import argparse
import re
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
work = root / '.work/watch-face-tests'
work.mkdir(parents=True, exist_ok=True)
parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
src = root / 'firmware/src'
watch = (src / 'watch_faces.inc').read_text()
ui = (src / 'ui.cpp').read_text()
scale = re.search(r'#if defined\(BOARD_WAVESHARE_206\)\n#define S\(v\).*?#endif\n', ui, re.S).group(0)
dots = watch[watch.index('static constexpr uint8_t WatchFaces[]'):watch.index('static void watchText(')]
# The rectangular clock's artwork helpers need LVGL; the page dots do not use them.
dots = re.sub(r'#if [^\n]*\n#include "rectangular_clock_art.inc"\n#include "watch_art_viewport.inc"\n#endif\n', '', dots)
tick = watch[watch.index('static void watchTick()'):watch.index('static void updateTimerOrbit(')]
ids = [re.search(r'static constexpr unsigned MitmTheme=\d+,MitmWatch=\d+;', (src / 'mitm_theme.inc').read_text()).group(0),
       re.search(r'static constexpr unsigned CanCommanderTheme=\d+,CanCommanderWatch=\d+;', (src / 'can_commander_theme.inc').read_text()).group(0)]
# Capsule Corp (34) and Sparrows (35) are drawn from the calendar alone.
for name in ['capsule_theme.inc', 'sparrows_theme.inc']:
    text = (src / name).read_text()
    assert not re.search(r'watchFrameAt|millis\(|esp_random|rand\(', text), name
# On this branch the 2.06, C5 and Chain Captain draw every face with rectangularWatch.
# It animates the LockPickingDev panel and the dino (32) from watchFrameAt, and its
# details the containment beams (30), the m33k/MITM borders (33, 42) and the Can
# Commander dots (38); the round art it reuses animates Biscuit (8), Halehound (18) and
# the Nyan cat (23), whose sprite steps with watchFrameAt on all three.
rect = (src / 'rectangular_watch.inc').read_text()
assert 'lpdPanelWatch(ctx,d,valid,watchFrameAt)' in rect and 'rectangularDino(ctx,track,watchFrameAt' in rect
details = (src / 'rectangular_clock_details.inc').read_text()
for marker in ['watchFace==33||watchFace==42', 'if(watchFace==38){const int dy=int(watchFrameAt', 'if(watchFace==30){', 'case 8:watchMechanism', 'case 18:watchHale', 'case 23:watchNyan']:
    assert marker in details, marker
assert ('#if defined(BOARD_WAVESHARE_206) || defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)\n'
        '  if(watchArtUnit){nyanCat(ctx,176,232,2,watchFrameAt);return;}') in (src / 'community_dials.inc').read_text()
for name in ['containment_watch.inc', 'cyber_runner_watch.inc']:
    assert 'watchFrameAt' in (src / name).read_text(), name
assert 'python tools/test_watch_faces.py --cxx g++' in (root / '.github/workflows/build.yml').read_text(encoding='utf-8')

source = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>
#include "ui_palette.h"
#include "personal_theme_format.h"
using lv_coord_t=int16_t;
struct lv_draw_ctx_t{};struct lv_obj_t{};struct lv_area_t{lv_coord_t x1,y1,x2,y2;};
static int lv_disp_get_hor_res(void*){return 410;}
SCALE
IDS
static uint8_t watchFace=0;
static bool personalThemeReady(){return true;}
struct Dot{int x,y,r;uint32_t c;int opa;};
static std::vector<Dot> drawn;
static void disc(lv_draw_ctx_t*,int x,int y,int r,uint32_t c,int opa=255){drawn.push_back({x,y,r,c,opa});}
DOTS
static lv_obj_t dial,*watchDial=&dial;
static uint32_t clockMs=0,epochNow=1,watchFrameAt=0;
static unsigned full=0,partial=0;
static uint32_t millis(){return clockMs;}
static uint32_t wallTime(){return epochNow;}
static void pigTick(uint32_t){}
static void lv_obj_invalidate(lv_obj_t*){++full;}
static void lv_obj_invalidate_area(lv_obj_t*,const lv_area_t*){++partial;}
TICK
int main(){
 // Page dots: one row on the round glass, the current face always lit. The square
 // 2.16 keeps one dot per face; the 2.06 draws its own rectangular clock and no row.
#ifdef BOARD_AMOLED_216
 const unsigned shown=WatchCount;
#else
 const unsigned shown=std::min(WatchCount,15u);const double centre=(SCREEN_RES-1)/2.0,radius=SCREEN_RES/2.0;
#endif
#if defined(BOARD_WAVESHARE_206) || defined(BOARD_WAVESHARE_C5_169) || defined(BOARD_CHAIN_CAPTAIN)
#define RECTANGULAR_WATCH 1
#else
#define RECTANGULAR_WATCH 0
#endif
#if !RECTANGULAR_WATCH
 for(unsigned at=0;at<WatchCount;++at){
  watchFace=WatchFaces[at];assert(watchFacePosition()==at);drawn.clear();watchDots(nullptr,0xa1,0xb2);
  assert(drawn.size()==shown);unsigned lit=0,litIndex=0;
  for(unsigned i=0;i<drawn.size();++i){const auto& d=drawn[i];
   assert(d.y==S(338)&&d.r>=1);if(i)assert(d.x>drawn[i-1].x);
#ifdef BOARD_AMOLED_216
   assert(d.x-d.r>=0&&d.x+d.r<SCREEN_RES&&d.y+d.r<SCREEN_RES&&d.x==S(180+(int(i)*2-int(WatchCount-1))*3)); // on the square panel, spaced as before
#else
   assert(std::hypot(std::fabs(d.x-centre)+d.r,std::fabs(d.y-centre)+d.r)<=radius); // wholly on the glass
#endif
   if(d.c==0xa1){++lit;litIndex=i;assert(d.opa==255&&d.r>=drawn[0].r);}else assert(d.c==0xb2);}
  assert(lit==1);
  // The window starts at the list's start or ends at its end, or centres the current face.
  const unsigned first=at-litIndex;assert(first+shown<=WatchCount);
  assert(first==0||first+shown==WatchCount||litIndex==shown/2);
  assert((drawn.front().opa<255)==(first>0)&&(drawn.back().opa<255)==(first+shown<WatchCount));
 }
#endif
 // Between seconds only faces drawn from watchFrameAt repaint.
 std::vector<unsigned> moving;
 for(unsigned face:WatchFaces){
  watchFace=face;full=partial=0;++epochNow;watchTick();assert(full==1&&!partial); // a new second repaints every face
  full=0;for(int step=0;step<20;++step){clockMs+=50;watchTick();}
  if(full||partial)moving.push_back(face);
 }
#if RECTANGULAR_WATCH
 const std::vector<unsigned> expected={8,18,23,30,32,33,CanCommanderWatch,MitmWatch,dragon::LockPickingDevWatch};
#else
 const std::vector<unsigned> expected={8,18,30,31,32,33,CanCommanderWatch,MitmWatch,dragon::LockPickingDevWatch};
#endif
 std::vector<unsigned> sorted=moving;std::sort(sorted.begin(),sorted.end());auto want=expected;std::sort(want.begin(),want.end());
 assert(sorted==want);
#if RECTANGULAR_WATCH
 printf("PASS rectangular SCREEN_RES %d: %u faces, no page dots, %u faces repaint between seconds\n",SCREEN_RES,unsigned(WatchCount),unsigned(moving.size()));(void)shown;
#ifndef BOARD_AMOLED_216
 (void)centre;(void)radius;
#endif
#else
 printf("PASS SCREEN_RES %d%s: %u faces, %u page dots on the %s, %u faces repaint between seconds\n",SCREEN_RES,
#ifdef BOARD_AMOLED_216
  " (square 2.16)",unsigned(WatchCount),shown,"panel",
#else
  "",unsigned(WatchCount),shown,"glass",
#endif
  unsigned(moving.size()));
#endif
}
'''.replace('SCALE', scale).replace('IDS', '\n'.join(ids)).replace('DOTS', dots).replace('TICK', tick)
cpp = work / 'watch_faces_test.cpp'
cpp.write_text(source)
for variant in (['-DSCREEN_RES=240'], ['-DSCREEN_RES=360'], ['-DSCREEN_RES=412'], ['-DSCREEN_RES=466'], ['-DSCREEN_RES=480'],
                ['-DSCREEN_RES=480', '-DBOARD_AMOLED_216'], ['-DSCREEN_RES=410', '-DBOARD_WAVESHARE_206'],
                ['-DSCREEN_RES=240', '-DBOARD_WAVESHARE_C5_169'], ['-DSCREEN_RES=240', '-DBOARD_CHAIN_CAPTAIN']):
    exe = work / ('watch_faces_test' + ''.join(v.split('=')[-1] for v in variant) + ('.exe' if sys.platform == 'win32' else ''))
    subprocess.run(compiler + ['-std=c++17', '-O1', '-UNDEBUG', '-Wall', '-Wno-unused-function', '-I' + str(root / 'firmware/include'),
                               *variant, str(cpp), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
