#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include <FS.h>
#include <SD.h>
#include <LittleFS.h>
namespace bue {
bool storagePrepareChecked(){
 if(!filesReady)return false;
 statusTransfer();bool ok=true;
 const char* dirs[]={"/bueos_sys","/bueos_sys/kernel","/bueos_sys/ui","/apps","/installed","/files"};
 for(auto d:dirs){if(!files().exists(d)&&!files().mkdir(d))ok=false;File dir=files().open(d);if(!dir||!dir.isDirectory())ok=false;dir.close();yield();}
 File f=files().open("/bueos_sys/ui/version.txt",FILE_WRITE);
 if(!f)ok=false;else {if(f.println(BUE_VERSION)==0)ok=false;f.close();}
 return ok;
}
void storagePrepare(){if(!storagePrepareChecked())Serial.println("Storage preparation failed; check card format, free space and wiring");}
// Bounded to avoid untrusted directory trees or recursive stack exhaustion.
static void removeTree(String path,int depth){
 if(depth>8)return;
 File d=files().open(path);if(!d||!d.isDirectory()){d.close();files().remove(path);return;}
 for(int n=0;n<256;n++){
  File f=d.openNextFile();if(!f)break;
  String name=f.name();bool dir=f.isDirectory();f.close();
  String child=name.startsWith("/")?name:path+"/"+name;
  if(dir)removeTree(child,depth+1);else files().remove(child);yield();
 }
 d.close();files().rmdir(path);
}
static bool eraseSD(const String& path,int depth){
 if(depth>16)return false;File d=SD.open(path);if(!d||!d.isDirectory())return false;
 bool ok=true;int budget=0;
 for(;budget<4096;budget++){File f=d.openNextFile();if(!f)break;String name=f.name();bool dir=f.isDirectory();f.close();String child=name.startsWith("/")?name:(path=="/"?"/":path+"/")+name;if(dir){if(!eraseSD(child,depth+1)||!SD.rmdir(child))ok=false;}else if(!SD.remove(child))ok=false;yield();}d.close();return ok&&budget<4096;
}
bool storageEraseUser(){
 bool sdOK=storage&&eraseSD("/",0);
 LittleFS.end();bool ok=LittleFS.format();bool mounted=ok&&LittleFS.begin(false);
 filesReady=storage||mounted;storagePrepare();
 bool complete=sdOK&&ok&&mounted;
 Serial.println(complete?"SD and LittleFS erased":"Erase incomplete: SD missing/failure or LittleFS failure");
 return complete;
}
}
#endif
