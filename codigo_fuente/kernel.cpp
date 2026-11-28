#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "kernel.h"
#include "alpha.h"
#include "modules.h"
#include "sounds.h"
namespace bue {
void usbFilesTick();
static void usbTick(){usbFilesTick();}
static void input(){if(usbUpdateActive())return;int x=0,y=0;bool down=touch(x,y);if(touchInputCancelled()){uiCancelTouch();notificationCancelTouch();desktopCancelTouch();browserCancelTouch();return;}static bool wasDown=false;if(down&&!wasDown&&uiOverlayAllowed())soundPlay(Sound::Click);wasDown=down;if(bootInput(down,x,y)||oobeInput(down,x,y)||vncInput(down,x,y)||touchCalibrationInput(down)||notificationInput(down,x,y)||browserInput(down,x,y)||recoveryInput(down,x,y)||(uiOverlayAllowed()&&moduleInput(down,x,y))||desktopInput(down,x,y)){uiCancelTouch();return;}uiTick(down,x,y);}
static Task tasks[]={{"USB files",usbTick,100,0,0,0},{"console",commandTick,2,0,0,0},{"boot/update",recoveryTick,10,0,0,0},{"uploads",appUploadTick,10,0,0,0},{"input/UI/apps",input,5,0,0,0}};
void kernelBegin(){Serial.println("bueOS monolithic modular kernel: shared address space, cooperative services");}
void kernelReport(){for(auto &t:tasks)Serial.printf("%s runs=%lu max=%lums\n",t.name,(unsigned long)t.runs,(unsigned long)t.maxMs);}
void kernelTick(){usbUpdateTick();for(auto &t:tasks){uint32_t now=millis();if(int32_t(now-t.next)>=0){t.next=now+t.period;uint32_t started=millis();t.run();uint32_t elapsed=millis()-started;t.runs++;t.maxMs=max(t.maxMs,elapsed);if(elapsed>250)Serial.printf("Kernel: %s blocked %ums\n",t.name,elapsed);}yield();}modulesTick();sdScanTick();vncTick();radioTick();soundTick();screen.present();statusTick();delay(1);}
}
#endif
