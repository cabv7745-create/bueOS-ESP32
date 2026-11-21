#pragma once
#include <Arduino.h>
namespace bue {
struct Task {const char* name; void (*run)(); uint32_t period,next,runs,maxMs;};
bool wifiConfigure(const String& ssid,const String& password);
void wifiSavedCredentials(String& ssid,String& password);
void wifiConnectSaved(); void wifiDisconnect(); String wifiStatusText();
void kernelBegin(); void kernelTick(); void kernelReport();
void desktopOpen(int page); bool desktopInput(bool down,int x,int y);
bool hubLaunch(const String& name); String hubCatalog(); bool hubDownload(const String& name); void serverConfigure(const String& url); String serverAddress();
}
