#pragma once
#include "bue.h"
#include "palette.h"
namespace bue {
struct Theme {uint16_t bg=palette::BG_DARK,accent=palette::GREEN_MAIN,panel=palette::BG_DARK;uint8_t wallpaper=0,speed=4;char title[25]="bueOS";char labels[3][13]={"Flappy","Clock","Settings"};uint16_t icons[4][1936]={};uint8_t iconSize=44;bool ginger=false;bool genericCustom=false;bool custom=false;};
extern Theme theme;
bool mobileTheme(); const char* themeModeLabel(); void cycleThemeMode();
bool christmasTheme(); void setChristmasTheme(bool enabled); bool snowFrameDue(); void drawSnow();
void uxBegin();bool uxTick(bool tap,int x,int y);void uxOpen(int page);void oskOpen(String& target,bool secret=false);bool oskTick(bool tap,int x,int y);bool oskActive();void wallpaperTick();bool themeInstall(const char* path);void themeReboot();
}
