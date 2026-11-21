#include "alpha.h"
#include "ux.h"
#include "kernel.h"
#include "bue_locale.h"
#include "update_gif.h"
#include <Preferences.h>
#include <esp_ota_ops.h>
namespace bue {
void stateIcon(int level,int x,int y){
 uint16_t color=level==2?0xf800:level==1?0xffe0:0x051f;
 if(level){screen.fillTriangle(x+12,y,x,y+23,x+24,y+23,color);screen.setTextColor(0);screen.setCursor(x+10,y+7);screen.print("!");}
 else {screen.fillCircle(x+12,y+12,12,color);screen.setTextColor(0xffff);screen.setCursor(x+10,y+5);screen.print("i");}
}
void loadingFrame(const String& label,unsigned frame){screen.fillScreen(0x0841);stateIcon(0);screen.drawRGBBitmap(92,82,updateFrames[frame%updateFrameCount],56,80);screen.setTextColor(0xffff);screen.setCursor(12,185);screen.print(translate(label));screen.drawRect(12,228,216,10,0x051f);int pos=(frame*19)%176;screen.fillRect(14+pos,230,34,6,0x067f);}
static bool active=false,held=true,keyWas=false;static int stage=0;static uint32_t introAt=0,frameAt=0;static unsigned frame=0;static String ssid,pass,notice,url;
static void text(int y,const String&s){screen.setTextColor(0xffff);screen.setCursor(10,y);screen.print(translate(s));}
static void row(int y,const String&s){screen.fillRect(6,y,228,y==302?18:36,0x1127);text(y+(y==302?2:10),s);}
static void paint(){screen.fillScreen(0x0841);stateIcon(0);text(8,"Welcome to bueOS");text(34,"0.60.1-alpha Lluta");
 if(stage==1){row(80,"English");row(130,"Espanol");}
 if(stage==3){text(60,"WiFi setup");row(88,"Network: "+ssid);row(132,"Password: "+String(pass.length()?"********":"(touch to enter)"));row(180,"Connect / save WiFi");text(230,notice.length()?notice:wifiStatusText());row(280,"Next / skip WiFi");}
 if(stage==4){text(60,"Partition configuration");auto run=esp_ota_get_running_partition();auto ota=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,nullptr);text(88,String("Running: ")+(run?run->label:"missing"));text(114,String("ota_1 bytes: ")+(ota?String(ota->size):"0"));text(150,"Keep installed partition layout");text(182,"Changes require full USB Deploy");text(214,"User storage: SD or LittleFS");row(280,"Continue");}
 if(stage==6){text(60,"WiFi / server setup");row(90,"Server: "+url.substring(0,24));row(144,"Save server");text(200,notice);row(280,"Continue");}
 if(stage==5){text(60,"Theme color");row(86,"Blue (default)");row(130,"Red");row(174,"Green");row(218,christmasTheme()?"Theme: X-mas":"Theme: Default");row(260,"Next animated wallpaper");row(302,"Finish setup");}
}
bool oobeBegin(){Preferences p;bool done=false;if(p.begin("bueoobe",true)){done=p.getBool("done",false);p.end();}if(done&&languageChosen()&&touchCalibrationSaved())return false;active=true;held=true;keyWas=false;notice="";stage=1;frame=0;frameAt=0;url=serverAddress();paint();return true;}
bool oobeInput(bool down,int x,int y){if(!active)return false;bool edge=down&&!held;held=down;
 if(stage==0){if(millis()-frameAt>=100){frameAt=millis();loadingFrame("Welcome to bueOS",frame++);}if(millis()-introAt>=2800){if(!touchCalibrationSaved()){stage=2;touchCalibrationStart();}else {stage=3;wifiSavedCredentials(ssid,pass);paint();}}return true;}
 if(stage==2){if(touchCalibrationActive())touchCalibrationInput(down);else if(touchCalibrationSaved()){stage=3;wifiSavedCredentials(ssid,pass);paint();}else touchCalibrationStart();return true;}
 if(oskActive()){keyWas=true;oskTick(edge,x,y);return true;}if(keyWas){keyWas=false;paint();}
 if(!edge||x<6||x>=234)return true;
 if(stage==1&&((y>=80&&y<116)||(y>=130&&y<166))){if(!setSpanish(y>=130)){text(220,"Language save failed");return true;}stage=0;introAt=millis();frameAt=0;frame=0;loadingFrame("Welcome to bueOS",frame);return true;}
 if(stage==3){if(y>=88&&y<124)oskOpen(ssid);else if(y>=132&&y<168)oskOpen(pass,true);else if(y>=180&&y<216){notice=wifiConfigure(ssid,pass)?"Connecting...":"Check network / password length";paint();}else if(y>=280){stage=4;paint();}}
 else if(stage==4&&y>=280){stage=6;notice="";paint();}
 else if(stage==6){if(y>=90&&y<126)oskOpen(url);else if(y>=144&&y<180){serverConfigure(url);String normalized=url;normalized.trim();if(normalized.indexOf("://")<0)normalized="https://"+normalized;while(normalized.endsWith("/"))normalized.remove(normalized.length()-1);notice=serverAddress()==normalized?"Saved":"Invalid server host[:port]";paint();}else if(y>=280){stage=5;notice="";paint();}}
 else if(stage==5){Preferences p;if(!p.begin("bueux",false)){text(260,"Save failed");return true;}if(y>=86&&y<210){int c=y<122?0:y<166?1:2;uint16_t color=c==0?0x35bd:c==1?0xf800:0x07e0;if(p.putUShort("accent",color))theme.accent=color;else notice="Save failed";}else if(y>=260&&y<296){uint8_t wall=(theme.wallpaper+1)%3;if(p.putUChar("wall",wall))theme.wallpaper=wall;}p.end();if(y>=218&&y<254){bool desired=!christmasTheme();setChristmasTheme(desired);if(christmasTheme()!=desired)notice="Save failed";}if(y>=302){Preferences q;bool ok=q.begin("bueoobe",false);if(ok){ok=q.putBool("done",true);q.end();}if(ok){active=false;uiBegin();uiCancelTouch();return true;}notice="Save failed";}paint();}
 return true;}
}
