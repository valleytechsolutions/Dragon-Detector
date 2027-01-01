#include "recipes.h"
#ifndef BOARD_RADAR_LITE
#include "recon_recipe.h"
#include "recon_internal.h"
#include "ble_lab.h"
#include "ble_insights.h"
#include "missions.h"
#include "app.h"
#ifdef BOARD_WAVESHARE_P4_KNOB
#include "p4_radio.h"
#endif
namespace {
dragon::recipe::Plan plan;unsigned step=0;bool running=false,waitTool=false,restoring=false,radioOn=true;uint32_t ownCapture=0,ownMission=0,due=0,began=0,ownTool=0,changesAtEnd=0;dragon::ReconMode previous;uint8_t previousLock=0;uint16_t oldSeconds=0,oldRate=0;char result[100]="No recipe running",ended[64]{},recipeName[33]{};
// The prior mode returns once nothing else holds the radio: a closing SD
// capture, BLE Lab, or a test, capture or portal started during the recipe.
// A mode chosen meanwhile wins and is not replaced; a radar paused meanwhile
// stays paused. On the P4 a clock page's standby pauses radioEnabled, not the
// radar as asked for, and setRadio would replace that request.
bool radarOn(){
#ifdef BOARD_WAVESHARE_P4_KNOB
 return p4RadarWanted();
#else
 return radioEnabled;
#endif
}
void restore(){if(!restoring)return;const char* state=nullptr;const bool paused=radioOn&&!radarOn();
 if(reconModeChanges()!=changesAtEnd)state="another mode was chosen; not restored";
 else if(!dragon::toolkit::status.recording&&reconSetMode(previous)){channelLock=previousLock;if(paused)setRadio(false);state="radio mode restored";}
 if(state){restoring=false;snprintf(result,sizeof(result),"%s; %s",ended,state);}
}
// Ends only the test, capture and session this recipe started. Anything
// started elsewhere, including the session that ended the recipe, keeps running.
// chosen: the user's mode choice ended the recipe, so that mode is kept.
void finish(const char* reason,bool chosen=false){if(!running)return;running=false;using namespace dragon::toolkit;
 if(waitTool&&status.active&&toolGeneration()==ownTool)stop();if(ownCapture&&status.recording&&captureGeneration()==ownCapture)captureStop();if(ownMission&&missionActive()&&missionGeneration()==ownMission)missionStop();waitTool=false;ownCapture=ownMission=ownTool=0;
 dragon::toolkit::seconds=oldSeconds;dragon::toolkit::rate=oldRate;strlcpy(ended,reason,sizeof(ended));snprintf(result,sizeof(result),"%s; radio mode restores when the radio is free",reason);restoring=true;changesAtEnd=reconModeChanges()-chosen;radioOn=radarOn();restore();}
String path(const char* name){return String("/recipes/")+name+".txt";}
}
bool recipeActive(){return running;}
void recipeStop(){finish("Stopped");}
void recipeModeChosen(){finish("Stopped",true);}
void recipeStatus(char* out,size_t capacity){snprintf(out,capacity,"RECON_RECIPE active=%u step=%u total=%u name=%s elapsed=%lu message=%s",running,step,plan.count,recipeName,running?(millis()-began)/1000:0,result);}
void recipeLoop(){using namespace dragon::recipe;using namespace dragon::toolkit;if(!running){restore();return;}if(!status.recording||captureGeneration()!=ownCapture)ownCapture=0;if(!missionActive()||missionGeneration()!=ownMission)ownMission=0;if(millis()-began>3700000){finish("Runtime limit");return;}if(bleLabOwnsRadio()||reconOwnsRadio()&&!status.active){finish("Another radio mode started");return;}if(int32_t(millis()-due)<0||status.saving)return;if(waitTool){if(status.active&&toolGeneration()==ownTool)return;waitTool=false;}if(step>=plan.count){finish("Completed");return;}auto s=plan.steps[step++];bool ok=true;char name[33];snprintf(name,sizeof(name),"recipe-%08lx-%u",began,step);
 switch(s.kind){case Wait:due=millis()+s.a*1000;break;case Mode:ok=reconSetMode(dragon::ReconMode(s.a));break;case CaptureWifi:case CaptureBle:ok=captureStart(s.kind==CaptureBle);if(ok)ownCapture=captureGeneration();break;case CaptureStop:captureStop();break;case CaptureSave:ok=captureSave();break;case MissionWifi:case MissionBle:ok=missionStart(s.kind==MissionBle,name);if(ok)ownMission=missionGeneration();break;case MissionStop:missionStop();break;case Tool:seconds=s.b;ok=start(dragon::tx::AttackMode(s.a),false,s.c);waitTool=ok;ownTool=toolGeneration();due=millis()+s.b*1000;break;case Stop:reconStop();missionStop();break;}
 if(!ok)finish("Step failed; stopped without discarding capture");
}
bool recipeCommand(const String& c){if(!c.startsWith("recipe "))return false;auto* fs=bleLabStorage();
 if(c=="recipe status"){char out[240];recipeStatus(out,sizeof(out));Serial.printf("%s\nRECON_OK\n",out);}
 else if(c=="recipe stop"){recipeStop();Serial.println("RECON_OK");}
 else if(c=="recipe list"){if(fs){File d=fs->open("/recipes");for(File f=d.openNextFile();f;f=d.openNextFile()){String name=f.name();name=name.substring(name.lastIndexOf('/')+1);if(!f.isDirectory()&&name.endsWith(".txt")){name.remove(name.length()-4);if(dragon::lab::safeName(name.c_str()))Serial.printf("RECON_RECIPE_FILE %s\n",name.c_str());}f.close();}d.close();}Serial.println("RECON_OK");}
 else if(c.startsWith("recipe put ")){int split=c.indexOf(' ',11);String name=split>0?c.substring(11,split):"";uint8_t data[513];size_t n=0;dragon::recipe::Plan check;bool ok=!running&&fs&&dragon::lab::safeName(name.c_str())&&split>0&&dragon::lab::decodeHex(c.c_str()+split+1,data,512,n)&&dragon::recipe::parse((char*)data,n,check)&&!fs->exists(path(name.c_str()))&&bleLabStorageSpace(32768);
  if(ok){fs->mkdir("/recipes");File d=fs->open("/recipes");unsigned count=0;for(File f=d.openNextFile();f;f=d.openNextFile()){++count;f.close();}d.close();ok=count<32;}
  if(ok){File f=fs->open(path(name.c_str())+".part",FILE_WRITE);ok=f&&f.write(data,n)==n;f.flush();f.close();if(ok)ok=fs->rename(path(name.c_str())+".part",path(name.c_str()));if(!ok)fs->remove(path(name.c_str())+".part");}Serial.println(ok?"RECON_OK saved; explicit Run required":"RECON_ERROR invalid recipe, duplicate name, or storage");
 }
 else if(c.startsWith("recipe run ")){String name=c.substring(11);bool ok=fs&&dragon::lab::safeName(name.c_str())&&!running&&!missionActive()&&!bleLabOwnsRadio()&&!reconOwnsRadio()&&!reconStorageBusy()&&!dragon::toolkit::status.recording&&radioEnabled;
  if(ok){File f=fs->open(path(name.c_str()));uint8_t data[513];size_t n=f?f.size():0;ok=n&&n<=512&&f.read(data,n)==n&&dragon::recipe::parse((char*)data,n,plan);f.close();}
  if(ok){restore();previous=reconMode();previousLock=channelLock;oldSeconds=dragon::toolkit::seconds;oldRate=dragon::toolkit::rate;strlcpy(recipeName,name.c_str(),sizeof(recipeName));step=0;running=true;waitTool=false;ownCapture=ownMission=ownTool=0;due=began=millis();strlcpy(result,"Running reviewed recipe",sizeof(result));}Serial.println(ok?"RECON_OK running":"RECON_ERROR recipe or busy");
 }
 else if(c.startsWith("recipe read ")||c.startsWith("recipe remove ")){bool remove=c.startsWith("recipe remove ");String name=c.substring(remove?14:12);bool ok=fs&&!running&&dragon::lab::safeName(name.c_str());if(ok&&remove)ok=fs->remove(path(name.c_str()));else if(ok){File f=fs->open(path(name.c_str()));ok=f&&f.size()<=512;if(ok){Serial.print("RECON_RECIPE_HEX ");while(f.available())Serial.printf("%02x",f.read());Serial.println();}f.close();}Serial.println(ok?"RECON_OK":"RECON_ERROR file or busy");}
 else Serial.println("RECON_ERROR recipe command");return true;
}
#endif
