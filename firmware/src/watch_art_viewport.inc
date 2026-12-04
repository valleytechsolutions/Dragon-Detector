// Reuse the round face's vector artwork at its original aspect ratio. Only the
// outer chapter and hand reach adapt to the rectangular panel.
static int watchOriginalScale(int value){return S(value);}
static int watchArtUnit=0,watchArtWidth=0,watchArtHeight=0;
static bool watchArtHands=false;
static unsigned watchArtLogoSlot=0;
static int watchArtScale(int value){return watchArtUnit?value*watchArtUnit/360:watchOriginalScale(value);}
#pragma push_macro("S")
#pragma push_macro("CENTER")
#undef S
#define S(value) watchArtScale(value)
#define CENTER S(180)
class WatchArtworkViewport {
  lv_draw_ctx_t* ctx;
  lv_area_t* oldBuffer;
  const lv_area_t* oldClip;
  lv_area_t buffer,clip;
public:
  WatchArtworkViewport(lv_draw_ctx_t* context,int width,int height,bool hands=false):ctx(context),oldBuffer(ctx->buf_area),oldClip(ctx->clip_area),buffer(*oldBuffer),clip(*oldClip){
    watchArtUnit=std::min(width,height);watchArtWidth=width;watchArtHeight=height;watchArtHands=hands;watchArtLogoSlot=0;
    const int dx=(width-watchArtUnit)/2,dy=(height-watchArtUnit)/2;
    buffer.x1-=dx;buffer.x2-=dx;buffer.y1-=dy;buffer.y2-=dy;
    clip.x1-=dx;clip.x2-=dx;clip.y1-=dy;clip.y2-=dy;
    ctx->buf_area=&buffer;ctx->clip_area=&clip;
  }
  ~WatchArtworkViewport(){ctx->buf_area=oldBuffer;ctx->clip_area=oldClip;watchArtUnit=0;watchArtHands=false;}
  WatchArtworkViewport(const WatchArtworkViewport&)=delete;
  WatchArtworkViewport& operator=(const WatchArtworkViewport&)=delete;
};
static lv_point_t watchArtChapter(float turns,int radius){
  const int inset=180-radius;
  const auto p=dragon::rectangularRay(turns,180,180,watchArtWidth*180/watchArtUnit-inset,watchArtHeight*180/watchArtUnit-inset);
  return {lv_coord_t(p.x),lv_coord_t(p.y)};
}
