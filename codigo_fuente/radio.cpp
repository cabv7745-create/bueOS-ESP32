#include "bue_locale.h"
#include "bue.h"
#include "ux.h"
#include "sounds.h"
#include <WiFi.h>
#include <AudioFileSource.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "artifact_ca.h"
#include "browser_ca.h"
#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
namespace bue {
// ESP8266Audio input adapter: HTTPClient owns redirects and TLS validation.
class RadioStream : public AudioFileSource {
 WiFiClient plain; WiFiClientSecure secure; HTTPClient http;
 String trust; uint32_t pos=0; bool opened=false;
public:
 String error;
 ~RadioStream() override {close();}
 bool open(const char* address) override {
  close();pos=0;String u(address);bool tls=u.startsWith("https://");
  if(tls){
   if(time(nullptr)<1735689600){configTime(0,0,"pool.ntp.org","time.nist.gov");error="Clock not ready; wait, retry";return false;}
   trust=String(BUE_ARTIFACT_CA)+BUE_BROWSER_GOOGLE_CA;
   secure.setCACert(trust.c_str());secure.setHandshakeTimeout(4);
  }
  http.useHTTP10(true);http.setTimeout(1500);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);http.setRedirectLimit(3);
  if(!http.begin(tls?static_cast<WiFiClient&>(secure):plain,u)){error="Invalid stream URL";return false;}
  http.addHeader("Accept-Encoding","identity");http.addHeader("Icy-MetaData","0");
  int code=http.GET();if(code!=200){error=code<0?"Connection/TLS: "+http.errorToString(code):"HTTP status "+String(code);http.end();return false;}
  opened=true;return true;
 }
 uint32_t read(void* data,uint32_t len) override {
  if(!opened)return 0;auto stream=http.getStreamPtr();
  uint32_t start=millis();while(!stream->available()&&http.connected()&&millis()-start<1500)delay(1);
  int available=stream->available();if(available<=0)return 0;
  int n=stream->read(static_cast<uint8_t*>(data),min(len,static_cast<uint32_t>(available)));
  if(n>0){pos+=n;return n;}return 0;
 }
 uint32_t readNonBlock(void* data,uint32_t len) override {
  if(!opened||!http.getStreamPtr()->available())return 0;return read(data,len);
 }
 bool close() override {http.end();opened=false;return true;}
 bool isOpen() override {return opened;}
 uint32_t getPos() override {return pos;}
 uint32_t getSize() override {return 0;}
};
static bool page=false;static String url="https://radio.weatherusa.net/NWR/KEC61_2.mp3",path="/radios.txt",status="NOAA KEC61 ready; tap Play";static String stations[24];static int count=0,index=0;
static RadioStream* source=nullptr;static AudioFileSourceBuffer* buffer=nullptr;static AudioGeneratorMP3* decoder=nullptr;static AudioOutputI2S* output=nullptr;
static void stop(){if(decoder){decoder->stop();delete decoder;decoder=nullptr;}delete buffer;buffer=nullptr;delete source;source=nullptr;delete output;output=nullptr;soundSuspend(false);}
static void paint(){screen.fillScreen(0);screen.setTextSize(1);screen.setTextColor(0xffff);const String rows[]={"Online radio", "URL: "+url.substring(0,68),"Play URL     Stop", "List file: "+path.substring(0,28),"Load list     Next station",status.substring(0,36),"< Home (audio continues)"};for(int i=0;i<7;i++){int y=i==6?280:12+i*42;screen.fillRoundRect(4,y,232,32,3,0x18e3);screen.setCursor(10,y+(i==1?3:12));if(i==1){screen.print(rows[i].substring(0,34));screen.setCursor(10,y+17);screen.print(rows[i].substring(34,68));}else screen.print(rows[i]);}}
void radioOpen(){page=true;paint();screen.zoom();}
static void play(){
 stop();url.trim();
 if(WiFi.status()!=WL_CONNECTED)status="WiFi is not connected";
 else if((!url.startsWith("http://")&&!url.startsWith("https://"))||url.length()>240)status="Use HTTP(S) MP3, max 240 chars";
 else {
  status="Connecting / checking TLS...";paint();source=new RadioStream();
  if(!source->open(url.c_str())){status=source->error;Serial.println("Radio: "+status);stop();}
  else {
   buffer=new AudioFileSourceBuffer(source,16384);soundSuspend(true);
   output=new AudioOutputI2S();output->SetPinout(16,17,15);output->SetGain(0.15);
   decoder=new AudioGeneratorMP3();
   if(!decoder->begin(buffer,output)){stop();status="Stream failed / not MP3";}
   else status="Playing MP3 / "+String(url.startsWith("https://")?"HTTPS":"HTTP");
  }
 }paint();
}
void radioTick(){if(decoder&&decoder->isRunning()&&!decoder->loop()){stop();status="Stream ended or decoder failed";if(page&&!oskActive())paint();}}
bool radioInput(bool tap,int x,int y){if(!page)return false;if(oskActive()){oskTick(tap,x,y);if(!oskActive())paint();return true;}if(!tap)return true;if(y>=280){page=false;home();return true;}if(y>=54&&y<86)oskOpen(url);else if(y>=96&&y<128){if(x<120)play();else{stop();status="Stopped";paint();}}else if(y>=138&&y<170)oskOpen(path);else if(y>=180&&y<212){if(x<120){count=0;File f=filesReady?files().open(path):File();if(!f)status="File unavailable";else{while(f.available()&&count<24){String s=f.readStringUntil('\n');s.trim();if((s.startsWith("http://")||s.startsWith("https://"))&&s.length()<=240)stations[count++]=s;}f.close();index=0;status=String(count)+" stations loaded";if(count)url=stations[0];}paint();}else if(count){url=stations[index];index=(index+1)%count;play();}}return true;}
}
