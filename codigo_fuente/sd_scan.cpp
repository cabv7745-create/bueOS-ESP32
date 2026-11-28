#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "modules.h"
#include <SD.h>
#include <SPI.h>
namespace bue {
bool sdMountProbe(){SD.end();storage=false;const uint32_t speeds[]={400000,1000000,4000000};for(auto hz:speeds){digitalWrite(LCD_CS,HIGH);digitalWrite(SD_CS,HIGH);bool ok=SD.begin(SD_CS,SPI,hz);if(ok&&SD.cardType()!=CARD_NONE){storage=true;Serial.printf("SD mounted at %lu Hz: %llu MB, used %llu MB\n",(unsigned long)hz,SD.totalBytes()/1048576,SD.usedBytes()/1048576);return true;}SD.end();Serial.printf("SD mount failed at %lu Hz (CS5 CLK12 MOSI11 MISO13)\n",(unsigned long)hz);yield();}Serial.println("No readable FAT SD: check 3.3V power, MISO continuity, card seating and FAT16/FAT32. No formatting performed.");return false;}
static File stack[5],current;static String paths[5];static int depth=-1;static uint32_t entries=0,errors=0;static uint64_t bytes=0;static bool active=false,limited=false;
void sdScanStart(){if(active){Serial.println("SD scan already running");return;}if(!storage){if(!sdMountProbe()){notifyUpdate("SD mount failed; see USB diagnostics");return;}filesReady=true;}
 bool prepared=storagePrepareChecked();Serial.println(prepared?"SD directories prepared (files retained)":"SD preparation failed: write/space/filesystem error");
 stack[0]=SD.open("/");paths[0]="/";depth=0;entries=errors=0;bytes=0;limited=false;active=bool(stack[0]);if(!active)Serial.println("SD root open failed");}
void sdScanTick(){if(!active)return;statusTransfer();uint8_t buf[512];if(current){int n=current.read(buf,sizeof(buf));if(n>0)bytes+=n;else{if(current.position()<current.size())errors++;current.close();}return;}
 File f=stack[depth].openNextFile();if(!f){stack[depth].close();if(--depth<0){active=false;Serial.printf("SD read scan finished: %lu entries, %llu bytes, %lu read/open errors%s; not a raw-sector/fsck repair\n",(unsigned long)entries,bytes,(unsigned long)errors,limited?"; depth limit reached":"");notifyUpdate(errors?"SD scan found read failures":"SD read scan finished; see USB report");}return;}
 if(++entries>4096){f.close();for(int i=0;i<=depth;i++)stack[i].close();active=false;Serial.println("SD scan stopped at 4096-entry safety limit; scan incomplete");return;}
 String name=f.name();String path=name.startsWith("/")?name:(paths[depth]=="/"?"/":paths[depth]+"/")+name;
 if(f.isDirectory()){f.close();if(depth<4){File dir=SD.open(path);if(dir){++depth;paths[depth]=path;stack[depth]=dir;}else errors++;}else limited=true;}
 else current=f;
}
}
#endif
