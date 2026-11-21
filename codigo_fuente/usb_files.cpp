#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include <mbedtls/base64.h>
namespace bue {
static bool enabled=false;static File out;static size_t expected=0,received=0;static String dest;static uint32_t checksum=~0u,last=0;
static void abortFile(){out.close();if(filesReady)files().remove("/files/.usb.tmp");}
void usbFilesEnable(bool v){enabled=v;if(!v)abortFile();Serial.println(v?"USBFILE READY":"USBFILE CLOSED");}
bool usbFileCommand(const char* line){
 if(strncmp(line,"UF ",3))return false;
 if(!enabled||!filesReady){Serial.println("UF ERR enable USB files in Settings");return true;}
 last=millis();String s=line;
 if(s.startsWith("UF BEGIN ")){abortFile();int split=s.indexOf(' ',9);String name=s.substring(9,split);expected=s.substring(split+1).toInt();received=0;checksum=~0u;bool ok=split>9&&name.length()<=48&&expected>0&&expected<=4*1024*1024;
 for(char c:name)if(!isalnum((unsigned char)c)&&c!='.'&&c!='_'&&c!='-')ok=false;
 if(name.startsWith(".")||name.indexOf("..")>=0)ok=false;
 storagePrepare();dest="/files/"+name;if(ok)out=files().open("/files/.usb.tmp",FILE_WRITE);Serial.println(ok&&out?"UF OK":"UF ERR invalid name/size/storage");
 }else if(s.startsWith("UF DATA ")){uint8_t b[48];size_t n=0;String data=s.substring(8);bool ok=out&&mbedtls_base64_decode(b,sizeof b,&n,(const unsigned char*)data.c_str(),data.length())==0&&n>0&&received+n<=expected;
 if(ok)ok=(statusTransfer(),out.write(b,n))==n;if(ok){received+=n;for(size_t j=0;j<n;j++){checksum^=b[j];for(int i=0;i<8;i++)checksum=(checksum>>1)^((checksum&1)?0xedb88320:0);}}else abortFile();Serial.println(ok?"UF OK":"UF ERR chunk/write");
 }else if(s.startsWith("UF END ")){uint32_t wanted=strtoul(line+7,nullptr,16);bool ok=out&&received==expected&&wanted==~checksum;out.close();if(ok&&files().exists(dest))ok=false;if(ok)ok=files().rename("/files/.usb.tmp",dest);if(!ok)abortFile();Serial.println(ok?"UF DONE":"UF ERR size/CRC/existing file/storage");
 }else {abortFile();Serial.println("UF ERR cancelled");}return true;
}
void usbFilesTick(){if(out&&millis()-last>15000){abortFile();Serial.println("UF ERR timeout");}}
}
#endif
