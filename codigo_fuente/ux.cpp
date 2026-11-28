#include "wallpaper.h"
#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "ux.h"
#include "kernel.h"
#include <WiFi.h>
#include <Preferences.h>
#include <new>
namespace bue {
Theme theme;
static bool christmas=false,mobile=false;
bool christmasTheme(){return christmas;}
bool mobileTheme(){return mobile;}
const char* themeModeLabel(){return mobile?"Theme: Windows 10 Mobile":christmas?"Theme: X-mas":"Theme: Honeycomb";}
static void storeThemeMode(uint8_t mode){Preferences p;if(!p.begin("bueux",false))return;if(p.putUChar("themeMode",mode)){christmas=mode==1;mobile=mode==2;}p.end();}
void setChristmasTheme(bool enabled){storeThemeMode(enabled?1:0);}
void cycleThemeMode(){storeThemeMode(mobile?0:christmas?2:1);}
void drawSnow(){if(!christmas)return;
 // Original winter artwork, composed before widgets so flakes never cover controls.
 for(int y=20;y<320;y+=8)screen.fillRect(0,y,240,8,y<160?0x0841:0x0863);
 screen.fillTriangle(155,277,200,177,239,277,0x0248);
 screen.fillTriangle(164,247,200,160,235,247,0x0349);
 screen.fillRect(195,272,10,20,0x8200);
 screen.fillTriangle(200,151,195,163,205,163,0xffe0);

}

static int page=0,mode=0,cursor=0;static String *edit=nullptr;static bool hidden=false;static String ssid,pass,url,ntpHost;static uint32_t rebootAt=0,statusAt=0;static String oldStatus;
static void txt(int x,int y,const String&s){screen.setTextSize(1);screen.setTextColor(0xffff);screen.setCursor(x,y);screen.print(translate(s));}
static void row(int y,const String&s){screen.fillRect(4,y,232,35,0x18e3);txt(10,y+13,s);}
static void paint(){screen.fillScreen(0);if(page!=2)txt(8,12,page==1?"WiFi setup":"Time synchronization");row(280,"< Back");if(page==3){row(42,"NTP: "+ntpHost.substring(0,27));row(86,"Save time server");}else if(page==1){row(42,"Network: "+ssid);row(86,"Password: "+String(pass.length()?"********":"(touch to enter)"));row(132,"Connect / save WiFi");row(225,"Server: "+url.substring(0,28));row(180,"Status: "+wifiStatusText());}else{row(42,"Wallpaper: "+String(wallpaperName()));row(86,"Next animated wallpaper");row(5,"Time server settings");row(132,storage?"Install SD /theme.bueosux":"OTA: start upload hotspot");row(180,"Start Wi-Fi package upload");row(235,"USB file transfer: enable");}}
static const char* keys[]={"abcdefghijklmnopqrstuvwxyz","ABCDEFGHIJKLMNOPQRSTUVWXYZ","0123456789!@#$%^&*()-_=+[]{}",";:'\"`,.<>/?\\|~"};
static void keyboard(){screen.fillRect(0,122,240,198,0x2104);txt(216,130,"X");txt(4,130,"Shared keyboard");screen.fillRect(4,148,232,20,0);String v=*edit;if(hidden){v="";for(unsigned i=0;i<edit->length();i++)v+='*';}txt(7,154,v.substring(v.length()>36?v.length()-36:0));const char*k=keys[mode];for(int i=0;k[i];i++){int x=20+(i%10)*20,y=178+(i/10)*25;screen.drawRect(x,y,19,23,0x52aa);txt(x+6,y+8,String(k[i]));}row(280,"<   Mode    Space    DEL   >");txt(2,222,"<");txt(232,222,">");}
void oskOpen(String&target,bool secret){edit=&target;hidden=secret;cursor=target.length();mode=0;keyboard();}
bool oskActive(){return edit;}
bool oskTick(bool tap,int x,int y){if(!edit)return false;if(!tap)return true;if(y<145&&x>200){edit=nullptr;if(page)paint();else home();return true;}if(y>=280){if(x<22)cursor=max(0,cursor-1);else if(x<90)mode=(mode+1)%4;else if(x<155){if(edit->length()<200){*edit=edit->substring(0,cursor)+" "+edit->substring(cursor);cursor++;}}else if(x<215){if(cursor){*edit=edit->substring(0,cursor-1)+edit->substring(cursor);cursor--;}}else cursor=min((int)edit->length(),cursor+1);}else if(x<20)cursor=max(0,cursor-1);else if(x>=220)cursor=min((int)edit->length(),cursor+1);else if(y>=178&&y<278){int i=((y-178)/25)*10+(x-20)/20;if(i<(int)strlen(keys[mode])&&edit->length()<200){*edit=edit->substring(0,cursor)+String(keys[mode][i])+edit->substring(cursor);cursor++;}}keyboard();return true;}
// Legacy CRC covers payload; v4 also covers the visual settings.
// CRC32 covers the payload. Packages contain data only, never executable code.
static uint32_t crc(const uint8_t*b,size_t n,uint32_t c=~0u){while(n--){c^=*b++;for(int i=0;i<8;i++)c=(c>>1)^((c&1)?0xedb88320:0);}return c;}
static uint16_t u16(const uint8_t*b){return b[0]|(b[1]<<8);}static uint32_t u32(const uint8_t*b){return u16(b)|(uint32_t(u16(b+2))<<16);}
static bool load(const char*path,Theme& t){
 File f=files().open(path);uint8_t h[28];if(!f||f.read(h,28)!=28){f.close();return false;}
 bool v4=!memcmp(h,"BUEOSUX4",8);bool v3=v4||!memcmp(h,"BUEOSUX3",8);bool v2=!memcmp(h,"BUEOSUX2",8);int side=(v2||v3)?44:16;int count=v3?4:3;size_t size=60+count*side*side*2;
 if((!v3&&!v2&&memcmp(h,"BUEOSUX1",8))||f.size()!=size+28||u32(h+8)!=size||h[22]>2||h[23]<1||h[23]>20||(v4&&(h[24]>1||h[25]>1||h[26]||h[27]))){f.close();return false;}
 uint8_t* p=(uint8_t*)malloc(size);if(!p){f.close();return false;}bool ok=f.read(p,size)==size;f.close();
 if(!ok||u32(h+12)!=~crc(p,size,v4?crc(h+16,12):~0u)){free(p);return false;}
 t.bg=u16(h+16);t.accent=u16(h+18);t.panel=u16(h+20);t.wallpaper=h[22];t.speed=h[23];t.iconSize=side;
 memcpy(t.title,p,24);t.title[24]=0;for(int j=0;j<count;j++){if(j<3){memcpy(t.labels[j],p+24+j*12,12);t.labels[j][12]=0;}for(int i=0;i<side*side;i++)t.icons[j][i]=u16(p+60+j*side*side*2+i*2);}t.ginger=v4&&h[25]==1;t.custom=h[24]==1;t.genericCustom=v3&&t.custom;free(p);return true;
}
bool themeInstall(const char*path){
 if(!filesReady||!strcmp(path,"/theme.new"))return false;
 auto& fs=files(); const char* active="/active.bueosux"; const char* old="/theme.old";
 fs.remove("/theme.new");File in=fs.open(path),out=fs.open("/theme.new",FILE_WRITE);
 bool ok=in&&out&&in.size()<=15576;uint8_t b[256];
 while(ok&&in.available()){int n=in.read(b,sizeof b);ok=n>0&&out.write(b,n)==size_t(n);yield();}
 in.close();out.close();
 // Theme contains 15 KiB of pixels: do not allocate it on the task stack.
 Theme* test=new(std::nothrow) Theme;
 ok=ok&&test&&load("/theme.new",*test);delete test;
 if(ok&&fs.exists(active)){
  if(fs.exists(old)&&!fs.remove(old))ok=false;
  if(ok)ok=fs.rename(active,old);
 }
 if(ok){ok=fs.rename("/theme.new",active);if(!ok&&!fs.exists(active))fs.rename(old,active);}
 if(!ok)fs.remove("/theme.new");return ok;
}
void themeReboot(){rebootAt=millis()+1800;}
void uxBegin(){localeBegin();if(filesReady){if(!load("/active.bueosux",theme))load("/theme.old",theme);}Preferences p;p.begin("bueux",true);theme.wallpaper=p.getUChar("wall",theme.wallpaper);if(!theme.ginger)theme.accent=p.getUShort("accent",theme.accent);uint8_t mode=p.getUChar("themeMode",p.getBool("xmas",false)?1:0);christmas=mode==1;mobile=mode==2;p.end();wifiSavedCredentials(ssid,pass);}

void uxOpen(int p){page=p;url=serverAddress();if(page==1)wifiSavedCredentials(ssid,pass);oldStatus="";paint();}
bool uxTick(bool tap,int x,int y){if(rebootAt&&int32_t(millis()-rebootAt)>=0)ESP.restart();if(!page)return false;if(oskTick(tap,x,y))return true;if(page==1&&millis()-statusAt>1000){statusAt=millis();String s=wifiStatusText();if(s!=oldStatus){oldStatus=s;row(225,"Server: "+url.substring(0,28));row(180,"Status: "+s);}}if(!tap)return true;if(y>=280){if(page==1)serverConfigure(url);appUploadStop();usbFilesEnable(false);page=0;home();return true;}if(page==3){if(y>=42&&y<77)oskOpen(ntpHost);else if(y>=86&&y<121){ntpHost.trim();bool ok=ntpHost.length()>0&&ntpHost.length()<=63;for(char c:ntpHost)ok&=isalnum((unsigned char)c)||c=='.'||c=='-';Preferences p;if(ok&&p.begin("bueux",false)){ok=p.putString("ntp",ntpHost)>0;p.end();}else ok=false;if(ok)configureSystemTime();row(132,ok?"Saved; syncing when online":"Invalid hostname / save failed");}return true;}if(page==1){if(y>=225&&y<260)oskOpen(url);else if(y>=42&&y<77)oskOpen(ssid);else if(y>=86&&y<121)oskOpen(pass,true);else if(y>=132&&y<167){if(ssid.length()&&ssid.length()<=32&&(pass.length()==0||(pass.length()>=8&&pass.length()<=63))){serverConfigure(url);wifiConfigure(ssid,pass);oldStatus="";row(180,wifiStatusText());}else row(180,"Check network / password length");}}else{if(y<40){Preferences p;p.begin("bueux",true);ntpHost=p.getString("ntp","ntp.shoa.cl");p.end();page=3;paint();return true;}if(y>=235&&y<270){usbFilesEnable(true);row(235,"USB ready: usb_transfer.py");return true;}if(y>=86&&y<121){theme.wallpaper=theme.wallpaper<3||theme.wallpaper>=5?(theme.wallpaper==5?0:3):theme.wallpaper+1;Preferences p;p.begin("bueux",false);p.putUChar("wall",theme.wallpaper);p.end();paint();}else if(y>=132&&y<167&&storage){bool ok=themeInstall("/theme.bueosux");row(222,ok?"Installed. Restarting...":"Invalid / missing UI pack");if(ok)themeReboot();}else if(y>=132&&y<215){row(222,appUploadStart()?"Upload UI using web page":"Storage unavailable");}}return true;}


}
#endif
