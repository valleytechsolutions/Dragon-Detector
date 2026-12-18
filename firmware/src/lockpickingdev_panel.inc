// Native-panel placement for the LockPickingDev artwork only.
static void lpdPanelFill(lv_draw_ctx_t* ctx,int width,int height,bool trim=false){
  lv_draw_rect_dsc_t d;lv_draw_rect_dsc_init(&d);d.bg_color=color(LpdBlack);
  lv_area_t a{0,0,lv_coord_t(width-1),lv_coord_t(height-1)};lv_draw_rect(ctx,&d,&a);
  if(trim){d.bg_opa=LV_OPA_TRANSP;d.border_color=color(0x153b50);d.border_width=1;d.radius=10;
    a={5,5,lv_coord_t(width-6),lv_coord_t(height-6)};lv_draw_rect(ctx,&d,&a);}
}
class LpdPanelViewport {
  lv_draw_ctx_t* ctx;
  lv_area_t* oldBuffer;
  const lv_area_t* oldClip;
  lv_area_t buffer,clip;
public:
  LpdPanelViewport(lv_draw_ctx_t* context,int cx,int cy):ctx(context),oldBuffer(ctx->buf_area),oldClip(ctx->clip_area),buffer(*oldBuffer),clip(*oldClip){
    const int dx=cx-SCREEN_RES/2,dy=cy-SCREEN_RES/2;
    buffer.x1-=dx;buffer.x2-=dx;buffer.y1-=dy;buffer.y2-=dy;
    clip.x1-=dx;clip.x2-=dx;clip.y1-=dy;clip.y2-=dy;
    ctx->buf_area=&buffer;ctx->clip_area=&clip;
  }
  ~LpdPanelViewport(){ctx->buf_area=oldBuffer;ctx->clip_area=oldClip;}
  LpdPanelViewport(const LpdPanelViewport&)=delete;
  LpdPanelViewport& operator=(const LpdPanelViewport&)=delete;
};
static void lpdPanelWatch(lv_draw_ctx_t* ctx,const dragon::Calendar& date,bool valid,uint32_t now){
  const int w=lv_disp_get_hor_res(nullptr),h=lv_disp_get_ver_res(nullptr);
  lpdPanelFill(ctx,w,h,true);
  LpdPanelViewport viewport(ctx,w/2,h/2);lpdWatch(ctx,date,valid,now);
}
static void lpdPanelRadar(lv_draw_ctx_t* ctx,int cx,int cy,uint32_t now){
  lpdPanelFill(ctx,lv_disp_get_hor_res(nullptr),lv_disp_get_ver_res(nullptr));
  LpdPanelViewport viewport(ctx,cx,cy);lpdRadarField(ctx);
  lpdRadarSweep(ctx,.25f+(now%6000)/6000.f,now);
}
static void lpdPanelTimerHeader(lv_draw_ctx_t* ctx){
  const int w=lv_disp_get_hor_res(nullptr);const bool compact=w<=280;
  const int y=compact?31:38,height=compact?36:48,textY=compact?54:68;
  lpdLogo(ctx,w*180.f/SCREEN_RES,y*360.f/SCREEN_RES,height*360.f/SCREEN_RES,0);
  lv_draw_label_dsc_t d;lv_draw_label_dsc_init(&d);d.color=color(0xb6e6e3);d.font=LpdTitle;d.align=LV_TEXT_ALIGN_CENTER;
  const lv_area_t a{12,lv_coord_t(textY),lv_coord_t(w-13),lv_coord_t(textY+LpdTitle->line_height+2)};
  lv_draw_label(ctx,&d,&a,"LOCKSPORT TIMER",nullptr);
}
