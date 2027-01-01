#pragma once
#include <stdint.h>

// LVGL reads the touch controller once per UI pass, and a pass that redraws
// the radar takes up to about 0.1 s, so a quick tap can begin and end between
// two reads and never reach LVGL. Drivers that also sample the controller
// between those reads queue what they saw here: a new contact as a press at
// its first point, where a moved contact was last seen before it lifted, and
// each lift as a release. LVGL takes one step per read and is asked to read
// again at once while steps remain, so it gets every tap in order, a release
// before the next press, and a drag's movement to judge as it would with
// faster reads. With nothing queued it gets the current contact. A full queue
// takes no more steps; the current contact still follows once it has drained.
// Plain logic, so tools/test_amoled175.py can run it on a workstation.
namespace dragon {
struct TouchLatch {
  struct Step { bool pressed, more; int16_t x, y; };
  static constexpr unsigned Depth = 8;  // two taps with a drag each
  Step steps[Depth]{};
  unsigned head = 0, count = 0;
  bool down = false;     // the latest sample
  int16_t x = 0, y = 0;  // where the contact was last seen
  Step last{};           // the newest step queued, or read with nothing queued
  void push(bool pressed) { if (count < Depth) { last = {pressed, false, x, y}; steps[(head + count++) % Depth] = last; } }
  // Every controller sample; the position counts only while pressed.
  void sample(bool pressed, int px, int py) {
    if (pressed) { x = int16_t(px); y = int16_t(py); if (!down) push(true); }
    else if (down) { if (last.pressed && (last.x != x || last.y != y)) push(true); push(false); }
    down = pressed;
  }
  // What LVGL is told now. `more` asks LVGL to read again at once.
  Step read() {
    Step s{down, false, x, y};
    if (count) { s = steps[head]; head = (head + 1) % Depth; --count; }
    else last = s;
    s.more = count || s.pressed != down;
    return s;
  }
};
}
