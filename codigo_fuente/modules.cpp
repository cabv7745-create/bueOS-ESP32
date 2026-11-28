#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "modules.h"

namespace bue {
static HardwareSerial port(1);
static bool enabled=false,connected=false,open=false,held=true,overlong=false;
static String line,title="Module (not connected)",status="",labels[6];
static uint32_t seen=0;static int count=0;
static void paint(){screen.fillScreen(0x1082);screen.setTextColor(0xffff);screen.setCursor(8,12);screen.print(title);screen.setCursor(8,37);screen.print(status.substring(0,33));for(int i=0;i<count;i++){screen.fillRoundRect(8,64+i*33,224,29,4,0x0253);screen.setCursor(16,74+i*33);screen.print(labels[i]);}screen.setCursor(8,290);screen.print(bue::translate("< Home | module functions"));}
static void send(const String& s){port.println(s);}
static void packet(String s){s.trim();if(s=="PING"){seen=millis();return;}if(s.startsWith("HELLO ")){bool fresh=!connected;connected=true;seen=millis();title=s.substring(6,30);count=0;status="Connected; waiting for GUI";if(fresh&&uiOverlayAllowed())notifyUpdate("Modular module connected; app created");send("DESCRIBE");if(open)paint();return;}if(!connected)return;seen=millis();if(s.startsWith("BUTTON ")&&count<6){labels[count++]=s.substring(7,31);if(open)paint();}else if(s.startsWith("TEXT ")){status=s.substring(5,70);if(open)paint();}else if(s=="CLEAR"){count=0;if(open)paint();}}
void modulesEnable(){if(enabled)return;port.begin(115200,SERIAL_8N1,44,43);enabled=true;Serial.println("Module UART enabled: RX44 TX43, 115200 8N1");}
void modulesTick(){if(!enabled)return;for(int budget=0;budget<128&&port.available();budget++){char c=port.read();if(c=='\n'){if(!overlong)packet(line);line="";overlong=false;}else if(c!='\r'){if(line.length()<95&&!overlong)line+=c;else overlong=true;}}
 if(connected&&millis()-seen>5000){connected=false;count=0;status="Module disconnected";if(open)paint();else if(uiOverlayAllowed())notifyUpdate(status);}}
String moduleTitle(){return connected?title:"Module / enable bus";}
void moduleOpen(){modulesEnable();open=true;held=true;if(!connected)status="Waiting for HELLO / PING";paint();screen.zoom();send("OPEN");}
bool moduleInput(bool down,int x,int y){if(!open)return false;bool tap=down&&!held;held=down;if(!tap)return true;if(y>=275){open=false;send("CLOSE");home();screen.slide(true);}else if(connected&&x>=8&&x<232&&y>=64&&y<64+count*33&&(y-64)%33<29){send("CLICK "+String((y-64)/33));}return true;}
}
#endif
