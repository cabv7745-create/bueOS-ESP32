#pragma once
#include <Arduino.h>
namespace bue {
void modulesEnable();void modulesTick();bool moduleInput(bool down,int x,int y);
void moduleOpen();String moduleTitle();void sdScanStart();void sdScanTick();bool sdMountProbe();
}
