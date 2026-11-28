#include "build_role.h"
#if BUE_RECOVERY_BUILD
// Independent installer: no bue.h, UI, kernel or main recovery source dependency.
#include <Arduino.h>
#include "usb_console_config.h"
#include "display.h"
#include <SPI.h>
#include <Wire.h>
#include "touch_pins.h"
#include <SD.h>
#include <WiFi.h>
#include <WiFiClient.h>
#include <HTTPClient.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <Preferences.h>
#include <time.h>
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#if MBEDTLS_VERSION_MAJOR < 3
#define mbedtls_sha256_starts mbedtls_sha256_starts_ret
#define mbedtls_sha256_update mbedtls_sha256_update_ret
#define mbedtls_sha256_finish mbedtls_sha256_finish_ret
#endif
static BueDisplay lcd;static Preferences prefs;
static String server,line;static bool sd=false;
static void status(const char* s){lcd.fillScreen(0);lcd.setCursor(8,30);lcd.println("bueOS standalone installer");lcd.setCursor(8,80);lcd.println(s);Serial.println(s);}
static bool install(){
 if(!sd||WiFi.status()!=WL_CONNECTED||!server.startsWith("http://")){status("Need SD, WiFi and HTTP server");return false;}
 WiFiClient tls;HTTPClient h;h.setTimeout(5000);
 if(!h.begin(tls,server+"/manifest"))return false;
 int code=h.GET();String manifest=code==200?h.getString():"";h.end();
 if(manifest.indexOf('\n')!=64)return false;String hash=manifest.substring(0,64);
 int expected=manifest.substring(65).toInt();if(expected<32||expected>0x140000)return false;
 SD.mkdir("/bueos_sys");SD.mkdir("/bueos_sys/kernel");SD.mkdir("/bueos_sys/ui");SD.mkdir("/apps");SD.mkdir("/installed");SD.mkdir("/files");
 if(!h.begin(tls,server+"/firmware.bin"))return false;
 if(h.GET()!=200||h.getSize()!=expected){h.end();return false;}
 SD.remove("/bueos_sys/kernel/incoming.bin");File f=SD.open("/bueos_sys/kernel/incoming.bin",FILE_WRITE);if(!f){h.end();return false;}
 status("Downloading system to SD...");
 mbedtls_sha256_context ctx;mbedtls_sha256_init(&ctx);mbedtls_sha256_starts(&ctx,0);
 uint8_t buf[2048];int received=0;uint32_t last=millis();auto stream=h.getStreamPtr();bool ok=true;
 while(received<expected){int n=min(stream->available(),min(2048,expected-received));
  if(n>0){n=stream->readBytes(buf,n);if(n>0){if(f.write(buf,n)!=(size_t)n){ok=false;break;}mbedtls_sha256_update(&ctx,buf,n);received+=n;last=millis();}}
  if(millis()-last>7000){ok=false;break;}delay(1);
 }
 f.close();h.end();uint8_t digest[32];char hex[65];mbedtls_sha256_finish(&ctx,digest);mbedtls_sha256_free(&ctx);
 for(int i=0;i<32;i++)snprintf(hex+2*i,3,"%02x",digest[i]);
 if(!ok||received!=expected||hash!=String(hex)){SD.remove("/bueos_sys/kernel/incoming.bin");status("Download failed; retry install");return false;}
 status("Verified. Installing flash...");f=SD.open("/bueos_sys/kernel/incoming.bin");
 auto dest=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,nullptr);auto run=esp_ota_get_running_partition();auto next=esp_ota_get_next_update_partition(nullptr);
 if(!dest||!run||run->address==dest->address||!next||next->address!=dest->address){f.close();status("Unsafe OTA layout; use full USB Deploy");return false;}
 uint8_t first=0;if(esp_partition_read(dest,0,&first,1)!=ESP_OK||first!=0xff){f.close();status("Second slot occupied; use USB Deploy");return false;}
 if(!Update.begin(expected,U_FLASH)){f.close();return false;}
 ok=Update.writeStream(f)==(size_t)expected;f.close();
 if(!ok){Update.abort();return false;}if(!Update.end(true))return false;
 SD.remove("/bueos_sys/kernel/kernel.bin");SD.rename("/bueos_sys/kernel/incoming.bin","/bueos_sys/kernel/kernel.bin");
 prefs.putString("installed",hash);prefs.putUChar("crashes",0);prefs.putBool("booting",false);
 status("Installed. Restarting bueOS");delay(250);ESP.restart();return true;
}
void setup(){
 Serial0.end();Serial.begin(115200);pinMode(LCD_CS,OUTPUT);digitalWrite(LCD_CS,HIGH);pinMode(SD_CS,OUTPUT);digitalWrite(SD_CS,HIGH);
 SPI.begin(12,13,11);Wire.begin(TOUCH_SDA,TOUCH_SCL,TOUCH_I2C_HZ);Wire.setTimeOut(20);lcd.init();lcd.setRotation(0);lcd.invertDisplay(true);lcd.madctl();lcd.setTextColor(0xffff);
 sd=SD.begin(5,SPI,4000000);status(sd?"SD mounted. USB: install":"SD missing. Format FAT32 on PC");
 prefs.begin("bueos",false);server=prefs.getString("server","");if(server.startsWith("https://")){server="http://"+server.substring(8);prefs.putString("server",server);}prefs.remove("ca");String ssid=prefs.getString("ssid","");
 WiFi.mode(WIFI_STA);WiFi.setTxPower(WIFI_POWER_8_5dBm);if(ssid.length())WiFi.begin(ssid.c_str(),prefs.getString("pass","").c_str());configTime(0,0,"pool.ntp.org");
 Serial.println("wifi SSID|PASSWORD ; server http://IP:8443 ; epoch SECONDS ; install");
}
void loop(){
 for(int budget=0;budget<32&&Serial.available();budget++){char c=Serial.read();if(c=='\r')continue;if(c!='\n'){if(line.length()<240)line+=c;continue;}
 if(line.startsWith("server http://")){server=line.substring(7);prefs.putString("server",server);}
 else if(line.startsWith("epoch ")){timeval tv={};tv.tv_sec=strtoll(line.c_str()+6,nullptr,10);settimeofday(&tv,nullptr);}
 else if(line.startsWith("wifi ")){int i=line.indexOf('|');if(i>5){String ssid=line.substring(5,i),pass=line.substring(i+1);prefs.putString("ssid",ssid);prefs.putString("pass",pass);WiFi.begin(ssid.c_str(),pass.c_str());}}
 else if(line=="install"){if(!install())status("Install failed; USB install retries");}
 line="";}
 delay(1);
}
#endif
