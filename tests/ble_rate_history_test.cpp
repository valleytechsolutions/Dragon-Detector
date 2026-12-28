#include "ble_rate_history.h"
#include <cassert>
#include <cstdio>
#include <limits>

int main(){
  dragon::BleRateHistory<3> history;
  // Opening the analyzer must not count everything heard before the page opened.
  assert(!history.sample(12000,90000));
  assert(!history.sample(12999,90099));
  assert(history.count()==0);
  assert(history.sample(13000,90100));
  assert(history.count()==1&&history.latest()==100&&history.lastWindowMs()==1000);
  // A stalled renderer reports an average across its real window, not a spike.
  assert(history.sample(18000,90200));
  assert(history.latest()==20&&history.lastWindowMs()==5000);
  assert(history.sample(19000,90200));
  assert(history.latest()==0&&history.peak()==100);
  // A full circular history drops its oldest value and retains chronological order.
  assert(history.sample(20000,90240));
  assert(history.count()==3&&history.value(0)==20&&history.value(1)==0&&history.value(2)==40);
  assert(history.peak()==40&&history.value(3)==0);
  // Both cumulative counters and millis wrap on a long-running detector.
  history.clear();
  assert(history.count()==0&&history.peak()==0&&history.lastWindowMs()==0);
  assert(!history.sample(UINT32_MAX-500,UINT32_MAX-49));
  assert(history.sample(499,50));
  assert(history.latest()==100&&history.lastWindowMs()==1000);
  // Reopening starts a fresh baseline, even if counters changed while hidden.
  history.clear();assert(!history.sample(0,123));
  assert(history.sample(1500,125));assert(history.latest()==1);
  assert(history.sample(2500,125));assert(history.latest()==0);
  // Large deltas must not overflow the multiplication used for rate conversion.
  history.clear();assert(!history.sample(0,0));
  assert(history.sample(1000,UINT32_MAX));assert(history.latest()==UINT32_MAX);
  puts("PASS BLE observation rates: baseline, real elapsed windows, ring order, pauses and rollover");
}
