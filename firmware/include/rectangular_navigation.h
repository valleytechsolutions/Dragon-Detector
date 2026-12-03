#pragma once
#include <cstdlib>
namespace dragon {
struct WatchHomeSwipe {
  bool down=false,tracking=false,consumed=false;
  int x=0,y=0;
  bool update(bool pressed,int px,int py,int width,int height,bool allowed){
    if(!pressed){down=tracking=consumed=false;return false;}
    if(!down){down=true;x=px;y=py;tracking=allowed&&py>=height*4/5;}
    if(!allowed)tracking=false;
    if(tracking&&y-py>height/6&&y-py>std::abs(px-x)){
      tracking=false;consumed=true;return true;
    }
    return false;
  }
};
}
