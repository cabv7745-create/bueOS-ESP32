#include "bue_locale.h"
#include "bue.h"
#include "ux.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <time.h>
#include "artifact_ca.h"
#include "browser_ca.h"
namespace bue {
static bool active=false,held=false,key=false;static String url,body,previous,links[6];static int offset=0,total=0;static uint16_t pageBg=0,pageFg=0xffff;
static uint16_t cssColor(String value,uint16_t fallback){value.trim();value.toLowerCase();if(value.startsWith("#")&&(value.length()==7||value.length()==4)){if(value.length()==4)value="#"+value.substring(1,2)+value.substring(1,2)+value.substring(2,3)+value.substring(2,3)+value.substring(3,4)+value.substring(3,4);for(int i=1;i<7;i++)if(!isxdigit(value[i]))return fallback;uint32_t c=strtoul(value.c_str()+1,nullptr,16);return ((c>>19)&31)<<11|((c>>10)&63)<<5|((c>>3)&31);}if(value=="black")return 0;if(value=="white")return 0xffff;if(value=="red")return 0xf800;if(value=="blue")return 31;return fallback;}
static void styleBody(String raw){pageBg=0;pageFg=0xffff;raw.toLowerCase();String style;int a=raw.indexOf("<body");if(a>=0){int end=raw.indexOf('>',a),b=raw.indexOf("style=\"",a);if(b>=0&&b<end){b+=7;style=raw.substring(b,raw.indexOf('"',b));}}a=raw.indexOf("body{");if(a<0)a=raw.indexOf("body {");if(a>=0){a=raw.indexOf('{',a)+1;style=raw.substring(a,raw.indexOf('}',a))+";"+style;}int pos=0;while(pos<(int)style.length()){int end=style.indexOf(';',pos);if(end<0)end=style.length();String rule=style.substring(pos,end);int colon=rule.indexOf(':');String name=rule.substring(0,colon);name.trim();if(colon>=0){String value=rule.substring(colon+1);if(name=="color")pageFg=cssColor(value,pageFg);if(name=="background-color"||name=="background")pageBg=cssColor(value,pageBg);}pos=end+1;}}
static void paint(){screen.fillScreen(pageBg);screen.setTextSize(1);screen.setTextColor(pageFg);screen.setCursor(4,8);screen.print("Web: "+url.substring(0,32));screen.setCursor(4,38);screen.print(body.substring(offset,offset+900));screen.fillRect(0,224,240,96,0x2104);for(int i=0;i<total;i++){screen.setCursor(4+(i%2)*120,228+(i/2)*16);screen.printf("Link %d",i+1);}screen.setCursor(4,282);screen.print(bue::translate("URL   Go   Back   Home"));screen.setCursor(4,304);screen.print(bue::translate("< Page up          Page down >"));}
static void load(){body="";total=0;offset=0;pageBg=0;pageFg=0xffff;url.trim();if(url.indexOf("://")<0)url="https://"+url;bool tls=url.startsWith("https://");if(!tls&&!url.startsWith("http://")){body="Use HTTP or HTTPS. No JavaScript.";paint();return;}if(WiFi.status()!=WL_CONNECTED){body="Connect WiFi in Settings.";paint();return;}
 screen.fillScreen(0);screen.setCursor(8,80);screen.print(bue::translate("Loading (limited to 12 KB)..."));
 WiFiClient client;WiFiClientSecure secure;String trust=String(BUE_ARTIFACT_CA)+BUE_BROWSER_GOOGLE_CA;
 if(tls){if(time(nullptr)<1735689600){configTime(0,0,"pool.ntp.org","time.nist.gov");body="HTTPS needs correct clock. Wait for WiFi time sync, then Go.";paint();return;}secure.setCACert(trust.c_str());secure.setHandshakeTimeout(4);}
 HTTPClient h;h.setTimeout(3000);h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);h.setRedirectLimit(3);h.setUserAgent("bueOS/0.5 text-browser");h.addHeader("Accept-Encoding","identity");if(!h.begin(tls?static_cast<WiFiClient&>(secure):client,url)){body="Invalid URL";paint();return;}int code=h.GET();if(code!=200){body=code<0?"Connection/TLS failed: "+h.errorToString(code):"HTTP status "+String(code);h.end();paint();return;}
 String raw;raw.reserve(12288);auto stream=h.getStreamPtr();uint32_t start=millis();int size=h.getSize();while(raw.length()<12288&&millis()-start<5000&&(h.connected()||stream->available())){int budget=256;while(budget--&&stream->available()&&raw.length()<12288)raw+=char(stream->read());if(size>=0&&(int)raw.length()>=size)break;delay(1);}h.end();
 styleBody(raw);
 // Text extraction excludes scripts/styles; CSS presentation is handled by paint.
 bool tag=false;String t,skip;for(unsigned i=0;i<raw.length();i++){char c=raw[i];if(c=='<'){tag=true;t="";}else if(c=='>'&&tag){tag=false;t.toLowerCase();if(t.startsWith("script")||t.startsWith("style"))skip=t.startsWith("script")?"script":"style";else if(skip.length()&&t.startsWith("/"+skip))skip="";else if(!skip.length()&&(t.startsWith("br")||t.startsWith("/p")||t.startsWith("/div")||t.startsWith("/h")||t.startsWith("/li")))body+='\n';}else if(tag){if(t.length()<256)t+=c;}else if(!skip.length()&&((c>=32&&c<127)||c=='\n'))body+=c;}
 if(raw.length()>=12288)body+="\n[Page truncated at 12 KB]";
 int pos=0;while(total<6){pos=raw.indexOf("href=\"",pos);if(pos<0)break;pos+=6;int end=raw.indexOf('"',pos);if(end<0)break;String link=raw.substring(pos,end);pos=end+1;if(link.startsWith("//"))link=(tls?"https:":"http:")+link;else if(link.startsWith("/")){int slash=url.indexOf('/',url.indexOf("://")+3);link=(slash<0?url:url.substring(0,slash))+link;}if(link.startsWith("http://")||link.startsWith("https://"))links[total++]=link;}
 body.replace("&amp;","&");body.replace("&lt;","<");body.replace("&gt;",">");body.replace("&nbsp;"," ");paint();}
void browserOpen(const String& address){active=true;held=true;url=address;load();}
void browserCancelTouch(){held=true;}
bool browserInput(bool down,int x,int y){if(!active)return false;bool tap=down&&!held;held=down;if(oskActive()){key=true;oskTick(tap,x,y);return true;}if(key){key=false;paint();}if(!tap)return true;
 if(y>=300){offset=constrain(offset+(x<120?-700:700),0,max(0,(int)body.length()-1));paint();}
 else if(y>=275){if(x<60)oskOpen(url);else if(x<120)load();else if(x<180){if(previous.length()){url=previous;load();}}else{active=false;home();}}
 else if(y>=224&&y<272){int i=((y-224)/16)*2+x/120;if(i<total){previous=url;url=links[i];load();}}return true;}
}
