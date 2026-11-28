#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "update_gif.h"
#include "update_logo.h"
#include <Update.h>
#include "slot_update.h"
#include <LittleFS.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_image_format.h>
#include <mbedtls/base64.h>
#include <mbedtls/sha256.h>
namespace bue {
static unsigned frame=0;static uint32_t frameAt=0;static String stage;
static bool active=false;static size_t total=0,done=0;static uint32_t last=0;static String wanted;static mbedtls_sha256_context sha;
bool usbUpdateActive(){return active;}
static void paint(const String& step){screen.fillScreen(0x18e3);screen.drawRGBBitmap(70,12,UPDATE_LOGO_DATA,UPDATE_LOGO_WIDTH,UPDATE_LOGO_HEIGHT);screen.drawRGBBitmap(92,85,updateFrames[frame],56,80);stage=step;screen.setTextColor(0xffff);screen.setCursor(12,198);screen.println(bue::translate("bueOS USB update"));screen.setCursor(12,222);screen.println(step);screen.setCursor(12,250);screen.printf("%u / %u bytes",(unsigned)done,(unsigned)total);screen.drawRect(12,280,216,12,0xffff);screen.fillRect(14,282,total?212*done/total:0,8,0x07e0);screen.present();}
static void fail(const String& s){slotUpdate.abort();active=false;mbedtls_sha256_free(&sha);Serial.println("BU ERR "+s);paint(s);}
bool usbUpdateCommand(const char* line){
 if(strncmp(line,"BU ",3))return false;String s=line;last=millis();
 if(s.startsWith("BU BEGIN ")){if(active){fail("busy/cancelled; retry");return true;}int p=s.indexOf(' ',9);total=s.substring(9,p).toInt();wanted=s.substring(p+1);const auto r=esp_ota_get_running_partition();const auto d=slotUpdate.destination();
 if(p<0||wanted.length()!=64||!total||!d||!r||r->address==d->address||total>d->size){Serial.println("BU ERR invalid size/hash or OTA layout; use Deploy");return true;}
 for(char c:wanted)if(!isxdigit(c)){Serial.println("BU ERR invalid SHA256");return true;}wanted.toLowerCase();
 if(!confirmSecondSlot()){Serial.println("BU ERR Cancelled or second slot unsafe; no flash erased");return true;}
 done=0;Serial.println("BU STEP direct OTA; SD and LittleFS unchanged");
 if(!slotUpdate.begin(total,U_FLASH)){Serial.println(String("BU ERR ")+slotUpdate.errorString());return true;}mbedtls_sha256_init(&sha);mbedtls_sha256_starts(&sha,0);done=0;active=true;Serial.println("BU OK");paint("Receiving firmware");
 }else if(s.startsWith("BU DATA ")&&active){uint8_t b[96];size_t n=0;String data=s.substring(8);if(mbedtls_base64_decode(b,sizeof b,&n,(const unsigned char*)data.c_str(),data.length())||!n||done+n>total||(done==0&&b[0]!=0xe9)){fail("invalid application chunk (no merged images)");return true;}if(slotUpdate.write(b,n)!=n){fail(slotUpdate.errorString());return true;}mbedtls_sha256_update(&sha,b,n);done+=n;Serial.println("BU OK");if(done%3072==0||done==total)paint("Receiving firmware");
 }else if(s=="BU END"&&active){uint8_t digest[32];mbedtls_sha256_finish(&sha,digest);String hex;for(auto c:digest){char b[3];snprintf(b,3,"%02x",c);hex+=b;}if(done!=total||hex!=wanted){fail("size/SHA256 mismatch");return true;}
 paint("Verifying image");
 if(!slotUpdate.end()){fail(slotUpdate.errorString());return true;}
 active=false;mbedtls_sha256_free(&sha);Serial.println("BU DONE verified; files preserved; restarting");Serial.flush();delay(200);ESP.restart();
 }else {if(active)fail("cancelled");else Serial.println("BU ERR no update active");}return true;
}
void usbUpdateTick(){if(active&&millis()-last>30000)fail("USB timeout; old firmware retained");if(active&&millis()-frameAt>=updateDelays[frame]){frameAt=millis();frame=(frame+1)%updateFrameCount;paint(stage);}}
}
#endif
