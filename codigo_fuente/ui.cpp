#include "bue_locale.h"
#include "alpha.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "ux.h"
#include "slot_update.h"
#include "kernel.h"
#include "modules.h"
#include "sounds.h"
#include <math.h>
#include "ginger_icons.h"
#include <Fonts/FreeSans9pt7b.h>
namespace bue {
enum View {HOME,CLOCK,GAME,SETTINGS,DEV,WIFI};static View view=HOME;
static BueCanvas patch(112,112), strip(32,260), text(230,26);
static uint32_t nextFrame=0,clockBase=0;static int clockMinutes=720;
static float bird=100,velocity=0;static int pipeX=210,gap=100,score=0;
static bool mirrored=false;
struct HomeButton { int x,y,w,h; const char* title; };
static const HomeButton shortcuts[]={{8,151,72,24,"Files"},{84,151,72,24,"Sketchpad"},{160,151,72,24,"App Hub"}};
static bool inside(int x,int y,const HomeButton& b){return x>=b.x&&x<b.x+b.w&&y>=b.y&&y<b.y+b.h;}
static bool locked=true, dashboard=false, pressed=false;
static bool uiReady=false, waitRelease=false;
static bool languageMenu=false;
static void languages(){languageMenu=true;screen.fillScreen(0x0841);screen.setTextColor(0xffff);screen.setCursor(12,35);screen.print("Language / Idioma");screen.drawRect(12,85,216,50,0xffff);screen.setCursor(30,104);screen.print("English");screen.drawRect(12,155,216,50,0xffff);screen.setCursor(30,174);screen.print("Espanol");}

bool uiOverlayAllowed(){return uiReady&&!locked&&!waitRelease;}
static int startX=0,startY=0,lastX=0,lastY=0;
static bool alive[6]={true,false,false,false,false,false};
static View lastApp=GAME;
static int panelIndex=0,panelCount=2;static bool panelMenu=false,holdDone=false;static uint32_t holdAt=0;static String panelApps[6];
void installedPanel(){panelIndex=min(5,panelIndex+1);panelCount=max(panelCount,panelIndex+1);home();}
static uint32_t animationAt=0; static int animationStep=-1;
static void appBar(){
 screen.fillRect(0,280,240,40,theme.ginger?theme.panel:0x18e3);
 if(theme.ginger){screen.fillRoundRect(145,283,92,33,5,0x4208);screen.fillRoundRect(145,283,92,28,5,0x2945);screen.drawFastHLine(150,285,82,theme.accent);}screen.setFont(nullptr);screen.setTextSize(2);screen.setTextColor(0xffff);
 screen.drawFastVLine(195,282,36,theme.accent);screen.setCursor(155,291);screen.print("<-");screen.setCursor(210,291);screen.print(bue::translate("X"));screen.setTextSize(1);
}
static void animate(){screen.turnstile(theme.speed);}
static void smallIcon(int x,int y,int id){const auto& i=gingerIcons[id];screen.drawPng(i.data,i.size,x,y,24,24,0,0,0.48f,0.48f);}
static int sliderX=16;
static void drawSlider(int position){
 screen.fillRoundRect(12,240,216,48,12,0x2104);
 screen.drawRoundRect(12,240,216,48,12,palette::GREEN_DARK);
 screen.setTextSize(1);screen.setTextColor(0xbdf7);screen.setCursor(80,261);screen.print(bue::translate("UNLOCK  >>"));
 screen.fillRoundRect(position,244,44,40,8,palette::GREEN_MAIN);
 screen.fillTriangle(position+17,254,position+17,274,position+29,264,0xffff);
}
static int displayedLockMinute=-1;
static void drawLockClock(){
 int minute=(clockMinutes+(millis()-clockBase)/60000)%1440;
 if(minute==displayedLockMinute)return;
 displayedLockMinute=minute;
 // Buffer just the clock rectangle; do not redraw the slider or wallpaper.
 text.fillScreen(theme.bg);text.setFont(&::FreeSans9pt7b);text.setTextSize(1);
 text.setTextColor(0xffff);text.setCursor(90,20);
 char value[6];snprintf(value,sizeof(value),"%02d:%02d",minute/60,minute%60);
 text.print(value);text.pushSprite(&screen,5,54);text.setFont(nullptr);
}
static void lockScreen(){
 screen.fillScreen(theme.bg);screen.setFont(nullptr);
 for(int y=0;y<220;y+=12)screen.drawFastHLine(0,y,240,0x18e3);
 displayedLockMinute=-1;drawLockClock();
 screen.setTextSize(1);screen.setTextColor(palette::GREEN_MAIN);screen.setCursor(72,94);screen.print(bue::translate("DEVICE LOCKED"));
 screen.setTextColor(0xffff);screen.setCursor(48,190);screen.print(bue::translate("Slide blue key right"));
 sliderX=16;drawSlider(sliderX);
}
static bool taskMode=false;
static void tasks(){
 dashboard=true;taskMode=true;screen.fillRect(0,65,240,255,0x2104);screen.setTextColor(0xffff);screen.setCursor(10,78);screen.print(bue::translate("TASKS - swipe down to dismiss"));
 const char* names[]={"Home","Clock","Flappy","Settings","Developer","WiFi"};
 for(int i=1;i<6;i++){screen.setCursor(15,104+(i-1)*30);screen.print(bue::translate(alive[i]?names[i]:"--"));}
 screen.drawRect(10,275,220,35,0xffff);screen.setCursor(25,288);screen.print(bue::translate("< Back to Home"));
}
static int dashOffset=0,dashCount=0;static String dashApps[128];
static const char* dashBuiltins[]={"Graphics capability test","Flappy Bird","Clock","Settings","Task Manager","VNC Remote Viewer","SD / Storage tools","Radio","App Hub","Modular module"};
static void drawDashboard(){
 screen.fillRect(0,65,240,255,0x2104);screen.setTextColor(0xffff);screen.setCursor(12,72);screen.print(bue::translate("APPS - swipe to scroll"));
 for(int i=0;i<6;i++){int n=dashOffset+i;if(n>=dashCount)break;int y=94+i*30;screen.drawRect(8,y,224,29,0x528a);static const uint8_t ids[]={11,0,1,2,8,7,4,9,6,10};smallIcon(11,y+2,n<10?ids[n]:3);screen.setCursor(40,y+8);screen.print(n<10?translate(n==9?moduleTitle():String(dashBuiltins[n])):dashApps[n-10].substring(0,29));}
 screen.setCursor(12,294);screen.print(bue::translate("< Home    "+String(dashOffset+1)+" / "+String(dashCount)));
}
static void appDashboard(){dashboard=true;taskMode=false;dashOffset=0;dashCount=10;
 File d=filesReady?files().open("/installed"):File();for(int b=0;d&&b<512&&dashCount<138;b++){File f=d.openNextFile();if(!f)break;String n=f.name();bool valid=!f.isDirectory()&&n.endsWith(".bue");f.close();if(valid)dashApps[dashCount++-10]=n.substring(n.lastIndexOf('/')+1);yield();}d.close();drawDashboard();animate();}

static void restore(View target);

// Text is composed separately, so glyph mirroring never moves UI elements.
static void label(int x,int y,const char* s,uint16_t color=0xffff){
 text.fillScreen(0);text.setFont(nullptr);text.setTextSize(1);text.setTextColor(color);text.setCursor(1,8);text.print(translate(s));

 text.pushSprite(&screen,x,y);
}
void mirrorText(bool enabled){screen.madctl(enabled);home();}
static void icon(int x,int y,int type){
 if(theme.custom&&(type<3||theme.genericCustom)){int side=theme.iconSize;if(side==44){screen.drawRGBBitmap(x,y,theme.icons[type],44,44);return;}for(int j=0;j<side;j++)for(int i=0;i<side;i++)screen.fillRect(x+i*(side==16?2:1),y+j*(side==16?2:1),side==16?2:1,side==16?2:1,theme.icons[type][j*side+i]);return;}
 const auto& i=gingerIcons[type];screen.drawPng(i.data,i.size,x,y,44,44,0,0,0.9f,0.9f);
}
void home(){
 if(!uiReady)return;
 if(languageMenu){languages();return;}
 if(locked){lockScreen();return;}
 dashboard=false;view=HOME;screen.fillScreen(mobileTheme()?0:christmasTheme()?0x0841:theme.bg);drawSnow();
 panelMenu=false;
 if(panelIndex>0){screen.setTextSize(1);screen.setTextColor(0xffff);screen.setCursor(8,12);screen.print(bue::translate("Apps panel "+String(panelIndex+1)+" / "+String(panelCount)));
 File d=filesReady?files().open("/installed"):File();int skip=0,n=0;for(auto &a:panelApps)a="";
 for(int budget=0;d&&budget<256&&n<6;budget++){File f=d.openNextFile();if(!f)break;String name=f.name();bool dir=f.isDirectory();f.close();if(dir)continue;if(skip++<(panelIndex-1)*6)continue;name=name.substring(name.lastIndexOf('/')+1);panelApps[n]=name;int yy=45+n*35;screen.fillRoundRect(8,yy,224,30,4,theme.panel);screen.setTextColor(0xffff);screen.setCursor(44,yy+10);screen.print(name.substring(0,29));if(theme.genericCustom){for(int gy=0;gy<22;gy++)for(int gx=0;gx<22;gx++){uint16_t color=theme.genericCustom?theme.icons[3][(gy*theme.iconSize/22)*theme.iconSize+gx*theme.iconSize/22]:((gx==3||gx==18||gy==3||gy==18||gy==7)?0xffff:0x18e3);screen.drawPixel(14+gx,yy+4+gy,color);}}else smallIcon(13,yy+3,3);n++;yield();}d.close();screen.setTextColor(0xffff);screen.setCursor(20,290);screen.print(bue::translate("< Prev       Home       Next >"));return;}
 screen.setTextColor(0xffff);screen.setCursor(8,260);screen.print(bue::translate("Panel 1 / "+String(panelCount)));screen.setCursor(166,260);screen.print(bue::translate("Radio"));
 // Honeycomb-inspired blue perspective grid; original artwork, not Android assets.
 for(int y=24;!mobileTheme()&&!christmasTheme()&&!theme.ginger&&y<276;y+=24)screen.drawFastHLine(0,y,240,0x1127);
 for(int x=-240;!mobileTheme()&&!christmasTheme()&&!theme.ginger&&x<=480;x+=48)screen.drawLine(120,22,x,274,0x1127);
 screen.fillRect(0,0,240,20,theme.panel);screen.setFont(nullptr);screen.setTextSize(1);screen.setTextColor(0xffff);screen.setCursor(6,6);screen.print(bue::translate("bueOS       WiFi        12:00"));
 screen.fillRoundRect(8,30,224,36,4,theme.panel);screen.setTextColor(0xffff);screen.setCursor(18,43);screen.print(theme.title);
 screen.fillRoundRect(13,89,220,62,4,0);screen.fillRoundRect(10,85,220,62,4,0x2104);screen.setTextColor(0xffff);screen.setCursor(20,98);screen.print(bue::translate("Welcome to bueOS"));screen.setCursor(20,118);screen.print(bue::translate("Tap here: Web browser"));
 for(const auto& b:shortcuts){screen.fillRoundRect(b.x,b.y,b.w,b.h,4,theme.ginger?theme.panel:0x18e3);screen.drawRoundRect(b.x,b.y,b.w,b.h,4,theme.ginger?theme.accent:palette::GREEN_DARK);screen.setTextColor(0xffff);screen.setCursor(b.x+(b.w-strlen(b.title)*6)/2,b.y+8);screen.print(translate(b.title));}
 for(int i=0;i<3;i++){int x=8+i*76;if(mobileTheme())screen.fillRect(x,177,72,66,theme.accent);else {screen.fillRect(x,177,72,66,0x1107);screen.drawFastHLine(x,177,72,theme.accent);}icon(x+14,177,i);}
 screen.setCursor(24,230);screen.print(translate(theme.labels[0]));screen.setCursor(104,230);screen.print(translate(theme.labels[1]));screen.setCursor(172,230);screen.print(translate(theme.labels[2]));
 screen.fillRoundRect(4,275,34,42,6,0x2104);screen.setCursor(8,291);screen.setTextColor(0xffff);screen.print(bue::translate("Lock"));
 screen.fillRoundRect(40,275,160,42,10,palette::GREEN_DARK);for(int y=0;y<3;y++)for(int x=0;x<3;x++)screen.fillRect(108+x*9,282+y*9,5,5,0xffff);
}
static void settings(bool dev=false){view=dev?DEV:SETTINGS;screen.fillScreen(theme.bg);screen.fillRect(0,0,240,40,theme.panel);label(8,8,dev?"Developer options":"Settings");
 const char* normal[]={"WiFi setup","Check / install update","Developer options","Wallpaper / UI / USB files","VNC setup","Language / Idioma",themeModeLabel()};
 const char* advanced[]={"Recovery 2 menu","Reboot device","Repair / Apps / SD tools","Touch calibration","Return to first OTA slot"};
 for(int i=0;i<(dev?5:7);i++){int step=dev?43:32;int yy=48+i*step;screen.drawFastHLine(0,yy,240,palette::GREEN_DARK);label(8,yy+4,dev?advanced[i]:normal[i]);}}
void uiBegin(){static bool sounded=false;if(!sounded){sounded=true;soundPlay(Sound::Startup);}uxBegin();if(!patch.getBuffer()||!strip.getBuffer()||!text.getBuffer()){Serial.println("UI sprite allocation failed");return;}statusReady();uiReady=true;locked=true;pressed=false;waitRelease=true;dashboard=false;panelMenu=false;animationStep=-1;if(oobeBegin()){locked=false;return;}else lockScreen();}
static void gameStrip(int left){
 left=constrain(left,0,208);strip.fillScreen(0x5dff);
 strip.fillRect(pipeX-left,0,24,gap,0x05e0);strip.fillRect(pipeX-left,gap+70,24,260-gap-70,0x05e0);
 strip.fillCircle(55-left,int(bird),6,0xffe0);strip.fillCircle(57-left,int(bird)-2,1,0);
 strip.pushSprite(&screen,left,0);
}
static void restore(View target){
 view=target;nextFrame=0;
 if(target==HOME){home();return;}
 if(target==SETTINGS||target==DEV)settings(target==DEV);
 else {screen.fillScreen(target==GAME?0x5dff:0);if(target==WIFI){label(5,20,"WiFi via USB serial");label(5,65,"wifi SSID|PASSWORD");}}
 appBar();animate();
}
// Consumed overlay input must never leave a pending Home tap/swipe.
void uiCancelTouch(){pressed=false;waitRelease=true;}
void uiTick(bool down,int x,int y){
 if(BUE_RECOVERY_BUILD||rescueActive()||!uiReady)return;
 // The contact that changed screens must not become a tap on the new screen.
 if(waitRelease){pressed=false;if(!down)waitRelease=false;return;}
 bool tap=false;
 if(down&&!pressed){startX=x;startY=y;holdAt=millis();holdDone=false;}
 if(down&&pressed&&!locked&&view==HOME&&!graphicsActive()&&!dashboard&&!panelMenu&&!holdDone&&millis()-holdAt>=2000&&abs(x-startX)<15&&abs(y-startY)<15&&startY>25&&startY<270){holdDone=true;panelMenu=true;screen.fillRect(8,65,224,180,theme.panel);screen.setTextColor(0xffff);screen.setCursor(18,80);screen.print(bue::translate("Choose total panels (1-6)"));for(int i=0;i<6;i++){screen.drawRect(15+(i%3)*72,105+(i/3)*50,65,40,0);screen.setCursor(40+(i%3)*72,120+(i/3)*50);screen.print(i+1);}screen.setCursor(65,225);screen.print(bue::translate("Home / cancel"));}
 if(down){lastX=x;lastY=y;
  if(locked&&startY>=240&&startY<288&&startX>=12&&startX<75){
   if(x-startX>130&&abs(y-startY)<55){locked=false;pressed=false;waitRelease=true;sliderX=16;home();return;}
   int pos=constrain(16+x-startX,16,180);if(pos!=sliderX){sliderX=pos;drawSlider(pos);}}
 }
 if(!down&&pressed){
  // Use the last accepted contact, never unvalidated lift-report coordinates.
  int dx=lastX-startX,dy=lastY-startY;
  if(holdDone){pressed=false;return;}
  if(!languageMenu&&!locked&&view==HOME&&!graphicsActive()&&!dashboard&&!panelMenu&&abs(dx)>65&&abs(dy)<45){panelIndex=constrain(panelIndex+(dx<0?1:-1),0,panelCount-1);home();pressed=false;return;}
  if(locked){if(startY>=240&&startY<288&&startX>=12&&startX<75&&dx>130&&abs(dy)<55){locked=false;home();}else if(sliderX!=16){sliderX=16;drawSlider(sliderX);}pressed=false;return;}
  if(!languageMenu&&view==HOME&&!graphicsActive()&&!dashboard&&dy<-65){appDashboard();pressed=false;return;}
  if(dashboard&&!taskMode){
   if(dy>65&&dashOffset==0){home();screen.slide(true);pressed=false;return;}
   if(abs(dy)>20&&abs(dy)>abs(dx)){dashOffset=constrain(dashOffset+(dy<0?max(1,abs(dy)/30):-max(1,abs(dy)/30)),0,max(0,dashCount-6));drawDashboard();}
   else if(abs(dx)<25&&abs(dy)<25){if(lastY>=285){home();screen.slide(true);}else if(lastY>=94&&lastY<274){int r=dashOffset+(lastY-94)/30;if(r<dashCount){dashboard=false;if(r==0)graphicsOpen();else if(r>=1&&r<=3){View v=r==1?GAME:r==2?CLOCK:SETTINGS;alive[v]=true;restore(v);}else if(r==4)tasks();else if(r==5)vncViewerOpen();else if(r==6)extrasOpen(1);else if(r==7)radioOpen();else if(r==8)desktopOpen(3);else if(r==9)moduleOpen();else if(!hubLaunch(dashApps[r-10])){home();notifyUpdate("Cannot launch app");}animate();}}}
   pressed=false;return;
  }
  if(dashboard&&dy>65){home();pressed=false;return;}
  if(dashboard){if(lastY>275)home();else if(lastY>=95&&lastY<245){int i=1+(lastY-95)/30;if(i<6&&alive[i]){dashboard=false;restore((View)i);}}pressed=false;return;}
  tap=abs(dx)<25&&abs(dy)<25;x=lastX;y=lastY;
 }
 pressed=down;
 if(languageMenu){if(tap&&x>=12&&x<228&&((y>=85&&y<135)||(y>=155&&y<205))){if(setSpanish(y>=155)){languageMenu=false;uiCancelTouch();if(!locked){locked=true;lockScreen();}else home();}else label(8,230,"Language save failed");}return;}
 if(locked){drawLockClock();return;}
 if(animationStep==1){if(screen.animating())return;animationStep=-1;home();return;}
 if(graphicsInput(tap,x,y))return;
 if(radioInput(tap,x,y))return;
 if(uxTick(tap,x,y))return;
 if(oskTick(tap,x,y))return;
 if(extrasTick(tap,x,y))return;
 if(view==HOME&&!graphicsActive()&&!dashboard&&!panelMenu&&snowFrameDue())home();
 if(dashboard)return;
 if(tap&&view!=HOME&&y>=280){
  if(x<145)return;
  if(x<195&&view==DEV){restore(SETTINGS);return;}
  lastApp=view;if(x>=195){if(view==DEV)alive[SETTINGS]=false;alive[view]=false;if(view==GAME){bird=100;velocity=0;pipeX=210;gap=100;score=0;}}
  screen.zoom(true);animationStep=1;return;
 }
 if(tap&&view==HOME){
  if(panelMenu){if(y>=105&&y<205){panelCount=constrain(1+(x-15)/72+3*((y-105)/50),1,6);panelIndex=min(panelIndex,panelCount-1);}home();return;}
  if(panelIndex>0){if(y>=275){if(x<80)panelIndex=max(0,panelIndex-1);else if(x<160)panelIndex=0;else panelIndex=min(panelCount-1,panelIndex+1);home();}else if(y>=45&&y<255){int i=(y-45)/35;if(i<6&&panelApps[i].length()&&hubLaunch(panelApps[i]))animate();}return;}

  if(y>=250&&y<275&&x>160){radioOpen();animate();return;}
  if(x<40&&y>=275){locked=true;dashboard=false;animationStep=-1;lockScreen();return;}
  if(x>=10&&x<230&&y>=85&&y<147){browserOpen();animate();return;}
  for(int i=0;i<3;i++)if(inside(x,y,shortcuts[i])){desktopOpen(i+1);animate();return;}
  if(y>=177&&y<247){View chosen=x<85?GAME:x<160?CLOCK:SETTINGS;if(alive[chosen]){restore(chosen);return;}alive[chosen]=true;lastApp=chosen;if(x<85){view=GAME;bird=100;velocity=0;pipeX=210;gap=100;score=0;screen.fillScreen(0x5dff);label(4,288,"- minimize    X close");nextFrame=0;}
   else if(x<160){view=CLOCK;screen.fillScreen(0);label(4,288,"- minimize    X close");nextFrame=0;}else settings();appBar();animate();}
  else if(x>=40&&x<200&&y>=275&&y<317){appDashboard();}return;
 }
 if(tap&&(view==SETTINGS||view==DEV)&&y>=48&&y<272){int row=(y-48)/(view==DEV?43:32);if(row>(view==DEV?4:6))return;
  if(view==SETTINGS){if(row==5){languages();uiCancelTouch();return;}if(row==6){cycleThemeMode();settings();appBar();return;}if(row==4){vncOpen();return;}if(row==0){uxOpen(1);animate();return;}if(row==1)systemAction(1);if(row==2){alive[DEV]=true;restore(DEV);}if(row==3){uxOpen(2);animate();return;}}
  else {if(row==4){if(!returnToFirstSlot())label(4,255,"First slot invalid; use USB Deploy");return;}if(row==0)rebootSystem(true);if(row==1)rebootSystem();if(row==2)extrasOpen(1);if(row==3){touchCalibrationStart();return;}}if(view!=HOME)appBar();return;
 }
 uint32_t now=millis();
 if(view==CLOCK&&int32_t(now-nextFrame)>=0){nextFrame=now+1000;patch.fillScreen(0);patch.drawCircle(55,55,52,0xffff);
 uint32_t sec=(clockMinutes*60+(now-clockBase)/1000)%86400;float a=(sec%3600)/3600.0f*6.283185f,b=(sec%43200)/43200.0f*6.283185f;
 patch.drawLine(55,55,55+45*sin(a),55-45*cos(a),palette::GREEN_MAIN);patch.drawLine(55,55,55+30*sin(b),55-30*cos(b),0xffff);patch.pushSprite(&screen,64,90);}
 if(view==GAME){if(tap)velocity=-3.8f;if(int32_t(now-nextFrame)<0)return;nextFrame=now+40;
 int old=pipeX;velocity+=0.23f;bird+=velocity;pipeX-=3;
 if(pipeX<-24){pipeX=235;gap=random(60,160);score++;}
 if(bird<6||bird>254||(pipeX<62&&pipeX+24>49&&(bird<gap+6||bird>gap+64))){bird=100;velocity=0;pipeX=235;score=0;}
 gameStrip(old);gameStrip(pipeX);gameStrip(40);
 }
}
void launchGame(){locked=false;alive[GAME]=true;restore(GAME);}
void setClock(int h,int m){clockMinutes=h*60+m;clockBase=millis();nextFrame=0;displayedLockMinute=-1;Serial.printf("Clock set to %02d:%02d (until reboot)\n",h,m);}
}

#endif
