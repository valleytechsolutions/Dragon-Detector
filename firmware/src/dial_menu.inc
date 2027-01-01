enum class DialMenu {Closed,Main,Tools,Settings,Themes,Time,Date,Brightness,Modes,BadUsb,BadUsbScripts,BadUsbPreview};
extern void set_brightness(uint8_t);
static DialMenu dialMenu=DialMenu::Closed;
static int dialChoice=0,dialFirstRow=0,dialBrightness=100,dialOldBrightness=100;
static bool dialEditing=false;
static lv_obj_t* dialScriptPreview=nullptr;
static bool dialBadUsbMenu(DialMenu menu){return menu==DialMenu::BadUsb||menu==DialMenu::BadUsbScripts||menu==DialMenu::BadUsbPreview;}
static dragon::Calendar dialEditDate;
static lv_obj_t *dialPanel=nullptr,*dialMenuTitle,*dialMenuNote,*dialMenuHint,*dialMenuRows[5],*dialMenuLabels[5],*dialMenuButton;
static void dialMenuRefresh();
static void dialMenuSelect();
static bool dialThemeAllowed(unsigned theme){return radarThemeActive(theme)&&theme!=dragon::PersonalThemeId;}
static unsigned dialThemeAt(int choice){for(unsigned i=0;i<RadarThemeCount;++i)if(dialThemeAllowed(i)&&choice--==0)return i;return 0;}
static int dialThemeCount(){int count=0;for(unsigned i=0;i<RadarThemeCount;++i)if(dialThemeAllowed(i))++count;return count;}
static const char* dialThemeLabel(unsigned theme){if(!dialThemeAllowed(theme))return "";return theme==9?"CI / McNally":theme==26?"CI / LPL":radarThemeNames[theme];}
static int dialMenuCount(){switch(dialMenu){case DialMenu::Main:return 6;case DialMenu::Tools:return badusbSupported()?6:5;case DialMenu::Modes:return 3;case DialMenu::BadUsb:return 5;case DialMenu::BadUsbScripts:return badusbCount()+1;case DialMenu::Settings:return 6;case DialMenu::Themes:return dialThemeCount();case DialMenu::Time:case DialMenu::Date:return 5;default:return 1;}}
static bool dialMenuVisible(){return dialMenu!=DialMenu::Closed;}
static void dialMenuClose(){
  if(dialBadUsbMenu(dialMenu)&&badusbStatus().running)badusbStop();
  if(dialMenu==DialMenu::Brightness){dialBrightness=dialOldBrightness;set_brightness(dialBrightness);}
  dialMenu=DialMenu::Closed;dialEditing=false;lv_obj_add_flag(dialPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_invalidate(root);
}
static void dialMenuOpen(DialMenu menu){
  // Leaving Brightness any way (USB 'screen menu/tools/settings' too) ends an unsaved preview.
  if(dialMenu==DialMenu::Brightness){dialBrightness=dialOldBrightness;set_brightness(dialBrightness);}
  if(dialBadUsbMenu(dialMenu)&&menu!=dialMenu&&badusbStatus().running)badusbStop();
  if(dialBadUsbMenu(menu)&&!dialBadUsbMenu(dialMenu)){badusbRefresh();if(!badusbStatus().selected&&badusbCount())badusbSelect(0);}
  dialMenu=menu;dialChoice=0;dialEditing=false;noticeAt=0;if(notice)lv_obj_add_flag(notice,LV_OBJ_FLAG_HIDDEN);
  if(menu==DialMenu::Time||menu==DialMenu::Date){clockLocal(dialEditDate);if(!wallTime())dialEditDate={2026,1,1,12,0,0};}
  if(menu==DialMenu::Brightness)dialOldBrightness=dialBrightness;
  if(menu==DialMenu::BadUsbScripts){badusbRefresh();auto state=badusbStatus();for(unsigned i=0;i<badusbCount();++i)if(state.selected&&!strcmp(state.name,badusbName(i))){dialChoice=i;break;}}
  if(menu==DialMenu::Themes)for(int i=0;i<dialMenuCount();++i)if(dialThemeAt(i)==radarTheme)dialChoice=i;
  lv_obj_clear_flag(dialPanel,LV_OBJ_FLAG_HIDDEN);lv_obj_move_foreground(dialPanel);dialMenuRefresh();
}
static void dialMenuCreate(){
  dialBrightness=prefsReady?constrain(litePrefs.getUChar("brightness",100),10,100):100;set_brightness(dialBrightness);
  dialMenuButton=lv_btn_create(root);lv_obj_set_size(dialMenuButton,96,25);lv_obj_set_pos(dialMenuButton,72,205);
  auto* caption=lv_label_create(dialMenuButton);lv_label_set_text(caption,"MENU");lv_obj_center(caption);lv_obj_set_style_text_font(caption,&lv_font_montserrat_12,0);
  lv_obj_add_event_cb(dialMenuButton,[](lv_event_t*){dialMenuOpen(DialMenu::Main);},LV_EVENT_SHORT_CLICKED,nullptr);
  dialPanel=lv_obj_create(root);lv_obj_remove_style_all(dialPanel);lv_obj_set_size(dialPanel,240,240);lv_obj_clear_flag(dialPanel,LV_OBJ_FLAG_SCROLLABLE);lv_obj_add_flag(dialPanel,LV_OBJ_FLAG_CLICKABLE);
  auto label=[](lv_obj_t* parent,int y,int width,const lv_font_t* font){auto* o=lv_label_create(parent);lv_obj_set_size(o,width,LV_SIZE_CONTENT);lv_obj_set_pos(o,(240-width)/2,y);lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);lv_obj_set_style_text_font(o,font,0);lv_label_set_long_mode(o,LV_LABEL_LONG_DOT);return o;};
  dialMenuTitle=label(dialPanel,20,142,&lv_font_montserrat_14);dialMenuNote=label(dialPanel,40,160,&lv_font_montserrat_10);dialMenuHint=label(dialPanel,214,124,&lv_font_montserrat_10);
  lv_label_set_long_mode(dialMenuNote,LV_LABEL_LONG_SCROLL_CIRCULAR); // a message wider than the glass scrolls instead of being cut
  for(int i=0;i<5;++i){
    auto* row=dialMenuRows[i]=lv_btn_create(dialPanel);lv_obj_remove_style_all(row);lv_obj_set_pos(row,37,56+i*30);lv_obj_set_size(row,166,28);lv_obj_add_flag(row,LV_OBJ_FLAG_CLICKABLE);
    dialMenuLabels[i]=lv_label_create(row);lv_obj_set_size(dialMenuLabels[i],156,LV_SIZE_CONTENT);lv_label_set_long_mode(dialMenuLabels[i],LV_LABEL_LONG_DOT);lv_obj_set_style_text_align(dialMenuLabels[i],LV_TEXT_ALIGN_CENTER,0);lv_obj_set_style_text_font(dialMenuLabels[i],&lv_font_montserrat_14,0);
    lv_obj_add_event_cb(row,[](lv_event_t* e){int row=int(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));if(dialEditing&&dialChoice!=dialFirstRow+row)dialEditing=false;dialChoice=dialFirstRow+row;dialMenuSelect();},LV_EVENT_SHORT_CLICKED,reinterpret_cast<void*>(intptr_t(i)));
  }
  dialScriptPreview=label(dialPanel,62,166,&lv_font_montserrat_10);lv_obj_set_height(dialScriptPreview,118);lv_label_set_long_mode(dialScriptPreview,LV_LABEL_LONG_DOT);lv_obj_set_style_text_align(dialScriptPreview,LV_TEXT_ALIGN_LEFT,0);lv_obj_add_flag(dialScriptPreview,LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_flag(dialPanel,LV_OBJ_FLAG_HIDDEN);
}
static void dialMenuRefresh(){
  if(!dialMenuVisible())return;const auto& p=themeUiColors(radarTheme);char value[160];
  lv_obj_set_style_bg_color(dialPanel,color(p.bg),0);lv_obj_set_style_bg_opa(dialPanel,LV_OPA_COVER,0);
  const char* title=dialBadUsbMenu(dialMenu)?(dialMenu==DialMenu::BadUsbScripts?"SCRIPTS":dialMenu==DialMenu::BadUsbPreview?"PREVIEW":"BADUSB"):dialMenu==DialMenu::Main?"MENU":dialMenu==DialMenu::Tools?"TOOLS":dialMenu==DialMenu::Settings?"SETTINGS":dialMenu==DialMenu::Themes?"THEMES":dialMenu==DialMenu::Time?"SET TIME":dialMenu==DialMenu::Date?"SET DATE":dialMenu==DialMenu::Modes?"MODES":"BRIGHTNESS";
  lv_label_set_text(dialMenuTitle,title);lv_obj_set_style_text_color(dialMenuTitle,color(p.ink),0);
  snprintf(value,sizeof(value),dialEditing?"Turn to adjust / press done":"%d / %d",dialChoice+1,dialMenuCount());if(!dialBadUsbMenu(dialMenu))lv_label_set_text(dialMenuNote,value);lv_obj_set_style_text_color(dialMenuNote,color(p.muted),0);
  // BadUSB status and a refused node start under Modes scroll; other notes are short.
  auto noteMode=dialBadUsbMenu(dialMenu)||dialMenu==DialMenu::Modes?LV_LABEL_LONG_SCROLL_CIRCULAR:LV_LABEL_LONG_DOT;if(lv_label_get_long_mode(dialMenuNote)!=noteMode)lv_label_set_long_mode(dialMenuNote,noteMode);
  if(dialBadUsbMenu(dialMenu)){auto state=badusbStatus();if(state.running)snprintf(value,sizeof(value),"RUNNING / line %u",state.line);else snprintf(value,sizeof(value),"%s / %s",!state.keyboardMode?"USB serial":state.connected?"Keyboard ready":"Keyboard waiting",state.message);if(strcmp(lv_label_get_text(dialMenuNote),value))lv_label_set_text(dialMenuNote,value);}
  lv_label_set_text(dialMenuHint,"HOLD TO GO BACK");lv_obj_set_style_text_color(dialMenuHint,color(p.muted),0);
  dialFirstRow=std::max(0,std::min(dialChoice-2,dialMenuCount()-5));
  static const char* mainItems[]={"Radar","Clock","Tools","Themes","Settings","Close"};
  static const char* toolItems[]={"Stopwatch","Signals / Hunt","Device status","Modes","BadUSB","Back"};
  static const char* badusbItems[]={"Choose script","Preview","RUN selected","STOP","Back"};
  static const char* modeItems[]={NodeBiscuitName,NodeJcmkName,"Back"};
  static const char* settingItems[]={"Time","Date","Brightness","Sound","Adult Mode (18+)","Back"};
  for(int row=0;row<5;++row){int item=dialFirstRow+row;auto* button=dialMenuRows[row];if(item>=dialMenuCount()){lv_obj_add_flag(button,LV_OBJ_FLAG_HIDDEN);continue;}lv_obj_clear_flag(button,LV_OBJ_FLAG_HIDDEN);
    const char* name="";
    if(dialMenu==DialMenu::Main)name=mainItems[item];else if(dialMenu==DialMenu::Tools)name=item==0&&liteLocksport()?"Locksport timer":toolItems[item==4&&!badusbSupported()?5:item];
    else if(dialMenu==DialMenu::Modes)name=modeItems[item];
    else if(dialMenu==DialMenu::Settings){name=settingItems[item];if(item==3){snprintf(value,sizeof(value),"Sound level: %s",dragon::audioLevelLabel(audioLevel()));name=value;}if(item==4){snprintf(value,sizeof(value),"18+ Mode: %s",detector.enabled(Family::Adult)?"ON":"OFF");name=value;}}
    else if(dialMenu==DialMenu::BadUsb){name=badusbItems[item];if(item==0){auto state=badusbStatus();if(state.selected)name=state.name;}
      // Normal mode restarts as a keyboard; Back leaves keyboard mode by restarting.
      if(item==2&&!badusbKeyboardMode())name="Keyboard mode";if(item==4&&badusbKeyboardMode())name="Exit keyboard";}
    else if(dialMenu==DialMenu::BadUsbScripts)name=item<int(badusbCount())?badusbName(item):"Back";
    else if(dialMenu==DialMenu::BadUsbPreview)name="Back";
    else if(dialMenu==DialMenu::Themes)name=dialThemeLabel(dialThemeAt(item));
    else if(dialMenu==DialMenu::Brightness){snprintf(value,sizeof(value),"%d%%  /  press to save",dialBrightness);name=value;}
    else if(item==3)name=dialMenu==DialMenu::Time?"Save time":"Save date";
    else if(item==4)name="Cancel";
    else{bool date=dialMenu==DialMenu::Date;const char* field=date?(item==0?"Year":item==1?"Month":"Day"):(item==0?"Hour":item==1?"Minute":"Second");int n=date?(item==0?dialEditDate.year:item==1?dialEditDate.month:dialEditDate.day):(item==0?dialEditDate.hour:item==1?dialEditDate.minute:dialEditDate.second);snprintf(value,sizeof(value),"%s: %02d%s",field,n,dialEditing&&item==dialChoice?"  <>":"");name=value;}
    lv_obj_set_y(button,dialMenu==DialMenu::BadUsbPreview?184:56+row*30);
    bool enable=true;if(dialMenu==DialMenu::BadUsb){auto state=badusbStatus();if(item==2)enable=state.selected&&!state.running&&(state.connected||!state.keyboardMode);if(item==3)enable=state.running;if(item<2)enable=!state.running;}
    if(enable)lv_obj_clear_state(button,LV_STATE_DISABLED);else lv_obj_add_state(button,LV_STATE_DISABLED);
    lv_label_set_text(dialMenuLabels[row],name);lv_obj_center(dialMenuLabels[row]);lv_obj_set_style_text_color(dialMenuLabels[row],color(p.ink),0);
    lv_obj_set_style_bg_color(button,color(p.accent),0);lv_obj_set_style_bg_opa(button,item==dialChoice?LV_OPA_30:LV_OPA_TRANSP,0);lv_obj_set_style_border_color(button,color(p.accent),0);lv_obj_set_style_border_width(button,item==dialChoice?1:0,0);lv_obj_set_style_radius(button,6,0);
  }
  if(dialMenu==DialMenu::BadUsbPreview){char preview[225];strlcpy(preview,badusbStatus().selected?badusbPreview():"Select a script first.",sizeof(preview));if(badusbStatus().selected&&strlen(badusbPreview())>=sizeof(preview))strcpy(preview+sizeof(preview)-4,"...");lv_label_set_text(dialScriptPreview,preview);lv_obj_set_style_text_color(dialScriptPreview,color(p.ink),0);lv_obj_clear_flag(dialScriptPreview,LV_OBJ_FLAG_HIDDEN);}
  else lv_obj_add_flag(dialScriptPreview,LV_OBJ_FLAG_HIDDEN);
}
static void dialBadUsbTick(){static uint32_t last=0;if(dialBadUsbMenu(dialMenu)&&uint32_t(millis()-last)>=200){last=millis();dialMenuRefresh();}}
static void dialMenuBack(){if(dialBadUsbMenu(dialMenu)){if(badusbStatus().running)badusbStop();if(dialMenu==DialMenu::BadUsb&&badusbKeyboardMode()){badusbExitKeyboard();return;}dialMenuOpen(dialMenu==DialMenu::BadUsb?DialMenu::Tools:DialMenu::BadUsb);return;}if(dialEditing){dialEditing=false;dialMenuRefresh();return;}if(dialMenu==DialMenu::Main){dialMenuClose();return;}if(dialMenu==DialMenu::Brightness){dialBrightness=dialOldBrightness;set_brightness(dialBrightness);}dialMenuOpen(dialMenu==DialMenu::Time||dialMenu==DialMenu::Date||dialMenu==DialMenu::Brightness?DialMenu::Settings:dialMenu==DialMenu::Modes?DialMenu::Tools:DialMenu::Main);}
static void dialMenuRotate(int step){
  step=step>0?1:-1;
  if(dialMenu==DialMenu::Brightness){dialBrightness=constrain(dialBrightness+step*5,10,100);set_brightness(dialBrightness);}
  else if(dialEditing){
    auto wrap=[&](int n,int low,int high){return n<low?high:n>high?low:n;};
    if(dialMenu==DialMenu::Time){if(dialChoice==0)dialEditDate.hour=wrap(dialEditDate.hour+step,0,23);if(dialChoice==1)dialEditDate.minute=wrap(dialEditDate.minute+step,0,59);if(dialChoice==2)dialEditDate.second=wrap(dialEditDate.second+step,0,59);}
    else {if(dialChoice==0)dialEditDate.year=wrap(dialEditDate.year+step,2000,2099);if(dialChoice==1)dialEditDate.month=wrap(dialEditDate.month+step,1,12);int days=dragon::monthDays(dialEditDate.year,dialEditDate.month);if(dialChoice==2)dialEditDate.day=wrap(dialEditDate.day+step,1,days);else dialEditDate.day=std::min(dialEditDate.day,days);}
  }else dialChoice=(dialChoice+dialMenuCount()+step)%dialMenuCount();dialMenuRefresh();
}
static void dialMenuSelect(){
  int item=dialChoice;
  if(dialMenu==DialMenu::Main){if(item==0||item==1){dialMenuClose();setLitePage(item==0?LitePage::Radar:LitePage::Clock);}else if(item==2)dialMenuOpen(DialMenu::Tools);else if(item==3)dialMenuOpen(DialMenu::Themes);else if(item==4)dialMenuOpen(DialMenu::Settings);else dialMenuClose();}
  else if(dialMenu==DialMenu::Tools){if(item==dialMenuCount()-1)dialMenuBack();else if(item==3)dialMenuOpen(DialMenu::Modes);else if(item==4)dialMenuOpen(DialMenu::BadUsb);else{dialMenuClose();setLitePage(item==0?LitePage::Timer:item==1?LitePage::Signals:LitePage::Status);}}
  else if(dialMenu==DialMenu::BadUsb){auto state=badusbStatus();if(item==0&&!state.running)dialMenuOpen(DialMenu::BadUsbScripts);else if(item==1&&!state.running)dialMenuOpen(DialMenu::BadUsbPreview);else if(item==2&&state.selected&&!state.running&&(state.connected||!state.keyboardMode)){badusbRun();dialChoice=3;dialMenuRefresh();}else if(item==3){badusbStop();dialMenuRefresh();}else if(item==4)dialMenuBack();}
  else if(dialMenu==DialMenu::BadUsbScripts){if(item<int(badusbCount())){badusbSelect(item);dialMenuOpen(DialMenu::BadUsb);}else dialMenuBack();}
  else if(dialMenu==DialMenu::BadUsbPreview)dialMenuBack();
  // BISCUIT NODE / JCMK Node: the node screen replaces the menu; a refusal stays here with the reason.
  else if(dialMenu==DialMenu::Modes){if(item==2)dialMenuBack();else if(!liteNodeBegin(item?NodeKind::Jcmk:NodeKind::Biscuit))lv_label_set_text(dialMenuNote,liteNodeError());}
  else if(dialMenu==DialMenu::Settings){if(item==0)dialMenuOpen(DialMenu::Time);else if(item==1)dialMenuOpen(DialMenu::Date);else if(item==2)dialMenuOpen(DialMenu::Brightness);else if(item==3){audioSetLevel(dragon::nextAudioLevel(audioLevel()));dialMenuRefresh();}else if(item==4){setAdultMode(!detector.enabled(Family::Adult));dialMenuRefresh();}else dialMenuBack();}
  else if(dialMenu==DialMenu::Themes){unsigned theme=dialThemeAt(item);dialMenuClose();radarTheme=theme;refreshLiteTheme();}
  else if(dialMenu==DialMenu::Brightness){if(prefsReady)litePrefs.putUChar("brightness",dialBrightness);dialOldBrightness=dialBrightness;dialMenuOpen(DialMenu::Settings);}
  else if(item<3){dialEditing=!dialEditing;dialMenuRefresh();}
  else if(item==4)dialMenuBack();
  else {
    dragon::Calendar current;clockLocal(current);if(!wallTime())current=dialEditDate;
    if(dialMenu==DialMenu::Time){current.hour=dialEditDate.hour;current.minute=dialEditDate.minute;current.second=dialEditDate.second;}else{current.year=dialEditDate.year;current.month=dialEditDate.month;current.day=dialEditDate.day;}
    uint32_t local=dragon::dateEpoch(current);int64_t utc=int64_t(local)-clockOffsetMinutes*60;
    if(!local||utc<=0||!configureClock(uint32_t(utc))){lv_label_set_text(dialMenuNote,local?"RTC save failed":"Check the calendar date");return;}
    dialMenuOpen(DialMenu::Settings);lv_label_set_text(dialMenuNote,"Saved to hardware clock");
  }
}
