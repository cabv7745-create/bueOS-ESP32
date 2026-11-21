#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "ux.h"
#include <WiFi.h>
#include <WebServer.h>
namespace bue {
static WebServer web(80);
static bool active=false, routes=false, bad=false;
static File incoming;
static String destination;
static bool uiUpload=false;
static size_t total=0;
static uint32_t lastChunk=0;
static void cancelUpload(){if(incoming)incoming.close();if(filesReady)files().remove("/apps/.upload.tmp");}
bool appUploadStart(){
 if(active)return true;
 if(!filesReady){Serial.println("Upload needs storage. With SD removed: format-lfs (ERASES LittleFS)");return false;}
 storagePrepare();
 if(!routes){
  web.on("/",HTTP_GET,[]{web.send(200,"text/html","<!doctype html><meta name='viewport' content='width=device-width'><h1>bueOS app upload</h1><p>Upload an app-builder .bue file (max 8192 bytes), or a .bueosux UI pack (legacy or 44x44 icons). UI installs restart the board. Then return to the file manager and install it.</p><form method='post' action='/upload' enctype='multipart/form-data'><input type='file' name='app' accept='.bue,.bueosux' required><button>Upload</button></form>");});
  web.on("/upload",HTTP_POST,[]{web.send(bad?400:200,"text/plain",bad?"Upload rejected: use a valid BUE1 .bue file, max 8192 bytes.":"Saved. Apps: tap X then install. UI packs: restarting automatically.");},[]{
   HTTPUpload &u=web.upload();
   if(u.status==UPLOAD_FILE_START){
    cancelUpload();bad=false;total=0;lastChunk=millis();String name=u.filename;
    uiUpload=name.endsWith(".bueosux");
    if(name.length()>48||(!name.endsWith(".bue")&&!uiUpload))bad=true;
    for(size_t i=0;i<name.length();i++){char c=name[i];if(!isalnum((unsigned char)c)&&c!='_'&&c!='-'&&c!='.')bad=true;}
    if(name.startsWith(".")||name.indexOf("..")>=0)bad=true;
    destination=uiUpload?"/incoming.bueosux":"/apps/"+name;
    if(!bad){incoming=files().open("/apps/.upload.tmp",FILE_WRITE);if(!incoming)bad=true;}
   }else if(u.status==UPLOAD_FILE_WRITE){
    lastChunk=millis();total+=u.currentSize;
    if(total>(uiUpload?11676:8192))bad=true;
    if(!bad&&(statusTransfer(),incoming.write(u.buf,u.currentSize))!=u.currentSize)bad=true;
   }else if(u.status==UPLOAD_FILE_END){
    if(incoming)incoming.close();
    File f=files().open("/apps/.upload.tmp");char magic[5]={};if(f)f.readBytes(magic,5);f.close();
    if(!uiUpload&&(total<5||memcmp(magic,"BUE1\n",5)))bad=true;
    if(!bad){files().remove(destination);if(!files().rename("/apps/.upload.tmp",destination))bad=true;}
    if(!bad&&uiUpload){bad=!themeInstall(destination.c_str());if(!bad)themeReboot();files().remove(destination);}
    cancelUpload();
   }else if(u.status==UPLOAD_FILE_ABORTED){bad=true;cancelUpload();}
   yield();
  });routes=true;
 }
 WiFi.mode(WIFI_AP_STA);WiFi.setTxPower(WIFI_POWER_8_5dBm);
 if(!WiFi.softAP("bueOS-Apps","bueos-upload",1,false,2))return false;
 web.begin();active=true;Serial.println("App upload: WiFi bueOS-Apps / password bueos-upload / http://192.168.4.1");return true;
}
void appUploadStop(){if(!active)return;web.stop();cancelUpload();WiFi.softAPdisconnect(true);active=false;}
void appUploadTick(){if(active){web.handleClient();if(incoming&&millis()-lastChunk>15000){bad=true;cancelUpload();}}}
}
#endif
