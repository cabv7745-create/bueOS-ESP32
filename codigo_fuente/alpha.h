#pragma once
#include "bue.h"
namespace bue {
bool touchCalibrationSaved(); bool touchCalibrationActive();
bool oobeBegin(); bool oobeInput(bool down,int x,int y);
bool bootInput(bool down,int x,int y);
void stateIcon(int level,int x=208,int y=24);
void loadingFrame(const String& label,unsigned frame);
}
