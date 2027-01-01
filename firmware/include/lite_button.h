#pragma once
#include <stdint.h>
namespace dragon {
enum class LitePress {None,Tap,Double,Hold};
class LiteButton {
  bool raw=true,stable=true,armed=false,held=false,pending=false,second=false;
  uint32_t changed=0,pressedAt=0,releasedAt=0,downAt=0,firstAt=0;
 public:
  // When the press behind the last event settled (a Double's first press), for
  // the stopwatch: Tap and Double are only known after the release, or later.
  uint32_t at=0;
  LitePress update(bool down,uint32_t now){
    if(down!=raw){raw=down;changed=now;}
    if(now-changed>=35&&stable!=raw){
      stable=raw;
      if(stable){if(armed){pressedAt=now;downAt=changed;held=false;second=pending&&now-releasedAt<300;}}
      else if(!armed){armed=true;}
      else if(!held){
        if(second){pending=false;second=false;at=firstAt;return LitePress::Double;}
        pending=true;releasedAt=now;firstAt=downAt;
      }
    }
    if(armed&&stable&&!held&&now-pressedAt>=800){held=true;pending=false;at=downAt;return LitePress::Hold;}
    if(pending&&!second&&now-releasedAt>=300){pending=false;at=firstAt;return LitePress::Tap;}
    return LitePress::None;
  }
  // at on a microsecond clock read just after now (millis() is esp_timer/1000).
  uint64_t atMicros(uint64_t nowUs,uint32_t now) const {return nowUs-uint64_t(uint32_t(now-at))*1000;}
};
}
