#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "modules.h"
#include "sounds.h"
#include "kernel.h"
#include "ux.h"
#include "alpha.h"
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "artifact_security.h"
#include "artifact_ca.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <time.h>
#include <Update.h>
#include "slot_update.h"
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_system.h>
#include <esp_image_format.h>
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#include <SD.h>
#include <LittleFS.h>
#if MBEDTLS_VERSION_MAJOR < 3
#define mbedtls_sha256_starts mbedtls_sha256_starts_ret
#define mbedtls_sha256_update mbedtls_sha256_update_ret
#define mbedtls_sha256_finish mbedtls_sha256_finish_ret
#endif
namespace bue {
static Preferences prefs;
static String server, offered;
String serverAddress(){return server;}
void serverConfigure(const String& input){
 String url=input;url.trim();if(url.indexOf("://")<0)url="https://"+url;
 while(url.endsWith("/"))url.remove(url.length()-1);
 int start=url.indexOf("://")+3;
 if((!url.startsWith("http://")&&!url.startsWith("https://"))||url.length()>200||url.substring(start).isEmpty()||url.indexOf('/',start)>=0||url.indexOf(' ')>=0||url.indexOf('@')>=0||url.indexOf('?')>=0||url.indexOf('#')>=0){Serial.println("Invalid server host[:port]");return;}
 server=url;prefs.putString("server",server);
}
static char line[240]; static unsigned used=0;
static bool rescue=false, healthy=false, wipeAfter=false;
bool rescueActive(){return rescue;}
static bool joining=false, pending=false, checking=false;
static bool wifiEnabled=false, wifiWasConnected=false;
static String wifiSSID,wifiPassword,wifiMessage="No saved network";
static uint32_t wifiRetryAt=0;
static int offeredSize=0;
static String updateError;
static bool updateFail(const String& why){soundPlay(Sound::Error);updateError=why;Serial.println("OTA: "+why);return false;}
void requestRepair(bool all){wipeAfter=all;pending=true;}
static uint32_t joinedAt=0, nextCheck=0, bootAt=0;
void wifiSavedCredentials(String& ssid,String& password){ssid=wifiSSID;password=wifiPassword;}
static bool wifiOnline(){return WiFi.status()==WL_CONNECTED&&uint32_t(WiFi.localIP())!=0;}
String wifiStatusText(){return wifiOnline()?WiFi.localIP().toString():wifiMessage;}
static void wifiStart(){
 if(wifiSSID.isEmpty()){wifiMessage="No saved network";return;}
 // Keep the upload hotspot alive when starting the station.
 WiFi.persistent(false);
 WiFi.mode(WiFi.getMode()==WIFI_AP_STA||WiFi.getMode()==WIFI_AP?WIFI_AP_STA:WIFI_STA);
 WiFi.setAutoReconnect(true);
 WiFi.disconnect(false,false);
 WiFi.setTxPower(WIFI_POWER_8_5dBm);
 WiFi.begin(wifiSSID.c_str(),wifiPassword.c_str());
 joining=true;joinedAt=millis();wifiMessage="Connecting...";
 Serial.println("WiFi connecting to "+wifiSSID);
}
bool wifiConfigure(const String& ssid,const String& password){
 if(ssid.isEmpty()||ssid.length()>32||!(password.isEmpty()||(password.length()>=8&&password.length()<=63))){wifiMessage="Invalid network/password length";return false;}
 if(!prefs.putString("ssid",ssid)||(!password.isEmpty()&&!prefs.putString("pass",password))){wifiMessage="Cannot save WiFi credentials";return false;}
 if(password.isEmpty())prefs.putString("pass","");
 wifiSSID=ssid;wifiPassword=password;wifiEnabled=true;wifiWasConnected=false;wifiStart();return true;
}
void wifiConnectSaved(){wifiEnabled=true;wifiStart();}
void wifiDisconnect(){wifiEnabled=false;joining=false;wifiWasConnected=false;WiFi.setAutoReconnect(false);WiFi.disconnect(false,false);wifiMessage="Disconnected";}
static void wifiTick(){
 if(!wifiEnabled)return;
 if(wifiOnline()){
  if(!wifiWasConnected){Serial.println("WiFi connected: "+WiFi.localIP().toString());configTime(0,0,"pool.ntp.org","time.nist.gov");}
  wifiWasConnected=true;joining=false;return;
 }
 uint32_t now=millis();
 if(wifiWasConnected){wifiWasConnected=false;wifiMessage="Connection lost; retrying";wifiRetryAt=now+3000;Serial.println(wifiMessage);}
 if(joining&&now-joinedAt>=20000){
  wl_status_t st=WiFi.status();joining=false;
  wifiMessage=st==WL_NO_SSID_AVAIL?"Network not found":st==WL_CONNECT_FAILED?"Connection failed":"No connection/IP; retrying";
  Serial.println("WiFi: "+wifiMessage+" (check 2.4 GHz network/password)");
  WiFi.disconnect(false,false);wifiRetryAt=now+30000;
 }
 if(!joining&&int32_t(now-wifiRetryAt)>=0)wifiStart();
}
static const esp_partition_t* mainPart(){return esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,nullptr);}
bool recoveryRole(){return BUE_RECOVERY_BUILD;}
static bool validMain(){
 auto p=BUE_RECOVERY_BUILD?mainPart():esp_ota_get_running_partition(); if(!p)return false;
 esp_partition_pos_t pos={p->address,p->size}; esp_image_metadata_t info={};
 return esp_image_verify(ESP_IMAGE_VERIFY,&pos,&info)==ESP_OK;
}
static void message(const char* a,const char* b=""){
 screen.fillScreen(0);screen.setFont(nullptr);screen.setTextSize(1);screen.setTextColor(0xffff);
 screen.setCursor(12,100);screen.println(bue::translate(a));screen.setCursor(12,125);screen.println(bue::translate(b));Serial.println(a);
}
void bootSplash(){
 screen.fillScreen(0); uint8_t logo[]={0x19,0x15,0x19,0x15,0x19};
 bool sdLogo=false; if(filesReady){File f=files().open("/bueos_sys/boot.logo");if(f&&f.size()==5){sdLogo=f.read(logo,5)==5;}if(f)f.close();}
 Serial.println(sdLogo?"Loading logo: SD /bueos_sys/boot.logo":"Loading logo: embedded internal flash");
 for(int y=0;y<5;y++)for(int x=0;x<5;x++)if(logo[y]&(1<<x))screen.fillRect(90+x*12,55+y*12,10,10,0x07ff);
 screen.setTextSize(1);screen.setTextColor(0xffff);screen.setCursor(15,145);screen.println(bue::translate("bueOS " BUE_VERSION));
 screen.setCursor(15,170);screen.println(bue::translate("Loading code: internal flash"));
 screen.setCursor(15,190);screen.println(bue::translate(storage?"SD: data storage mounted":"SD: unavailable (optional)"));
}
static bool connectRemote(HTTPClient &h, WiFiClientSecure &client, const String &path){
 if(!server.startsWith("https://")){Serial.println("Token requires HTTPS; use ngrok HTTPS URL");return false;}
 if(time(nullptr)<1735689600){Serial.println("HTTPS waiting for clock sync (or epoch command)");return false;}
 client.setCACert(BUE_ARTIFACT_CA);client.setHandshakeTimeout(5);
 h.setTimeout(5000);h.setConnectTimeout(5000);
 if(!h.begin(client,server+path))return false;
 h.addHeader("Authorization",String("Bearer ")+BUE_ARTIFACT_TOKEN);
 h.addHeader("ngrok-skip-browser-warning","true");return true;
}

bool downloadApp(){
 if(!filesReady||WiFi.status()!=WL_CONNECTED)return false;
 WiFiClientSecure tls;HTTPClient h;
 if(!connectRemote(h,tls,"/app.bue"))return false;
 if(h.GET()!=200){h.end();return false;}
 int size=h.getSize();if(size<5||size>8192){h.end();return false;}
 storagePrepare();files().remove("/apps/incoming.tmp");
 File out=files().open("/apps/incoming.tmp",FILE_WRITE);if(!out){h.end();return false;}
 uint8_t buf[512];int received=0;uint32_t last=millis();bool ok=true;
 auto stream=h.getStreamPtr();
 while(received<size){int n=min(stream->available(),min(512,size-received));
  if(n>0){n=stream->readBytes(buf,n);if(n>0){if(out.write(buf,n)!=(size_t)n){ok=false;break;}received+=n;last=millis();
    static int shown=-1;int percent=received*100/size;if(percent!=shown){shown=percent;screen.fillRect(12,155,216,65,0);screen.setCursor(12,155);screen.printf("Downloading %d%%",percent);screen.drawRect(12,178,216,14,0xffff);screen.fillRect(14,180,212*percent/100,10,0x07e0);screen.setCursor(12,205);screen.printf("%d / %d bytes",received,size);}}}
  if(millis()-last>7000){ok=false;break;}delay(1);
 }
 out.close();h.end();File check=files().open("/apps/incoming.tmp");char header[5]={};if(check)check.readBytes(header,5);check.close();
 ok=ok&&received==size&&!memcmp(header,"BUE1\n",5);
 if(ok){files().remove("/apps/uploaded.bue");ok=files().rename("/apps/incoming.tmp","/apps/uploaded.bue");}
 if(!ok)files().remove("/apps/incoming.tmp");return ok;
}
String hubCatalog(){
 if(WiFi.status()!=WL_CONNECTED)return "";
 HTTPClient h;WiFiClient plain;WiFiClientSecure tls;
 bool ok=connectRemote(h,tls,"/catalog");
 if(!ok)return "";String result="";if(h.GET()==200&&h.getSize()>0&&h.getSize()<=2048)result=h.getString();h.end();return result;
}
bool hubDownload(const String& name){
 if(!filesReady||!name.endsWith(".bue")||name.length()>48)return false;
 for(unsigned i=0;i<name.length();i++)if(!isalnum(name[i])&&name[i]!='_'&&name[i]!='-'&&name[i]!='.')return false;
 if(name.indexOf("..")>=0)return false;
 HTTPClient h;WiFiClient plain;WiFiClientSecure tls;bool ok=connectRemote(h,tls,"/apps/"+name);
 if(!ok)return false;if(h.GET()!=200||h.getSize()<5||h.getSize()>8192){h.end();return false;}
 int size=h.getSize();storagePrepare();files().remove("/apps/hub.tmp");File out=files().open("/apps/hub.tmp",FILE_WRITE);if(!out){h.end();return false;}
 auto stream=h.getStreamPtr();uint32_t start=millis();int got=0;uint8_t b[256];
 while(got<size&&millis()-start<10000){int n=min(stream->available(),min(256,size-got));if(n>0){n=stream->readBytes(b,n);if(n<=0||(statusTransfer(),out.write(b,n))!=(size_t)n)break;got+=n;}delay(1);}
 out.close();h.end();File check=files().open("/apps/hub.tmp");char magic[5]={};if(check)check.readBytes(magic,5);check.close();ok=got==size&&!memcmp(magic,"BUE1\n",5);
 String dest="/apps/"+name;if(ok){files().remove(dest);ok=files().rename("/apps/hub.tmp",dest);}if(!ok)files().remove("/apps/hub.tmp");return ok;
}
static bool menuActive=false, menuHeld=false, setupMenu=false, keyWas=false;
static String recoveryURL;
static uint32_t recoveryLoadAt=0,recoveryFrameAt=0;static unsigned recoveryFrame=0;static bool eraseArmed=false;
static void drawRecovery();
bool bootInput(bool down,int x,int y){if(!bootAt)return false;if(down&&x>=200&&y<40){rescue=true;bootAt=0;uxBegin();recoveryMenu();}return true;}

void rebootSystem(bool recovery){
 prefs.putBool("rescue",recovery);prefs.putBool("booting",false);
 Serial.println(recovery?"Restarting into Recovery 2":"Restarting bueOS");
 Serial.flush();ESP.restart();
}
void recoveryMenu(){
 menuActive=true;menuHeld=true;eraseArmed=false;recoveryLoadAt=millis()+900;recoveryFrame=0;recoveryFrameAt=0;loadingFrame("Loading recovery",0);
}
static void drawRecovery(){
 screen.fillScreen(0x0841);stateIcon(rescue?1:0);screen.setTextColor(0xffff);screen.setTextSize(1);
 screen.setCursor(8,8);screen.print(bue::translate("bueOS Recovery 2"));
 const char* labels[]={"Continue to OS","Verify running firmware","WiFi / server setup","Repair: keep user files","Erase ALL data + reinstall","Storage information","Touch calibration","Return to first OTA slot","Reboot device"};
 for(int i=0;i<9;i++){screen.drawRect(4,40+i*30,232,27,0x528a);screen.setCursor(10,47+i*30);screen.print(bue::translate(labels[i]));}
}
bool recoveryInput(bool tap,int x,int y){
 if(!menuActive)return false;
 if(recoveryLoadAt){menuHeld=tap;return true;}
 if(setupMenu){bool edge=tap&&!menuHeld;menuHeld=tap;
 if(oskActive()){keyWas=true;oskTick(edge,x,y);return true;}
 if(keyWas){keyWas=false;screen.fillScreen(0);screen.setCursor(8,60);screen.print(bue::translate("WiFi setup (shared keyboard)"));screen.setCursor(8,140);screen.print(bue::translate("Edit server URL / IP"));screen.setCursor(8,200);screen.print(recoveryURL.substring(0,36));screen.setCursor(8,290);screen.print(bue::translate("Save server / Back"));}
 screen.setTextColor(0xffff);screen.setTextSize(1);
 if(!edge)return true;
 if(y>=280){serverConfigure(recoveryURL);setupMenu=false;recoveryMenu();}
 else if(y>=130&&y<180)oskOpen(recoveryURL);
 else if(y>=50&&y<100){menuActive=false;setupMenu=false;rescue=false;uiBegin();uxOpen(1);}
 return true;
 }
 if(!tap){menuHeld=false;return true;}if(menuHeld)return true;menuHeld=true;
 if(y<40||y>=310||x<4||x>=236||(y-40)%30>=27)return true;int r=(y-40)/30;
 if(r!=4)eraseArmed=false;
 if(r==0){menuActive=false;rescue=false;uiBegin();}
 else if(r==1){bool ok=validMain();soundPlay(ok?Sound::Success:Sound::Error);screen.fillRect(0,22,240,16,0);screen.setCursor(8,24);screen.print(bue::translate(ok?"Firmware + kernel image OK":"Firmware verification FAILED"));stateIcon(ok?0:2);}
 else if(r==2){setupMenu=true;recoveryURL=server;screen.fillScreen(0);screen.setCursor(8,60);screen.print(bue::translate("WiFi setup (shared keyboard)"));screen.setCursor(8,140);screen.print(bue::translate("Edit server URL / IP"));screen.setCursor(8,200);screen.print(bue::translate("HTTPS tunnel + token"));screen.setCursor(8,290);screen.print(bue::translate("Save server / Back"));}
 else if(r==3){menuActive=false;rescue=false;requestRepair(false);message("Repair queued","Requires configured HTTPS server");}
 else if(r==4){if(!eraseArmed){eraseArmed=true;screen.setCursor(8,24);screen.print(bue::translate("Tap again: ERASE SD + LittleFS"));}else{menuActive=false;rescue=false;requestRepair(true);}}
 else if(r==5){screen.fillRect(0,22,200,17,0);screen.setCursor(8,24);screen.print(bue::translate(storage?"SD: data storage mounted":"SD: unavailable (optional)"));}
 else if(r==6){menuActive=false;rescue=false;uiBegin();touchCalibrationStart();}
 else if(r==7){if(!returnToFirstSlot()){stateIcon(2);screen.setCursor(8,24);screen.print(bue::translate("First slot invalid; use USB Deploy"));}}
 else if(r==8)rebootSystem();
 return true;
}
void systemScreen(){
 message(BUE_RECOVERY_BUILD?"Recovery 1: diagnostics":"Settings / Recovery 2");
 screen.setCursor(12,150);screen.printf("SD: %s\n",storage?"mounted":"absent");
 screen.setCursor(12,175);screen.printf("bueOS %s / heap %u",BUE_VERSION,ESP.getFreeHeap());
 screen.setCursor(12,200);screen.printf("WiFi: %s",WiFi.status()==WL_CONNECTED?WiFi.localIP().toString().c_str():"offline / USB setup");
 screen.setCursor(12,225);screen.print(bue::translate("OTA: HTTP / trusted LAN only"));
 screen.setCursor(12,250);screen.print(bue::translate("USB: check / update / reinstall"));
}
void systemAction(int action){
 if(action==0){checking=true;return;}
 if(action==1){requestRepair(false);return;}
 if(action==2){Serial.printf("Main image integrity: %s; SDK %s. Chip bootloader is not replaced.\n",validMain()?"valid":"missing/corrupt",ESP.getSdkVersion());systemScreen();}
}
static bool checkRemote(){
 offered="";offeredSize=0; WiFiClientSecure tls;HTTPClient h;if(!connectRemote(h,tls,"/manifest"))return updateFail("Cannot open manifest URL");
 int code=h.GET();int length=h.getSize();
 if(code!=200||length<68||length>512){h.end();return updateFail("Manifest HTTP "+String(code)+" or invalid length");}
 String body=h.getString();h.end();
 int e=body.indexOf('\n'), e2=body.indexOf('\n',e+1);if(e!=64||e2<=65)return updateFail("Invalid manifest fields");
 String hash=body.substring(0,64);hash.toLowerCase();
 for(int i=0;i<64;i++)if(!isxdigit(hash[i]))return updateFail("Invalid SHA256");
 String digits=body.substring(e+1,e2);for(unsigned i=0;i<digits.length();i++)if(!isdigit(digits[i]))return updateFail("Invalid image size");
 long sz=digits.toInt();if(sz<32||sz>16777216)return updateFail("Invalid image size");
 offered=hash;offeredSize=sz;
 bool changed=offered!=prefs.getString("installed","");
 if(changed){Serial.println("Update available: "+body.substring(body.lastIndexOf('\n',body.length()-2)+1));notifyUpdate("System update available");}
 return changed;
}
static void fetchLogo(){
 WiFiClientSecure tls;HTTPClient h;if(!connectRemote(h,tls,"/boot.logo"))return;
 if(h.GET()==200&&h.getSize()==5){String data=h.getString();
  if(filesReady&&data.length()==5){files().mkdir("/bueos_sys");File f=files().open("/bueos_sys/boot.logo",FILE_WRITE);if(f){f.write((const uint8_t*)data.c_str(),5);f.close();}}}
 h.end();
}
static bool download(){
 updateError="";
 auto dest=slotUpdate.destination();
 if(!dest)return updateFail("No inactive OTA slot; USB partition repair required");
 auto running=esp_ota_get_running_partition();
 if(!running||dest->address==running->address){
 Serial.printf("OTA layout: running=%s at 0x%lx; next=%s at 0x%lx\n",running?running->label:"none",running?(unsigned long)running->address:0,dest->label,(unsigned long)dest->address);
 return updateFail("Second slot is running; full USB Deploy required. First slot preserved");
 }
 Serial.printf("OTA target %s capacity %u; image %d bytes\n",dest->label,(unsigned)dest->size,offeredSize);
 if(offeredSize>(int)dest->size)return updateFail("Image too large for OTA slot; USB repartition required");
 WiFiClientSecure client;HTTPClient h;if(!connectRemote(h,client,"/firmware.bin"))return updateFail("Cannot open firmware URL");
 int code=h.GET(),size=h.getSize();
 if(code!=200||size!=offeredSize){h.end();return updateFail("Firmware HTTP "+String(code)+" or manifest size mismatch");}
 if(!confirmSecondSlot()){h.end();return updateFail("Cancelled or second slot unsafe; no flash erased");}
 if(!slotUpdate.begin(size,U_FLASH)){h.end();return updateFail(String("Begin: ")+slotUpdate.errorString());}
 mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);mbedtls_sha256_starts(&ctx,0);
 uint8_t buf[2048];int received=0;uint32_t last=millis(),start=last;bool ok=true;
 auto stream=h.getStreamPtr();
 while(received<size){
  int n=min(stream->available(),min((int)sizeof(buf),size-received));
  if(received==0&&n<24)n=0;
  if(n>0){n=stream->readBytes(buf,n);
   if(n>0){
    // Application-only image; slotUpdate.end validates the target chip and image.
    if(received==0){
     if(n<24||buf[0]!=0xe9||buf[1]==0||buf[1]>16){updateFail("Expected application firmware.bin (not merged image)");ok=false;break;}
    }
    mbedtls_sha256_update(&ctx,buf,n);
    if(slotUpdate.write(buf,n)!=(size_t)n){updateFail(String("Flash write: ")+slotUpdate.errorString());ok=false;break;}
    received+=n;last=millis();
    static int shown=-1;int percent=received*100/size;if(percent!=shown){shown=percent;screen.fillRect(12,155,216,65,0);screen.setCursor(12,155);screen.printf("Downloading %d%%",percent);screen.drawRect(12,178,216,14,0xffff);screen.fillRect(14,180,212*percent/100,10,0x07e0);screen.setCursor(12,205);screen.printf("%d / %d bytes",received,size);}
   }
  }
  if(millis()-last>10000||millis()-start>180000){updateFail("Transfer timeout at "+String(received)+" bytes");ok=false;break;}
  delay(1);
 }
 uint8_t digest[32];mbedtls_sha256_finish(&ctx,digest);mbedtls_sha256_free(&ctx);char hex[65];
 for(int i=0;i<32;i++)snprintf(hex+i*2,3,"%02x",digest[i]);
 h.end();
 if(ok&&(received!=size||offered!=String(hex))){updateFail("SHA256 mismatch; running firmware preserved");ok=false;}
 if(!ok){slotUpdate.abort();return false;}
 message("Verifying replacement image","Do not disconnect USB");
 if(!slotUpdate.end()){String error=slotUpdate.errorString();slotUpdate.abort();return updateFail(String("Image validation: ")+error);}
 // Erasure is deferred until the replacement passes startup, never during download.
 prefs.putBool("wipePending",wipeAfter);prefs.putString("installed",offered);
 prefs.putUChar("crashes",0);prefs.putBool("repair",false);prefs.putBool("booting",false);
 wipeAfter=false;Serial.println("OTA verified; restarting replacement firmware");return true;
}

void recoveryBegin(){
 prefs.begin("bueos",false); // GPIO9 is LCD DC, not a recovery button.
 uint8_t failures=prefs.getUChar("crashes",0);auto reason=esp_reset_reason();
 if(reason==ESP_RST_PANIC)statusPanic();
 bool bad=reason==ESP_RST_PANIC||reason==ESP_RST_INT_WDT||reason==ESP_RST_TASK_WDT||reason==ESP_RST_WDT;
 if(bad&&prefs.getBool("booting",false))failures=min(255,int(failures)+1);
 if(!bad)failures=0;
 prefs.putUChar("crashes",failures);prefs.putBool("booting",true);rescue=failures>=3||prefs.getBool("rescue",false);prefs.putBool("rescue",false);
 storagePrepare();
 auto run=esp_ota_get_running_partition();
 if(BUE_RECOVERY_BUILD&&run&&run->subtype==ESP_PARTITION_SUBTYPE_APP_OTA_0)prefs.putBool("recovery",true);
 server=prefs.getString("server","");
 configTime(0,0,"pool.ntp.org","time.nist.gov");
 // Migrate the old Settings store once; all subsequent saves use bueos.
 Preferences legacy;legacy.begin("bueux",false);
 String oldSSID=legacy.getString("ssid","");
 if(oldSSID.length()){
  String oldPass=legacy.getString("pass","");
  prefs.putString("ssid",oldSSID);prefs.putString("pass",oldPass);
  legacy.remove("ssid");legacy.remove("pass");
 }
 legacy.end();
 wifiSSID=prefs.getString("ssid","");wifiPassword=prefs.getString("pass","");
 if(wifiSSID.length())wifiConnectSaved();
 Serial.println("clock HH MM | wifi SSID|PASSWORD | server https://HOST[:PORT] | epoch SECONDS | update | reinstall | bootcheck | diag | mirror 0/1 | home");
 if(BUE_RECOVERY_BUILD){systemScreen();bootAt=0;pending=false;}
 else {screen.setCursor(12,190);screen.print(bue::translate("3/4 Cooperative kernel ready"));screen.setCursor(12,215);screen.print(bue::translate("4/4 Recovery 2 / UI starting"));screen.fillRect(16,263,208,4,0x07e0);bootAt=millis()+3500;screen.setCursor(8,290);screen.print(bue::translate("Touch top-right: Recovery"));}
}
void recoveryTick(){
 // Recovery is entered through crash detection, the UI, or USB commands.
 // Never read/reconfigure LCD DC (GPIO9) as a boot button.
 wifiTick();
 if(recoveryLoadAt){if(int32_t(millis()-recoveryLoadAt)>=0){recoveryLoadAt=0;drawRecovery();}else if(millis()-recoveryFrameAt>=100){recoveryFrameAt=millis();loadingFrame("Loading recovery",recoveryFrame++);}return;}
 if(!healthy&&millis()>60000&&!rescue){healthy=true;
  if(prefs.getBool("wipePending",false)){extern bool storageEraseUser();if(storageEraseUser())prefs.putBool("wipePending",false);else Serial.println("Erase incomplete; retry via Recovery. Some files may already be erased.");}
prefs.putBool("booting",false);prefs.putUChar("crashes",0);}
 if(rescue&&bootAt){bootAt=0;uxBegin();recoveryMenu();}
 if(bootAt&&int32_t(millis()-bootAt)>=0){bootAt=0;
  if(BUE_RECOVERY_BUILD){int x,y;if(!pending&&!touch(x,y)&&validMain()){esp_ota_set_boot_partition(mainPart());ESP.restart();}}
  else uiBegin();
 }
 if(BUE_RECOVERY_BUILD){pending=false;checking=false;return;}
 if(WiFi.status()!=WL_CONNECTED||server.isEmpty())return;
 if(checking||(!BUE_RECOVERY_BUILD&&int32_t(millis()-nextCheck)>=0)){
  checking=false;nextCheck=millis()+60000;checkRemote();
 }
 if(!pending)return;
 pending=false;checkRemote();if(offered.length()!=64){message("Manifest unavailable","Retry update after checking server");return;}
 message(wipeAfter?"Reinstall: erase after boot":"Installing / repairing...","Keep USB power connected");
 bool ok=download();
 if(ok){ESP.restart();}else {wipeAfter=false;message("Update failed; old image retained",updateError.c_str());}
}
void setClock(int,int);
void commandTick(){
 for(int budget=0;budget<32&&Serial.available();budget++){
 char c=Serial.read();if(c=='\r')continue;
 if(c!='\n'){if(used<sizeof(line)-1)line[used++]=c;else used=0;continue;}
 line[used]=0;used=0;int h,m;
 if(usbUpdateCommand(line))continue;
 if(usbUpdateActive())continue;
 if(usbFileCommand(line))continue;
 if(!strcmp(line,"kernel")){kernelReport();continue;}
 if(!strcmp(line,"sd-scan")){sdScanStart();continue;}
 if(!strcmp(line,"modules-on")){modulesEnable();continue;}
 if(!strcmp(line,"touch-cal")){touchCalibrationStart();continue;}
 if(!strcmp(line,"touch-cal cancel")){touchCalibrationCancel();continue;}
 if(!strcmp(line,"touch-debug on")){touchTrace(true);continue;}
 if(!strcmp(line,"touch-debug off")){touchTrace(false);continue;}
 if(!strcmp(line,"app-upload")){appUploadStart();continue;}
 if(!strcmp(line,"app-upload-stop")){appUploadStop();continue;}
 if(!strcmp(line,"format-lfs")){if(!storage){filesReady=false;LittleFS.end();if(LittleFS.format())filesReady=LittleFS.begin(false);storagePrepare();Serial.println(filesReady?"LittleFS ready":"LittleFS failed");}else Serial.println("Remove SD before formatting internal storage");continue;}
 if(!strncmp(line,"epoch ",6)){timeval tv={};tv.tv_sec=strtoll(line+6,nullptr,10);settimeofday(&tv,nullptr);continue;}
 if(sscanf(line,"clock %d %d",&h,&m)==2&&h>=0&&h<24&&m>=0&&m<60)setClock(h,m);
 else if(!strcmp(line,"reboot")){rebootSystem();}
 else if(!strcmp(line,"recovery")){rebootSystem(true);}
 else if(!strcmp(line,"home")){if(BUE_RECOVERY_BUILD)systemScreen();else uiBegin();}
 else if(!strcmp(line,"diag")||!strcmp(line,"bootcheck"))systemAction(2);
 else if(!strcmp(line,"check"))systemAction(0);
 else if(!strcmp(line,"update")||!strcmp(line,"reinstall")){requestRepair(false);}
 else if(!strncmp(line,"mirror ",7))mirrorText(atoi(line+7));
 else if(!strncmp(line,"invert ",7))screen.invertDisplay(atoi(line+7));
 else if(!strcmp(line,"wifi-status")){Serial.println("WiFi: "+wifiStatusText());}
 else if(!strcmp(line,"wifi-connect")){wifiConnectSaved();}
 else if(!strcmp(line,"wifi-disconnect")){wifiDisconnect();}
 else if(!strncmp(line,"wifi ",5)){char* p=strchr(line+5,'|');if(p){*p=0;if(!wifiConfigure(String(line+5),String(p+1)))Serial.println(wifiStatusText());}else Serial.println("Use wifi SSID|PASSWORD");}
 else if(!strncmp(line,"server ",7)){serverConfigure(String(line+7));}
 else Serial.println("Unknown command");
 }
}
}

#endif
