#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "kernel.h"
#include "ux.h"
namespace bue {
static int page=0,offset=0,n=0,selected=-1,confirm=0,px=-1,py=-1;static bool held=false,keyboardWas=false;
static String folder="/",paths[4],labels[4],renameTo,catalog,hubName,hubURL;static bool dirs[4];static bool hubInstalled=false;static uint16_t ink=0xffff;
// 120x100 RGB565 drawing buffer, scaled to a 240x200 canvas.
static uint16_t drawing[120*100];
static void words(int x,int y,const String&s){screen.setTextSize(1);screen.setTextColor(0xffff);screen.setCursor(x,y);screen.print(s);}
static void button(int y,const String&s){screen.fillRoundRect(7,y+3,230,33,4,0);screen.fillRoundRect(4,y,230,33,4,0x18e3);screen.drawFastHLine(9,y+1,219,0x7bef);words(10,y+12,s);}
static void paint(){screen.fillScreen(0x1082);words(8,12,page==1?"Files: "+folder:page==2?"Sketchpad":page==3?"App Hub":"File actions");n=0;
 if(page==1){if(filesReady){File d=files().open(folder);int skip=0;for(int budget=0;budget<256&&n<4;budget++){File f=d.openNextFile();if(!f)break;if(skip++<offset){f.close();continue;}String base=f.name();base=base.substring(base.lastIndexOf('/')+1);paths[n]=(folder=="/"?"/":folder+"/")+base;dirs[n]=f.isDirectory();labels[n]=base;button(40+n*43,(dirs[n]?"[+] ":base.endsWith(".bueosux")?"[UX] ":"    ")+base.substring(0,30));f.close();n++;yield();}d.close();}button(220,"< Previous    Next >");button(275,"< Parent / Home");}
 else if(page==2){for(int y=0;y<100;y++)for(int x=0;x<120;x++)screen.fillRect(x*2,40+y*2,2,2,drawing[y*120+x]);button(245,"White Red Green Blue Erase");button(283,"Save       Clear       Home");}
 else if(page==3){int start=0,skip=0;while(start<(int)catalog.length()&&n<4){int end=catalog.indexOf('\n',start);if(end<0)end=catalog.length();String name=catalog.substring(start,end);start=end+1;if(skip++<offset)continue;paths[n]=name;button(40+n*43,(filesReady&&files().exists("/installed/"+name)?"[OK] ":"[+] ")+name);n++;}if(!catalog.length())words(8,60,"No apps. Check WiFi / server.");button(220,"< Prev  Refresh  Next >");button(275,"Server setup     Home");}
 else if(page==5){words(8,36,hubName);button(65,hubInstalled?"Update: allow storage install":"Install: allow storage install");button(108,"Launch installed app");button(151,confirm?"CONFIRM UNINSTALL":"Uninstall (keep download)");button(275,"< App Hub");}
 else if(page==6){words(8,40,"Connect WiFi in Settings first.");words(8,70,hubURL.substring(0,36));button(108,"Edit server URL");button(151,"Save and refresh catalog");button(275,"< Back");}
 else {words(8,36,paths[selected].substring(0,37));button(65,paths[selected].endsWith(".bueosux")?"Install UI pack (16 / 44 px)":"Preview text (first 512 bytes)");button(108,"Rename");button(151,confirm?"CONFIRM DELETE (tap again)":"Delete / uninstall");button(194,"Apply rename: "+renameTo);button(275,"< Back");}}
void desktopOpen(int p){page=p;offset=0;selected=-1;confirm=0;held=true;if(p==1)folder="/";if(p==3)catalog=hubCatalog();paint();}
void desktopCancelTouch(){held=true;px=py=-1;}
bool desktopInput(bool down,int x,int y){if(!page)return false;bool tap=down&&!held;held=down;
 if(oskActive()){keyboardWas=true;oskTick(tap,x,y);return true;}if(keyboardWas){keyboardWas=false;paint();return true;}
 if(page==2){if(down&&y>=40&&y<240){int cx=x/2,cy=(y-40)/2;if(px<0){px=cx;py=cy;}int dx=cx-px,dy=cy-py,steps=max(abs(dx),abs(dy));for(int i=0;i<=steps;i++){int a=px+(steps?dx*i/steps:0),b=py+(steps?dy*i/steps:0);if(a>=0&&a<120&&b>=0&&b<100){drawing[b*120+a]=ink;screen.fillRect(a*2,40+b*2,2,2,ink);}}px=cx;py=cy;}else px=-1;
 if(tap&&y>=245&&y<278){uint16_t colors[]={0xffff,0xf800,0xa627,0x001f,0};ink=colors[min(4,x/48)];}
 if(tap&&y>=283){if(x<80){storagePrepare();File f=filesReady?files().open("/files/sketch.rgb565",FILE_WRITE):File();bool ok=f&&(statusTransfer(),f.write((uint8_t*)drawing,sizeof drawing))==sizeof drawing;f.close();words(8,25,ok?"Saved 120x100 RGB565":"Save failed");}else if(x<160){memset(drawing,0,sizeof drawing);paint();}else {page=0;home();}}return true;}
 if(!tap)return true;
 if(page==1){if(y>=275){if(folder=="/"){page=0;home();}else{folder=folder.substring(0,folder.lastIndexOf('/'));if(!folder.length())folder="/";offset=0;paint();}}else if(y>=220){offset=max(0,offset+(x<120?-4:4));paint();}else if(y>=40&&y<212){int r=(y-40)/43;if(r<n){if(dirs[r]){folder=paths[r];offset=0;paint();}else{selected=r;renameTo=labels[r];page=4;confirm=0;paint();}}}}
 else if(page==3){if(y>=275){if(x<120){page=6;hubURL=serverAddress();paint();}else{page=0;home();}}else if(y>=220){if(x>80&&x<160)catalog=hubCatalog();else offset=max(0,offset+(x<80?-4:4));paint();}else if(y>=40&&y<212){int r=(y-40)/43;if(r<n){hubName=paths[r];hubInstalled=filesReady&&files().exists("/installed/"+hubName);page=5;confirm=0;paint();}}}
 else if(page==6){if(y>=275){page=3;paint();}else if(y>=108&&y<141)oskOpen(hubURL);else if(y>=151&&y<184){serverConfigure(hubURL);catalog=hubCatalog();offset=0;page=3;paint();}}
 else if(page==5){if(y>=275){page=3;paint();}
 else if(y>=65&&y<98){words(8,240,"Downloading...");bool ok=hubDownload(hubName);
 if(ok){String temp="/installed/hub.tmp",dest="/installed/"+hubName;files().remove(temp);File in=files().open("/apps/"+hubName);File out=files().open(temp,FILE_WRITE);ok=bool(in)&&bool(out);uint8_t buf[256];while(ok&&in.available()){int len=in.read(buf,sizeof buf);ok=len>0&&out.write(buf,len)==(size_t)len;yield();}in.close();out.close();if(ok){files().remove(dest);ok=files().rename(temp,dest);}if(!ok)files().remove(temp);}
 if(ok){page=0;installedPanel();return true;}hubInstalled=filesReady&&files().exists("/installed/"+hubName);paint();words(8,240,ok?"Installed. Tap Launch.":"Install failed. Check storage/WiFi.");}
 else if(y>=108&&y<141){if(hubLaunch(hubName))page=0;else words(8,240,"Install this app first.");}
 else if(y>=151&&y<184){if(!confirm){confirm=1;paint();}else{bool ok=filesReady&&files().remove("/installed/"+hubName);hubInstalled=filesReady&&files().exists("/installed/"+hubName);confirm=0;paint();words(8,240,ok?"Uninstalled":"Uninstall failed / not installed");}}}
 else {if(y>=275){page=1;paint();}else if(y>=65&&y<98){if(paths[selected].endsWith(".bueosux")){bool ok=themeInstall(paths[selected].c_str());words(8,240,ok?"UI installed. Restarting...":"Invalid pack / storage failure");if(ok)themeReboot();return true;}File f=files().open(paths[selected]);screen.fillRect(0,36,240,230,0);screen.setCursor(4,40);for(int i=0;i<512&&f.available();i++){char c=f.read();screen.write((c>=32&&c<127)||c=='\n'?c:'.');}f.close();}
 else if(y>=108&&y<141)oskOpen(renameTo);
 else if(y>=151&&y<184){if(!confirm){confirm=1;paint();}else {files().remove(paths[selected]);page=1;paint();}}
 else if(y>=194&&y<227){if(renameTo.length()&&renameTo.indexOf('/')<0&&renameTo!="."&&renameTo!=".."){String dest=(folder=="/"?"/":folder+"/")+renameTo;if(!files().exists(dest)&&files().rename(paths[selected],dest)){page=1;paint();}}}}
 return true;}
}
#endif
