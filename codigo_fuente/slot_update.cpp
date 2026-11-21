#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "slot_update.h"
FixedSlotUpdate slotUpdate;
namespace bue {
bool returnToFirstSlot(){
 auto first=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,nullptr);
 auto running=esp_ota_get_running_partition();
 if(!first||!running||first->address==running->address)return false;
 // This validates the existing image before changing boot selection; never erase it.
 esp_err_t e=esp_ota_set_boot_partition(first);
 if(e!=ESP_OK){Serial.printf("First-slot boot validation failed: %s\n",esp_err_to_name(e));return false;}
 Serial.println("Returning to preserved first slot; retry update there. No app/filesystem erased.");Serial.flush();delay(200);ESP.restart();return true;
}

bool confirmSecondSlot(){
 if(!slotUpdate.safe()){Serial.println("BU ERR Second OTA slot is running or missing; use full USB Deploy. First slot preserved.");return false;}
 if(!slotUpdate.occupied())return true;
 Serial.println("BU STEP Second OTA slot occupied: choose Continue or Cancel on device");
 screen.fillScreen(0);screen.setFont(nullptr);screen.setTextSize(1);screen.setTextColor(0xffff);
 screen.setCursor(12,65);screen.println(bue::translate("Second OTA slot is occupied."));
 screen.setCursor(12,95);screen.println(bue::translate("Continue replaces that image."));
 screen.setCursor(12,120);screen.println(bue::translate("First OTA slot stays unchanged."));
 screen.setCursor(12,145);screen.println(bue::translate("Previous second-slot image lost."));
 screen.fillRect(12,205,100,45,0x7800);screen.fillRect(128,205,100,45,0x0320);
 screen.setCursor(32,223);screen.print(bue::translate("Cancel"));screen.setCursor(151,223);screen.print(bue::translate("Continue"));screen.present();
 // Require a fresh press and release; the initiating touch cannot accept.
 uint32_t start=millis();bool released=false,pressed=false;int choice=-1;
 while(millis()-start<120000){int x=0,y=0;bool down=touch(x,y);
  if(touchInputCancelled()){pressed=false;choice=-1;}
  else if(!down){if(pressed){uiCancelTouch();return choice==1;}released=true;}
  else if(released&&!pressed){pressed=true;choice=(y>=205&&y<250)?((x>=128&&x<228)?1:((x>=12&&x<112)?0:-1)):-1;}
  delay(5);
 }
 uiCancelTouch();Serial.println("BU STEP Confirmation timed out; cancelled");return false;
}
}
#endif
