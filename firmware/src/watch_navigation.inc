// Clock swipes use total travel so a slow drag can still return.
static void watchGesture(lv_event_t* event){
  auto* input=lv_indev_get_act();
  if(!input)return;
#if defined(BOARD_WAVESHARE_C5_169) || (defined(BOARD_WAVESHARE_206) || defined(BOARD_ESP_MOSAICO))
  static lv_point_t start{};
  static bool tracking=false;
  const auto code=lv_event_get_code(event);
  if(code==LV_EVENT_PRESS_LOST||code==LV_EVENT_DELETE){tracking=false;return;}
  if(code!=LV_EVENT_PRESSED&&code!=LV_EVENT_PRESSING&&code!=LV_EVENT_RELEASED)return;
  lv_point_t point;lv_indev_get_point(input,&point);
  if(code==LV_EVENT_PRESSED){start=point;tracking=true;return;}
  if(!tracking)return;
  const int dx=point.x-start.x,dy=point.y-start.y;
  const int width=lv_disp_get_hor_res(nullptr),height=lv_disp_get_ver_res(nullptr);
  const bool back=start.y>=height/2&&dy<=-height/6&&-dy>std::abs(dx);
  const bool face=std::abs(dx)>=width/4&&std::abs(dx)>std::abs(dy);
  if(back||face){
    tracking=false;
    lv_indev_wait_release(input);
    if(back)go(watchReturnPage);
    else chooseWatch(dx<0?1:-1);
  }else if(code==LV_EVENT_RELEASED)tracking=false;
#else
  const auto direction=lv_indev_get_gesture_dir(input);
  lv_indev_wait_release(input);
  if(direction==LV_DIR_LEFT)chooseWatch(1);
  else if(direction==LV_DIR_RIGHT)chooseWatch(-1);
  else if(direction==LV_DIR_BOTTOM)go(Menu);
#endif
}
