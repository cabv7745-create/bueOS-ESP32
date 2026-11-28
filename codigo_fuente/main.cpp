#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "kernel.h"
void setup(){Serial0.end();Serial.begin(115200);bue::halBegin();bue::kernelBegin();bue::recoveryBegin();}
void loop(){bue::kernelTick();}
#endif