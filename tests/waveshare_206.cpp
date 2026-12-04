#include "board_pins.h"
#include "wearable.h"
#include "waveshare_206_touch.h"
#include <cassert>
#include <vector>
#include "rectangular_layout.h"
#include "rectangular_clock_layout.h"
#include "rectangular_navigation.h"

int main(){
  static_assert(BOARD_HAS_MIC && BOARD_HAS_MP3 && AUDIO_I2S_DI_IO==42);
  for(auto size:{dragon::PixelPoint{410,502},dragon::PixelPoint{502,410}}){
    dragon::WatchHomeSwipe swipe;
    assert(!swipe.update(true,100,size.y-12,size.x,size.y,true));
    assert(swipe.update(true,100,size.y/2,size.x,size.y,true));
    assert(swipe.consumed&&!swipe.update(true,100,30,size.x,size.y,true));
    swipe.update(false,100,30,size.x,size.y,true);assert(!swipe.consumed);
    swipe.update(true,100,size.y-12,size.x,size.y,false);
    assert(!swipe.update(true,100,30,size.x,size.y,false));
    swipe.update(false,100,30,size.x,size.y,true);
    swipe.update(true,100,size.y/2,size.x,size.y,true);
    assert(!swipe.update(true,100,30,size.x,size.y,true));
  }
  for(auto dims:{dragon::PanelPoint{410,502},dragon::PanelPoint{502,410},dragon::PanelPoint{240,280},dragon::PanelPoint{280,240},dragon::PanelPoint{320,320}}){
    for(bool analog:{false,true}){
      const auto layout=dragon::rectangularClockLayout(dims.x,dims.y,analog);
      for(auto box:{layout.artwork,layout.time,layout.date,layout.status}){
        if(analog&&box.w==0){assert(box.h==0);continue;}
        assert(box.w>0&&box.h>0&&box.x>=0&&box.y>=0);
        assert(box.x+box.w<=dims.x&&box.y+box.h<=dims.y);
      }
      if(!analog){assert(layout.time.y+layout.time.h<layout.date.y);assert(layout.date.y+layout.date.h<=layout.status.y);}
      else {assert(layout.time.w==0&&layout.status.w==0);assert(layout.cy==dims.y/2);assert(layout.halfHeight==dims.y/2-layout.margin);}
      for(auto source:{dragon::PanelPoint{316,316},dragon::PanelPoint{80,180},dragon::PanelPoint{900,240}}){
        const auto fit=dragon::fitPanelArtwork(layout.artwork,source.x,source.y);
        assert(fit.x>=layout.artwork.x&&fit.y>=layout.artwork.y);
        assert(fit.x+fit.w<=layout.artwork.x+layout.artwork.w&&fit.y+fit.h<=layout.artwork.y+layout.artwork.h);
        assert(std::abs(fit.w*source.y-fit.h*source.x)<=std::max(source.x,source.y));
      }
      if(analog)for(int second=0;second<60;++second){
        auto tip=dragon::rectangularRay(second/60.f,layout.cx,layout.cy,layout.halfWidth-5,layout.halfHeight-6);
        assert(tip.x>=layout.margin&&tip.x<dims.x-layout.margin&&tip.y>=layout.margin);
        assert(tip.y<dims.y-layout.margin);
      }
    }
  }
  static_assert(SCREEN_WIDTH==410&&SCREEN_HEIGHT==502);
  static_assert(LCD_SCLK==11&&LCD_RESET==8&&LCD_COL_OFFSET==22);
  static_assert(TP_I2C_ADDR==0x38&&TP_RESET==9&&TP_INT==38);
  static_assert(BOARD_HAS_AUDIO&&BOARD_HAS_SD&&BOARD_SD_SPI);
  static_assert(AUDIO_I2S_MCK_IO==16&&AUDIO_I2S_BCK_IO==41&&AUDIO_I2S_DO_IO==40);
  // Every logical pixel must reach a distinct native pixel in each orientation.
  for(unsigned rotation=0;rotation<4;++rotation){
    const int width=(rotation&1)?502:410,height=(rotation&1)?410:502;
    std::vector<bool> visited(410*502);
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
      auto p=dragon::rotateRectPoint(x,y,410,502,rotation);
      assert(p.x>=0&&p.x<410&&p.y>=0&&p.y<502);
      assert(!visited[p.y*410+p.x]);visited[p.y*410+p.x]=true;
    }
    for(bool pixel:visited)assert(pixel);
  }
  for(auto dims:{dragon::PanelPoint{410,502},dragon::PanelPoint{502,410}}){
    auto field=dragon::rectangularRadarField(dims.x,dims.y);
    for(unsigned i=0;i<3;++i){
      const auto button=dragon::rectangularRadarButton(i,dims.x,dims.y);
      assert(button.w>=64&&button.h>=64&&button.y+button.h<=dims.y-14);
      assert(button.x>=14&&button.x+button.w<=dims.x-14);
      assert(field.y+field.h<=button.y-68);
      if(i) {
        const auto previous=dragon::rectangularRadarButton(i-1,dims.x,dims.y);
        assert(button.y==previous.y&&button.x>=previous.x+previous.w+10);
      }
    }
    for(int angle=0;angle<360;++angle){
      const auto outline=dragon::rectangularSweepOutline(angle*dragon::RadarTau/360,dims.x,dims.y);
      dragon::RadarRect bands[14];
      const unsigned n=dragon::outlineBands(&outline,1,40,5,std::max(dims.x,dims.y),bands,14);
      for(unsigned ray=1;ray<outline.n;++ray)for(int step=0;step<=20;++step){
        const int x=std::lround(outline.x[0]+(outline.x[ray]-outline.x[0])*step/20);
        const int y=std::lround(outline.y[0]+(outline.y[ray]-outline.y[0])*step/20);
        bool covered=false;
        for(unsigned i=0;i<n;++i)covered|=x>=bands[i].x1&&x<=bands[i].x2&&y>=bands[i].y1&&y<=bands[i].y2;
        assert(covered);
      }
    }
    for(int radius=0;radius<=180;++radius)for(int angle=0;angle<360;++angle){
      const float a=angle*0.0174532925f;
      auto p=dragon::rectangularRadarPoint(radius,std::cos(a),std::sin(a),dims.x,dims.y);
      assert(p.x>=field.x&&p.x<field.x+field.w&&p.y>=field.y&&p.y<field.y+field.h);
    }
    for(unsigned slot=0;slot<6;++slot){auto b=dragon::rectangularRadarLabel(slot,dims.x,dims.y);
      assert(b.x>=field.x&&b.y>=field.y&&b.x+b.w<=field.x+field.w&&b.y+b.h<=field.y+field.h);
      for(unsigned other=slot+1;other<6;++other){auto c=dragon::rectangularRadarLabel(other,dims.x,dims.y);assert(b.x+b.w<=c.x||c.x+c.w<=b.x||b.y+b.h<=c.y||c.y+c.h<=b.y);}
    }
    for(int minute=0;minute<60;++minute){auto p=dragon::rectangularRay(minute/60.f,dims.x/2,dims.y/2,dims.x/2-24,dims.y/2-80);assert(p.x>=24&&p.x<=dims.x-24&&p.y>=80&&p.y<=dims.y-80);}
  }
  int x=0,y=0;
  uint8_t packet[]={1,0x81,0x99,1,0xF5}; // contact at bottom-right
  assert(dragon::ft3168Point(packet,5,x,y)&&x==409&&y==501);
  packet[1]=0x41;assert(!dragon::ft3168Point(packet,5,x,y)); // release
  packet[1]=0xC1;assert(!dragon::ft3168Point(packet,5,x,y)); // reserved event
  packet[1]=0x81;packet[2]=0x9A;assert(!dragon::ft3168Point(packet,5,x,y));
  packet[2]=0x99;packet[4]=0xF6;assert(!dragon::ft3168Point(packet,5,x,y));
  packet[4]=0xF5;packet[0]=0;assert(!dragon::ft3168Point(packet,5,x,y));
  packet[0]=3;assert(!dragon::ft3168Point(packet,5,x,y));
  assert(!dragon::ft3168Point(packet,4,x,y)&&!dragon::ft3168Point(nullptr,5,x,y));
  dragon::Ft3168Contact contact;
  assert(!contact.update(false,false,0));
  assert(contact.update(true,true,100));
  assert(contact.update(false,false,140));
  assert(contact.update(false,false,189));
  assert(!contact.update(false,false,190));
  assert(contact.update(true,true,200));
  assert(!contact.update(true,false,201));
  assert(!contact.update(false,false,202));
  assert(contact.update(true,true,UINT32_MAX-20));
  assert(contact.update(false,false,30));
  assert(!contact.update(false,false,80));
}
