#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "sounds.h"
#include "ux.h"
#include "kernel.h"
#include "modules.h"
#include <FS.h>
#include <WiFi.h>
namespace bue {
static int page=0,count=0,chosen=-1;static String paths[5],names[5];
static uint16_t steps=0; static uint8_t grants=0; static bool inputEnabled=false;
static String inputValue; static int inputX=8,inputY=80;
static File program;static String waiting;static bool permission=false,installing=false,waitTouch=false;static int ox=80,oy=100;static uint32_t next=0;
static void title(const char* t){screen.fillScreen(0);screen.setTextColor(0xffff);screen.setTextSize(1);screen.setCursor(8,12);screen.print(t);}
static void row(int n,const char* t){screen.drawRect(4,40+n*43,232,38,0x52aa);screen.setCursor(10,54+n*43);screen.print(t);}
static void browse(bool installed){
 page=installed?4:3;count=0;title(installed?"Installed apps":"File manager: apps");
 if(filesReady){File dir=files().open(installed?"/installed":"/apps");
 for(int budget=0;budget<128&&count<5;budget++){File f=dir.openNextFile();if(!f)break;String n=f.name();bool valid=!f.isDirectory()&&n.endsWith(".bue")&&f.size()<=8192;f.close();if(!valid)continue;
 int slash=n.lastIndexOf('/');String base=n.substring(slash+1);paths[count]=String(installed?"/installed/":"/apps/")+base;names[count]=base;row(count,base.c_str());count++;yield();}dir.close();}
 row(5,"< Back       OTA upload >");
}
void extrasOpen(int p){page=p;if(p==1){title("Developer tools");row(0,"Erase and reinstall");row(1,"SD deep read scan / prepare");row(2,"File manager / install apps");row(3,"Run installed apps");row(4,"Storage information");row(5,"< Home");}}
bool hubLaunch(const String& name){
 if(!filesReady||name.indexOf('/')>=0)return false;
 program.close();program=files().open("/installed/"+name);if(!program)return false;
 char hdr[8]={};program.readBytesUntil('\n',hdr,7);
 if(String(hdr)!="BUE1"){program.close();return false;}
 chosen=-1;permission=false;installing=false;page=5;steps=0;grants=0;inputEnabled=false;waitTouch=false;next=0;
 title(name.c_str());row(5,"< Close app");return true;
}
static void ask(const String &action){permission=true;title("Application permission");screen.setCursor(8,60);screen.print(bue::translate(chosen>=0?names[chosen]:"SD app"));screen.setCursor(8,90);screen.print(bue::translate("Allow this application to:"));screen.setCursor(8,115);screen.print(action.substring(0,36));row(3,"Allow for this run");row(4,"Deny / close");}
static void execute(const String &s){
 int a,b,c,d,e;char text[81]={};
 if(sscanf(s.c_str(),"TEXT %d %d %80[^\n]",&a,&b,text)==3){screen.setCursor(constrain(a,0,230),constrain(b,30,250));screen.print(text);}
 else if(sscanf(s.c_str(),"MOVE %d %d",&a,&b)==2){screen.fillRect(ox,oy,16,16,0);ox=constrain(a,0,224);oy=constrain(b,30,244);screen.fillRect(ox,oy,16,16,0xa627);}
 else if(sscanf(s.c_str(),"COLOR %d",&a)==1)screen.setTextColor(uint16_t(a));
 else if(sscanf(s.c_str(),"CLEAR %d",&a)==1)screen.fillRect(0,30,240,220,uint16_t(a));
 else if(sscanf(s.c_str(),"RECT %d %d %d %d %d",&a,&b,&c,&d,&e)==5)screen.fillRect(constrain(a,0,239),constrain(b,30,249),constrain(c,1,240),constrain(d,1,220),uint16_t(e));
 else if(sscanf(s.c_str(),"LINE %d %d %d %d %d",&a,&b,&c,&d,&e)==5)screen.drawLine(constrain(a,0,239),constrain(b,30,249),constrain(c,0,239),constrain(d,30,249),uint16_t(e));
 else if(sscanf(s.c_str(),"CIRCLE %d %d %d %d",&a,&b,&c,&d)==4)screen.fillCircle(constrain(a,0,239),constrain(b,30,249),constrain(c,1,60),uint16_t(d));
 else if(sscanf(s.c_str(),"INPUT %d %d",&a,&b)==2){inputX=constrain(a,0,130);inputY=constrain(b,30,95);inputEnabled=true;inputValue="";screen.drawRect(inputX,inputY,105,24,0xffff);}
 else if(s=="PRINT_INPUT"){screen.setCursor(8,110);screen.print(inputValue);}
 else if(s.startsWith("SAVE ")){File f=files().open("/files/app-notes.txt",FILE_APPEND);if(f){f.println(s.substring(5,85));f.close();}}
 else if(s.startsWith("WEB "))browserOpen(s.substring(4));
 else if(s=="EMULATOR"){program.close();page=0;emulatorOpen();}
 else if(s=="PCGAME LUANTI"){program.close();page=0;pcGameOpen();}
 else if(s=="GAME"){program.close();page=0;launchGame();}
 else if(s=="CLOCK"){screen.setCursor(8,180);screen.printf("Uptime %lu seconds",(unsigned long)(millis()/1000));}
 else if(s=="RANDOM"){screen.setCursor(8,150);screen.print(random(1,7));}
 else if(s=="END"){program.close();}
 else if(s=="YIELD"){}
 else if(s=="WIFI STATUS"){screen.setCursor(8,220);screen.print(wifiStatusText());}
 else if(s=="WIFI CONNECT")wifiConnectSaved();
 else if(s=="WIFI DISCONNECT")wifiDisconnect();
}
bool extrasTick(bool tap,int x,int y){
 if(!page)return false;
 if(permission){if(tap&&y>=169&&y<207){permission=false;if(installing){
  installing=false;File f=files().open(paths[chosen]);String dest="/installed/"+names[chosen];files().remove(dest);File out=files().open(dest,FILE_WRITE);bool ok=bool(f)&&bool(out);uint8_t b[256];while(ok&&f.available()){int n=f.read(b,sizeof b);ok=n>0&&(statusTransfer(),out.write(b,n))==(size_t)n;yield();}f.close();out.close();if(!ok)files().remove(dest);if(ok){soundPlay(Sound::Success);page=0;installedPanel();}else {soundPlay(Sound::Error);browse(false);}
 }else {grants|=waiting.startsWith("SAVE ")?1:(waiting.startsWith("WIFI ")||waiting.startsWith("WEB "))?2:4;title("SD app");row(5,"< Close app");execute(waiting);}}
 else if(tap&&y>=212&&y<250){permission=false;installing=false;program.close();extrasOpen(1);}return true;}
 if(page==7){
  if(tap&&x>=195&&y<40){appUploadStop();browse(false);return true;}
  if(tap&&y>=83&&y<121){bool ok=appUploadStart();title(ok?"WiFi upload active":"Storage unavailable");row(1,"Start / retry hotspot");screen.setCursor(8,150);screen.print(bue::translate("WiFi: bueOS-Apps"));screen.setCursor(8,170);screen.print(bue::translate("Password: bueos-upload"));screen.setCursor(8,190);screen.print(bue::translate("http://192.168.4.1"));screen.setCursor(213,12);screen.print(bue::translate("X"));}
  return true;
 }
 if(page==5){
  if(inputEnabled&&tap&&y>=inputY&&y<inputY+24&&x>=inputX&&x<inputX+105){oskOpen(inputValue);return true;}
  if(tap&&y>=255){program.close();extrasOpen(1);return true;}
  if(waitTouch){if(tap&&y<255)waitTouch=false;return true;}
  if(int32_t(millis()-next)<0)return true;
  next=millis()+20;
  if(program&&program.available()){
   if(++steps>512){program.close();title("App instruction limit reached");row(5,"< Close app");return true;}
   char line[128];size_t n=program.readBytesUntil('\n',line,sizeof(line)-1);line[n]=0;String s=line;s.trim();
   if(n==sizeof(line)-1&&program.peek()!='\n'){program.close();title("Invalid app: line too long");row(5,"< Close app");return true;}
   if(s=="WAIT_TOUCH")waitTouch=true;
   else if(s.startsWith("WAIT "))next=millis()+constrain(s.substring(5).toInt(),0L,10000L);
   else if(s.startsWith("SAVE ")||s.startsWith("WIFI ")||s.startsWith("WEB ")||s.startsWith("MOVE ")){uint8_t needed=s.startsWith("SAVE ")?1:(s.startsWith("WIFI ")||s.startsWith("WEB "))?2:4;if(grants&needed){execute(s);return true;}waiting=s;ask(s.startsWith("SAVE ")?"Append to /files/app-notes.txt":s);}
   else execute(s);
  }return true;
 }
 if(!tap||y<40)return true;int r=(y-40)/43;
 if(page==1){if(r==0){page=2;title("Reinstall bueOS?");screen.setCursor(8,25);screen.print(bue::translate("Flash runs OS; SD holds data."));row(1,"Keep files");row(2,"Erase SD + LittleFS + UX");row(3,"Cancel");}
 else if(r==1){sdScanStart();title("SD scan: USB shows results");row(5,"< Back");page=6;}
 else if(r==2)browse(false);else if(r==3)browse(true);
 else if(r==4){title("Storage information");screen.setCursor(8,65);screen.print(bue::translate(storage?"SD: format FAT32 on PC":"LittleFS: internal storage"));screen.setCursor(8,90);screen.print(bue::translate("USB format-lfs erases LittleFS"));row(5,"< Back");page=6;}
 else if(r==5){page=0;home();}}
 else if(page==2){if(r==1||r==2){page=0;requestRepair(r==2);}else if(r==3)extrasOpen(1);}
 else if(page==3||page==4){if(r==5){if(page==3&&x>110){page=7;title("OTA app upload");screen.setCursor(213,12);screen.print(bue::translate("X"));row(1,"Start upload hotspot");screen.setCursor(8,150);screen.print(bue::translate("Join bueOS-Apps on phone/PC"));}else extrasOpen(1);}else if(r>=0&&r<count){chosen=r;if(page==3){installing=true;ask("Install package in storage");}else {program=files().open(paths[r]);if(program){char hdr[8]={};program.readBytesUntil('\n',hdr,7);if(String(hdr)!="BUE1"){program.close();return true;}page=5;steps=0;grants=0;inputEnabled=false;waitTouch=false;title(names[r].c_str());row(5,"< Close app");next=0;}}}}
 else if(page==6&&r==5)extrasOpen(1);
 return true;
}
}
#endif
