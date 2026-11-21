#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include <esp32-hal-rgb-led.h>
namespace bue {
static bool ready=false,booting=true,panicState=false;
static uint32_t activeUntil=0,lastFrame=0;
static void color(uint8_t r,uint8_t g,uint8_t b){
 if(!ready)return;
 // Use the Arduino core's RMT implementation. Never link driver/rmt.h:
 // ESP-IDF aborts before setup when legacy and new RMT drivers coexist.
 rgbLedWrite(48,r,g,b);
}
void statusBegin(){ready=true;
 Serial.println("RGB: Arduino core RMT GPIO48");color(20,0,0);}
void statusReady(){booting=false;panicState=false;}
void statusTransfer(){activeUntil=millis()+350;}
void statusPanic(){panicState=true;color(0,0,24);}
void statusTick(){uint32_t now=millis();if(now-lastFrame<40)return;lastFrame=now;
 if(panicState){color(0,0,24);return;}
 if(booting){color((now/350)%2?20:0,0,0);return;}
 if(int32_t(activeUntil-now)>0){color(0,(now/100)%2?24:2,0);return;}
 uint32_t phase=now%2400;uint8_t v=2+(phase<1200?phase:2400-phase)*18/1200;color(0,v,v);
}
}
#endif
