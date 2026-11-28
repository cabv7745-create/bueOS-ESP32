#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include "ux.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <Preferences.h>
namespace bue {
static WiFiClient stream;
static bool opened=false,running=false,wasDown=false,ignoreContact=false,typing=false,editing=false;
static String host,port="8081",message,line,draft;
static uint8_t* jpeg=nullptr;
static size_t length=0,received=0;
static uint32_t activity=0,frames=0,epoch=0,lastPointer=0;
static int px=0,py=0;
static bool game=false,gameReady=false,emulator=false;
static uint32_t gamePoll=0,gameAnim=0;
static String gameStatus="Tap Connect to launch Luanti";
static String request(const String& path,const String& body=""){
 HTTPClient h;h.setConnectTimeout(emulator?2500:500);h.setTimeout(emulator?3000:1000);
 if(!h.begin("http://"+host+":"+port+path)){message="Invalid PC address";return "";}
 int code;if(body.length()){h.addHeader("Content-Type","application/json");code=h.POST(body);}else code=h.GET();
 if(code<0){message=code==-1?"Cannot reach PC. Check IP and port.\nCheck bridge bind and firewall.":"PC network: "+HTTPClient::errorToString(code);h.end();return "";}
 if(emulator&&(code<200||code>=300)){message="Emulator bridge HTTP "+String(code);h.end();return "";}
 String result=h.getString();h.end();if(code<200||code>=300){message="PC error "+String(code)+": "+result.substring(0,65);return "";}return result;
}
static void text(int y,const String&s);
static void loading(){screen.fillScreen(0);text(20,"Luanti / PC game");text(65,gameStatus.substring(0,48));text(100,message.substring(0,48));text(185,"Back        Ready (world opened on PC)");}

static void text(int y,const String&s){screen.setTextColor(0xffff);screen.setTextSize(1);screen.setCursor(5,y);screen.print(bue::translate(s));}
static void setupPaint(){screen.fillScreen(0);text(12,emulator?"Emulator / Android 2.3":"Remote viewer / MJPEG LAN");text(50,"Host: "+host);text(95,"Port: "+port);text(155,"Save / Connect");text(215,message.substring(0,76));text(300,"< Home");}
static bool control(const String& data){HTTPClient h;h.setConnectTimeout(200);h.setTimeout(300);h.begin("http://"+host+":"+port+"/input");h.addHeader("Content-Type","application/json");int result=h.POST(data);h.end();if(result!=204){message="PC input failed: "+String(result);return false;}return true;}
static void pointer(bool down,int x,int y){control("{\"type\":\"pointer\",\"x\":"+String(x)+",\"y\":"+String(y)+",\"down\":"+(down?"true":"false")+"}");}
static void bar(){if(game){screen.fillRect(0,160,320,80,0x2104);screen.drawCircle(50,197,30,0x07ff);text(166,"Joystick         Look left / right");text(204,"               Jump  Dig  Place");text(226,"Back       Ready / keyboard on PC");return;}screen.fillRect(0,280,240,40,0x2104);text(282,"Back   Keyboard   Enter");text(303,message.length()?message.substring(0,38):"FPS "+String(frames*1000.f/max(1UL,millis()-epoch),1));}
static void stop(){if(running)pointer(false,px,py);stream.stop();free(jpeg);jpeg=nullptr;running=false;typing=false;wasDown=false;if(game){request("/game/stop","{}");screen.setRotation(0);}game=false;gameReady=false;emulator=false;}
void vncOpen(){stop();Preferences p;p.begin("buemjpeg",true);host=p.getString("host","");port=p.getString("port","8081");p.end();opened=true;ignoreContact=true;message="Run remote_viewer_server.py on PC";setupPaint();}
void vncViewerOpen(){vncOpen();}
void emulatorOpen(){vncOpen();emulator=true;message="Run emulator_server.py on PC";setupPaint();}
void pcGameOpen(){vncOpen();game=true;message="Luanti: configure PC host then Connect";setupPaint();}
bool vncInput(bool down,int x,int y){
 if(!opened)return false;if(ignoreContact){if(!down)ignoreContact=false;return true;}bool tap=down&&!wasDown;
 if(oskActive()){oskTick(tap,x,y);wasDown=down;editing=true;return true;}
 if(editing){editing=false;if(typing){typing=false;String escaped;for(unsigned i=0;i<draft.length();i++){char c=draft[i];if(c=='"'||c=='\\')escaped+='\\';if(c>=32)escaped+=c;}if(draft.length())control("{\"type\":\"text\",\"text\":\""+escaped+"\"}");screen.fillScreen(0);bar();}else setupPaint();}
 if(running&&game){
  if(!gameReady){if(tap&&y>=175){if(x<70){stop();opened=false;home();}else {String r=request("/game/ready","{}");if(r.length()){gameReady=true;message="";screen.fillScreen(0);bar();}}}wasDown=down;return true;}
  if(tap&&y>=222){stop();opened=false;home();return true;}
  if(down||wasDown){if(tap||!down||millis()-lastPointer>100){String keys="",dx="0";bool dig=false,place=false;
   if(down&&y>=160&&y<222){if(x<95){int ax=x-50,ay=y-197;if(ay<-10)keys="\"w\"";if(ay>10)keys="\"s\"";if(ax<-10){if(keys.length())keys+=",";keys+="\"a\"";}if(ax>10){if(keys.length())keys+=",";keys+="\"d\"";}}
    else if(y<197)dx=x<205?"-12":"12";else if(x<185)keys="\"space\"";else if(x<250)dig=true;else place=tap;}
   control("{\"type\":\"gamepad\",\"keys\":["+keys+"],\"dx\":"+dx+",\"dig\":"+(dig?"true":"false")+",\"place\":"+(place?"true":"false")+"}");lastPointer=millis();}}
  wasDown=down;return true;
 }
 if(running){
  if(tap&&y>=280){pointer(false,px,py);if(x<65){stop();setupPaint();}else if(x<180){draft="";typing=true;oskOpen(draft);}else control("{\"type\":\"key\",\"key\":\"enter\"}");}
  else if(y<280&&(down||wasDown)){if(tap||!down||millis()-lastPointer>=80){if(down){px=x;py=y;}pointer(down,px,py);lastPointer=millis();}}
  wasDown=down;return true;
 }
 wasDown=down;if(!tap)return true;if(y>=280){opened=false;home();return true;}
 if(y>=35&&y<80)oskOpen(host);else if(y>=80&&y<125)oskOpen(port);else if(y>=140&&y<190){
 host.trim();port.trim();
 if(emulator&&(host=="localhost"||host.startsWith("127.")||host=="0.0.0.0"||host.indexOf('/')>=0||host.indexOf(':')>=0)){message="Enter PC LAN IP only.\nUse the separate Port field.";setupPaint();return true;}
 long n=port.toInt();bool valid=port.length()>0;for(unsigned i=0;i<port.length();i++)valid &= isDigit(port[i]);
 if(host.isEmpty()||!valid||n<1||n>65535||WiFi.status()!=WL_CONNECTED){message="Check host, port and WiFi";setupPaint();return true;}
 if(emulator&&request("/emulator/launch","{}").isEmpty()){setupPaint();return true;}
 if(game&&request("/game/launch","{}").isEmpty()){setupPaint();return true;}
 jpeg=(uint8_t*)ps_malloc(65536);if(!jpeg){message="JPEG buffer allocation failed";setupPaint();return true;}
 if(!stream.connect(host.c_str(),n,emulator?2500:500)){free(jpeg);jpeg=nullptr;stream.stop();message="PC connection failed";setupPaint();return true;}
 stream.print("GET /stream HTTP/1.1\r\nHost: "+host+"\r\nConnection: close\r\n\r\n");
 Preferences p;p.begin("buemjpeg",false);p.putString("host",host);p.putString("port",port);p.end();running=true;length=received=0;line="";frames=0;activity=epoch=millis();message="";if(game){screen.setRotation(1);gameStatus="Launching Luanti";loading();}else {screen.fillScreen(0);bar();}
 }return true;
}
void vncTick(){
 if(!running||oskActive()||typing)return;
 if(game&&!gameReady){
  if(millis()-gamePoll>1500){gamePoll=millis();String status=request("/game/status");if(status.length()){gameStatus=status;loading();}}
  if(millis()-gameAnim>60){gameAnim=millis();screen.fillRect(10,140,300,8,0x2104);screen.fillRect(10+(millis()/6)%250,140,50,8,0x07ff);}
  // Drain old portrait frames until the PC world is confirmed ready.
  while(stream.available())stream.read();length=received=0;line="";activity=millis();return;
 }
 uint32_t start=millis();while(stream.available()&&millis()-start<8){
 activity=millis();if(length){int n=stream.read(jpeg+received,min(size_t(stream.available()),length-received));if(n>0)received+=n;if(received==length){if(!screen.drawJpg(jpeg,length,0,0,game?320:240,game?160:280)){message="JPEG decode failed";}else frames++;length=received=0;bar();}continue;}
 char c=stream.read();if(c=='\n'){line.trim();if(line.startsWith("Content-Length:")){received=line.substring(15).toInt();if(received<1||received>65536){stop();message="Invalid / oversized JPEG";setupPaint();return;}}else if(line.isEmpty()&&received){length=received;received=0;}line="";}else if(line.length()<160)line+=c;else {stop();message="Invalid stream headers";setupPaint();return;}
 }
 if(!stream.connected()||millis()-activity>5000){stop();message="Stream disconnected / timed out";setupPaint();}
}
}
#endif
