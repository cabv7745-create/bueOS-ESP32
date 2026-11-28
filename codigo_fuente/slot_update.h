#pragma once
#include <Arduino.h>
#include <esp_ota_ops.h>
// Never choose the next slot automatically: ota_0 is preserved.
class FixedSlotUpdate {
 esp_ota_handle_t handle=0; const esp_partition_t* target=nullptr;
 size_t expected=0,written=0; bool active=false; String error;
 bool fail(const String& text){error=text;return false;}
public:
 const esp_partition_t* destination(){return esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_1,nullptr);}
 bool safe(){
  auto p=destination();auto r=esp_ota_get_running_partition();
  auto first=esp_partition_find_first(ESP_PARTITION_TYPE_APP,ESP_PARTITION_SUBTYPE_APP_OTA_0,nullptr);
  if(!p||!r||!first||!p->size||!first->size)return false;
  uint64_t end=uint64_t(p->address)+p->size;
  if(end>ESP.getFlashChipSize()||p->address%0x10000)return false;
  auto overlaps=[&](const esp_partition_t* a){return uint64_t(p->address)<uint64_t(a->address)+a->size&&uint64_t(a->address)<end;};
  if(overlaps(r)||overlaps(first))return false;
  esp_partition_iterator_t it=esp_partition_find(ESP_PARTITION_TYPE_ANY,ESP_PARTITION_SUBTYPE_ANY,nullptr);
  while(it){auto a=esp_partition_get(it);if(a->address!=p->address&&overlaps(a)){esp_partition_iterator_release(it);return false;}it=esp_partition_next(it);}
  return true;
 }
 bool occupied(){auto p=destination();uint8_t b[32];if(!p||esp_partition_read(p,0,b,sizeof b)!=ESP_OK)return true;for(auto c:b)if(c!=0xff)return true;return false;}
 const char* errorString(){return error.c_str();}
 bool begin(size_t size,int){
  if(active)return fail("Update already active");
  target=destination();if(!safe())return fail("Second slot is running or missing. Use full USB Deploy; first slot will not be overwritten");
  if(!size||size>target->size)return fail("Image exceeds second OTA slot");
  esp_err_t e=esp_ota_begin(target,size,&handle);if(e!=ESP_OK)return fail(String("Erase/begin: ")+esp_err_to_name(e));
  expected=size;written=0;active=true;return true;
 }
 size_t write(uint8_t* data,size_t n){if(!active||written+n>expected){fail("Invalid update size/state");return 0;}auto e=esp_ota_write(handle,data,n);if(e!=ESP_OK){fail(String("Flash write: ")+esp_err_to_name(e));return 0;}written+=n;return n;}
 void abort(){if(active)esp_ota_abort(handle);active=false;}
 bool end(){if(!active||written!=expected){abort();return fail("Incomplete firmware");}auto e=esp_ota_end(handle);active=false;if(e!=ESP_OK)return fail(String("Image validation: ")+esp_err_to_name(e));e=esp_ota_set_boot_partition(target);if(e!=ESP_OK)return fail(String("Boot selection: ")+esp_err_to_name(e));return true;}
};
extern FixedSlotUpdate slotUpdate;
namespace bue {bool confirmSecondSlot(); bool returnToFirstSlot();}
