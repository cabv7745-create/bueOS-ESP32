#pragma once
#include <Adafruit_GFX.h>
#include <LovyanGFX.hpp>
#include <SPI.h>
#include "droid_sans.h"
class BuePanel : public lgfx::LGFX_Device {
 lgfx::Bus_SPI bus; lgfx::Panel_ILI9341 panel;
public:
 BuePanel(){
 auto b=bus.config(); b.spi_host=SPI2_HOST;b.spi_mode=0;b.freq_write=20000000;b.freq_read=16000000;b.spi_3wire=false;b.use_lock=true;b.dma_channel=SPI_DMA_CH_AUTO;b.pin_sclk=12;b.pin_mosi=11;b.pin_miso=13;b.pin_dc=9;bus.config(b);panel.setBus(&bus);
 auto p=panel.config();p.pin_cs=10;p.pin_rst=6;p.panel_width=240;p.panel_height=320;p.memory_width=240;p.memory_height=320;p.offset_rotation=0;p.invert=true;p.rgb_order=false;p.readable=false;p.bus_shared=true;panel.config(p);setPanel(&panel);
 }
};
// All old drawing calls now compose off-screen. Two full RGB565 buffers:
// screen is the app frame, staging is the presented/animation frame.
class BueDisplay : public lgfx::LGFX_Sprite {
 BuePanel panel; lgfx::LGFX_Sprite staging;
 uint16_t fontColor=0xffff; int slideMode=0;
 uint16_t turnMs=220; uint32_t started=0; bool closing=false; bool transition=false; uint32_t last=0;
public:
 void setTextColor(uint32_t c){fontColor=c;lgfx::LGFX_Sprite::setTextColor(c);}
 void setTextColor(uint32_t c,uint32_t bg){fontColor=c;lgfx::LGFX_Sprite::setTextColor(c,bg);}
 size_t write(uint8_t c) override {
 if(c==10){setCursor(0,getCursorY()+14);return 1;} if(c==13)return 1;
 if(c<32||c>127)c=63; const GFXglyph &g=bueDroidGlyphs[c-32];
 int x=getCursorX(),y=getCursorY();
 if(x+g.xAdvance>width()){x=0;y+=14;}
 for(int j=0;j<g.height;j++)for(int i=0;i<g.width;i++){int bit=j*g.width+i;if(bueDroidBits[g.bitmapOffset+bit/8]&(128>>(bit%8)))drawPixel(x+i,y+j,fontColor);}
 setCursor(x+g.xAdvance,y);return 1;
 }
 using lgfx::LGFX_Sprite::write;
 BueDisplay():lgfx::LGFX_Sprite(&panel),staging(&panel){}
 void init(){
 // Maker reset sequence: idle high, low 100 ms, high 50 ms before init.
 pinMode(6,OUTPUT);digitalWrite(6,HIGH);delay(50);digitalWrite(6,LOW);delay(100);digitalWrite(6,HIGH);delay(50);
 panel.init();panel.setRotation(0);setColorDepth(16);staging.setColorDepth(16);setPsram(true);staging.setPsram(true);createSprite(240,320);staging.createSprite(240,320);Serial.printf("PSRAM: %u bytes; frame buffers: %s\n",ESP.getPsramSize(),getBuffer()&&staging.getBuffer()?"ready":"FAILED");}
 void invertDisplay(bool enabled){panel.invertDisplay(enabled);}
 void madctl(bool corrected=true){panel.setRotation(corrected?0:2);}
 void drawRGBBitmap(int x,int y,const uint16_t* p,int w,int h){pushImage(x,y,w,h,p);}
 void zoom(bool out=false){if(!getBuffer()||!staging.getBuffer())return;slideMode=0;closing=out;started=millis();transition=true;}
 void turnstile(uint8_t speed=4){if(!getBuffer()||!staging.getBuffer())return;turnMs=260-speed*10;slideMode=3;started=millis();transition=true;}
 void slide(bool down){if(!getBuffer()||!staging.getBuffer())return;slideMode=down?2:1;started=millis();transition=true;}
 void present(){
 if(!getBuffer()||!staging.getBuffer())return;
 if(millis()-last<16)return;last=millis();
 auto src=(uint16_t*)getBuffer();auto dst=(uint16_t*)staging.getBuffer();
 if(transition&&slideMode==3){
 float t=min(1.0f,(millis()-started)/float(turnMs));
 // Each band shares its sampling map. Keep the hot row and map in SRAM.
 uint8_t columns[240];uint16_t row[240];
 for(int band=0;band<4;band++){
  float u=max(0.0f,min(1.0f,(t-band*0.08f)/0.76f));
  int w=max(1,int(240*sinf(u*1.5707963f)));
  for(int x=0;x<w;x++)columns[x]=x*240/w;
  for(int y=band*80;y<(band+1)*80;y++){
   auto target=dst+y*240;
   if(w==240){memcpy(target,src+y*240,480);continue;}
   memcpy(row,src+y*240,480);
   for(int x=0;x<w;x++)target[x]=row[columns[x]];
   memset(target+w,0,(240-w)*2);
  }
 }
 staging.pushSprite(0,0);if(t>=1){transition=false;slideMode=0;}return;
 }
 if(transition&&slideMode){float t=min(1.0f,(millis()-started)/280.0f);float ease=t*t*t*(t*(t*6-15)+10);
 int offset=int(320*(1-ease));memset(dst,0,240*320*2);
 if(slideMode==1){for(int y=offset;y<320;y++)memcpy(dst+y*240,src+(y-offset)*240,480);}
 else {for(int y=0;y<320-offset;y++)memcpy(dst+y*240,src+(y+offset)*240,480);}
 staging.pushSprite(0,0);if(t>=1){transition=false;slideMode=0;}return;}
 if(transition){float t=min(1.0f,(millis()-started)/220.0f);float ease=t*t*t*(t*(t*6-15)+10);float scale=closing?1.0f-.85f*ease:.15f+.85f*ease;
 int w=max(1,int(240*scale)),h=max(1,int(320*scale)),ox=(240-w)/2,oy=(320-h)/2;
 int columns[240];for(int x=0;x<w;x++)columns[x]=x*240/w;
 memset(dst,0,240*320*2);for(int y=0;y<h;y++){auto row=src+(y*320/h)*240;auto target=dst+(y+oy)*240+ox;for(int x=0;x<w;x++)target[x]=row[columns[x]];}
 staging.pushSprite(0,0);if(t>=1){transition=false;memcpy(dst,src,240*320*2);staging.pushSprite(0,0);}return;}
 // Send only changed full-width row bands, keeping shared SPI at its proven speed.
 int first=-1,lastRow=-1;for(int y=0;y<320;y++){if(memcmp(src+y*240,dst+y*240,480)){if(first<0)first=y;lastRow=y;}}
 if(first>=0){memcpy(dst+first*240,src+first*240,(lastRow-first+1)*480);panel.pushImage(0,first,240,lastRow-first+1,dst+first*240);}
 }
 bool animating() const{return transition;}
};
class BueCanvas : public GFXcanvas16 {
public:
 BueCanvas(int w,int h):GFXcanvas16(w,h){GFXcanvas16::setFont(&bueDroidSans);}
 void setFont(const GFXfont* = nullptr){GFXcanvas16::setFont(&bueDroidSans);}
 void setCursor(int16_t x,int16_t y){GFXcanvas16::setCursor(x,y+10);}
 uint16_t* pixels(){return getBuffer();}
 void pushSprite(BueDisplay* d,int x,int y){d->drawRGBBitmap(x,y,getBuffer(),width(),height());}
};
