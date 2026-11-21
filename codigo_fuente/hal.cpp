#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include <SPI.h>
#include "modules.h"
#include <Wire.h>
#include "touch_pins.h"
#include <SD.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <math.h>
namespace bue {
BueDisplay screen;
bool storage=false,kernelPresent=false,filesReady=false;
static bool touchReady=false;
static uint32_t touchRetryAt=0;
static bool touchDebug=false;
static uint32_t settleUntil=0, quietSince=0;
static bool startupQuiet=false;
static uint8_t threshold=144;
uint8_t touchSensitivity(){return threshold;}
void touchTrace(bool enabled){touchDebug=enabled;}
// Raw FT6336U register access; no external touch library required.
static uint8_t touchErrors=0, resetPhase=0;
static uint32_t resetDue=0, pollAt=0;
// Poll throttling is not a finger-up event. Preserve the latest complete sample.
static bool touchDown=false;
static int touchX=0,touchY=0;
static uint32_t touchSampleAt=0;
static uint8_t contactSamples=0,upSamples=0,contactId=255;
static int candidateX=0,candidateY=0;
static uint32_t candidateAt=0;
static bool touchCancelled=false,touchQuarantine=false;
bool touchInputCancelled(){return touchCancelled;}
static bool cancelContact(){
 if(touchDown)touchCancelled=true;
 touchDown=false;contactSamples=upSamples=0;contactId=255;
 touchQuarantine=true;
 return false;
}
// Bad packets cannot start contacts or refresh the last good sample.
static bool touchUncertain(uint32_t now){
 contactSamples=0;
 if(touchDown && uint32_t(now-touchSampleAt)>=120)return cancelContact();
 return touchDown;
}
struct TouchMap { uint32_t magic; float a,b,c,d,e,f; };
static TouchMap mapping={0,1,0,0,0,1,0}, candidate;
static bool calibrating=false,calContact=false,calRelease=false;
static int calStep=0,rawTouchX=0,rawTouchY=0,calSamples=0;
static int64_t calSumX=0,calSumY=0;
static float calX[4],calY[4];
static uint32_t rawSampleSequence=0,calLastSequence=0;
static int calMinX=0,calMaxX=0,calMinY=0,calMaxY=0;
static const int targetX[]={24,215,24,215,120},targetY[]={32,32,287,287,160};
static bool validMap(const TouchMap &m){
 return m.magic==0x42544331 && isfinite(m.a)&&isfinite(m.b)&&isfinite(m.c)&&isfinite(m.d)&&isfinite(m.e)&&isfinite(m.f)
  && fabsf(m.a*m.e-m.b*m.d)>0.001f && fabsf(m.a)<8&&fabsf(m.b)<8&&fabsf(m.d)<8&&fabsf(m.e)<8&&fabsf(m.c)<4096&&fabsf(m.f)<4096;
}
bool touchCalibrationSaved(){return validMap(mapping);}
bool touchCalibrationActive(){return calibrating;}
static void calibrationTarget(){
 screen.fillScreen(0);screen.setFont(nullptr);screen.setTextSize(1);screen.setTextColor(0xffff);
 screen.setCursor(32,110);screen.print(bue::translate("Touch calibration "));screen.print(calStep+1);screen.print(bue::translate("/5"));
 screen.setCursor(16,135);screen.print(bue::translate("Hold the cross, then release"));
 screen.setCursor(16,155);screen.print(bue::translate("USB: touch-cal cancel"));
 int x=targetX[calStep],y=targetY[calStep];
 screen.drawCircle(x,y,10,0xffff);screen.drawLine(x-14,y,x+14,y,0x07e0);screen.drawLine(x,y-14,x,y+14,0x07e0);
}
void touchCalibrationStart(){
 if(screen.getRotation()!=0){Serial.println("Calibration requires portrait rotation 0");return;}
 calibrating=true;calStep=0;calContact=false;calRelease=true;calSamples=0;calSumX=calSumY=0;calLastSequence=rawSampleSequence;calibrationTarget();
}
void touchCalibrationCancel(){calibrating=false;calContact=false;Serial.println("Calibration cancelled; previous mapping retained");home();}
bool touchCalibrationInput(bool down){
 if(!calibrating)return false;
 if(calRelease){if(!down)calRelease=false;return true;}
 if(down){
  if(calLastSequence==rawSampleSequence)return true;
  calLastSequence=rawSampleSequence;
  if(!calContact){calMinX=calMaxX=rawTouchX;calMinY=calMaxY=rawTouchY;}
  calContact=true;
  calMinX=min(calMinX,rawTouchX);calMaxX=max(calMaxX,rawTouchX);
  calMinY=min(calMinY,rawTouchY);calMaxY=max(calMaxY,rawTouchY);
  if(calSamples<200){calSumX+=rawTouchX;calSumY+=rawTouchY;calSamples++;}return true;
 }
 if(!calContact)return true;
 calContact=false;
 if(calSamples<16||calMaxX-calMinX>12||calMaxY-calMinY>12){calSamples=0;calSumX=calSumY=0;Serial.println("Hold target steadily for longer, then release");return true;}
 float rx=float(calSumX)/calSamples,ry=float(calSumY)/calSamples;
 calSamples=0;calSumX=calSumY=0;
 if(calStep<4){calX[calStep]=rx;calY[calStep]=ry;calStep++;
  if(calStep==4){
   // Four-corner least-squares affine fit, with centered coordinates.
   float mx=0,my=0,tx=0,ty=0;
   for(int i=0;i<4;i++){mx+=calX[i]/4;my+=calY[i]/4;tx+=targetX[i]/4.0f;ty+=targetY[i]/4.0f;}
   float xx=0,xy=0,yy=0,xt=0,yt=0,xu=0,yu=0;
   for(int i=0;i<4;i++){float x=calX[i]-mx,y=calY[i]-my;
    xx+=x*x;xy+=x*y;yy+=y*y;xt+=x*(targetX[i]-tx);yt+=y*(targetX[i]-tx);xu+=x*(targetY[i]-ty);yu+=y*(targetY[i]-ty);}
   float det=xx*yy-xy*xy;
   if(fabsf(det)<4000000){Serial.println("Calibration failed: targets too close; retry");calStep=0;calibrationTarget();return true;}
   candidate={0x42544331,(xt*yy-yt*xy)/det,(yt*xx-xt*xy)/det,0,(xu*yy-yu*xy)/det,(yu*xx-xu*xy)/det,0};
   candidate.c=tx-candidate.a*mx-candidate.b*my;candidate.f=ty-candidate.d*mx-candidate.e*my;
   bool accurate=validMap(candidate);
   for(int i=0;i<4;i++)if(fabsf(candidate.a*calX[i]+candidate.b*calY[i]+candidate.c-targetX[i])>7||fabsf(candidate.d*calX[i]+candidate.e*calY[i]+candidate.f-targetY[i])>7)accurate=false;
   if(!accurate){Serial.println("Calibration corner residual too large; retry");calStep=0;}
  }
  calibrationTarget();return true;
 }
 float px=candidate.a*rx+candidate.b*ry+candidate.c,py=candidate.d*rx+candidate.e*ry+candidate.f;
 if(!validMap(candidate)||fabsf(px-120)>7||fabsf(py-160)>7){Serial.println("Calibration center validation failed; retry");calStep=0;calibrationTarget();return true;}
 Preferences p;bool ok=p.begin("buetouch",false);
 if(ok){ok=p.putBytes("map",&candidate,sizeof(candidate))==sizeof(candidate);p.end();}
 if(!ok){Serial.println("Calibration flash save failed; previous mapping retained");calStep=0;calibrationTarget();return true;}
 mapping=candidate;calibrating=false;Serial.println("Touch calibration saved in flash");home();return true;
}
static bool readTouchRegisters(uint8_t reg,uint8_t* data,uint8_t count){
 Wire.beginTransmission(TOUCH_ADDRESS); Wire.write(reg);
 if(Wire.endTransmission(true)!=0)return false;
 size_t received=Wire.requestFrom(TOUCH_ADDRESS,count,true);
 if(received!=count){while(Wire.available())Wire.read();return false;}
 for(uint8_t i=0;i<count;++i)data[i]=Wire.read();
 return true;
}
bool touchSensitivitySet(uint8_t value){
 if(value<32||value>240)return false;
 Wire.beginTransmission(TOUCH_ADDRESS);Wire.write(0x80);Wire.write(value);
 if(Wire.endTransmission(true)!=0)return false;
 uint8_t actual=0;if(!readTouchRegisters(0x80,&actual,1)||actual!=value)return false;
 threshold=value;Preferences p;if(!p.begin("buetouch",false))return false;
 bool ok=p.putUChar("threshold",value)==1;p.end();return ok;
}
// Release, never drive, the I2C high levels. Bound recovery to nine clocks.
static bool releaseTouchBus(){
 pinMode(TOUCH_SDA,INPUT_PULLUP);pinMode(TOUCH_SCL,INPUT_PULLUP);
 delayMicroseconds(10);
 if(!digitalRead(TOUCH_SCL))return false;
 if(!digitalRead(TOUCH_SDA)){
  for(uint8_t i=0;i<9 && !digitalRead(TOUCH_SDA);++i){
   digitalWrite(TOUCH_SCL,LOW);pinMode(TOUCH_SCL,OUTPUT_OPEN_DRAIN);
   delayMicroseconds(10);pinMode(TOUCH_SCL,INPUT_PULLUP);delayMicroseconds(10);
   if(!digitalRead(TOUCH_SCL))return false;
  }
  // STOP: release SDA while SCL is high.
  digitalWrite(TOUCH_SCL,LOW);pinMode(TOUCH_SCL,OUTPUT_OPEN_DRAIN);
  digitalWrite(TOUCH_SDA,LOW);pinMode(TOUCH_SDA,OUTPUT_OPEN_DRAIN);
  delayMicroseconds(10);pinMode(TOUCH_SCL,INPUT_PULLUP);delayMicroseconds(10);
  pinMode(TOUCH_SDA,INPUT_PULLUP);delayMicroseconds(10);
 }
 return digitalRead(TOUCH_SDA) && digitalRead(TOUCH_SCL);
}
static bool touchBegin(){
 Wire.end();
 bool idle=releaseTouchBus();
 bool started=false,ok=false;
 uint8_t probe=255;
 if(idle){
  started=Wire.begin(TOUCH_SDA,TOUCH_SCL,TOUCH_I2C_HZ);
  Wire.setTimeOut(20);
  if(started){Wire.beginTransmission(TOUCH_ADDRESS);probe=Wire.endTransmission(true);}
  // Validate an actual five-byte report, not merely an address ACK.
  uint8_t report[5];
  ok=started && probe==0 && readTouchRegisters(0x02,report,sizeof(report));
 }
 if(ok){
  Wire.beginTransmission(TOUCH_ADDRESS);Wire.write(0x80);Wire.write(threshold);
  bool wrote=Wire.endTransmission(true)==0;uint8_t actual=0;
  Serial.printf("Touch threshold %u: %s\n",threshold,wrote&&readTouchRegisters(0x80,&actual,1)&&actual==threshold?"verified":"FAILED; controller default retained");
 }
 settleUntil=millis()+1000;startupQuiet=true;quietSince=0;
 touchReady=ok;touchErrors=0;touchDown=false;contactSamples=upSamples=0;contactId=255;pollAt=0;touchRetryAt=millis()+3000;
 Serial.printf("Raw touch SDA=%d SCL=%d RST=%d at %lu Hz: %s\n",TOUCH_SDA,TOUCH_SCL,TOUCH_RST,
  (unsigned long)TOUCH_I2C_HZ,ok?"ready":"unavailable; retry in 3s");
 if(!ok){
  if(!idle)Serial.printf("Touch: bus held LOW (SDA=%d SCL=%d); check shorts, power and pull-ups\n",digitalRead(TOUCH_SDA),digitalRead(TOUCH_SCL));
  else if(!started)Serial.println("Touch: I2C peripheral initialization failed");
  else if(probe!=0)Serial.printf("Touch: 0x38 probe error=%u; check 3V3, GND, SDA4, SCL2 and RST1 wiring\n",probe);
  else Serial.println("Touch: 0x38 acknowledged but five-byte status read failed");
 }
 return ok;
}
static bool touchFailed(){
 // A single transient failure should not reset an otherwise working controller.
 if(++touchErrors>=3){touchReady=false;touchRetryAt=millis()+3000;
 Serial.println("Touch: three I2C failures; reset scheduled");}
 return false;
}
fs::FS& files(){return storage?static_cast<fs::FS&>(SD):static_cast<fs::FS&>(LittleFS);}
void storageCheck(){
 kernelPresent=false;
 if(!storage)return;
 File f=SD.open("/bueos_sys/kernel/kernel.bin");
 // Presence and image magic only: not authenticity or executable validation.
 kernelPresent=f && f.size()>24 && f.read()==0xe9;
 if(f)f.close();
 Serial.printf("SD image candidate: %s (not loaded)\n",kernelPresent?"found":"missing/invalid header");
}
void halBegin(){
 statusBegin();
 pinMode(LCD_CS,OUTPUT); digitalWrite(LCD_CS,HIGH);
 pinMode(SD_CS,OUTPUT); digitalWrite(SD_CS,HIGH);
 pinMode(TOUCH_RST,OUTPUT); digitalWrite(TOUCH_RST,LOW);
 delay(20); digitalWrite(TOUCH_RST,HIGH); delay(200);
 Preferences p;if(p.begin("buetouch",false)){if(!p.getBool("soft-v3",false)){p.putUChar("threshold",144);p.putBool("soft-v3",true);}threshold=p.getUChar("threshold",144);threshold=constrain(threshold,32,240);TouchMap saved={};
 if(p.getBytesLength("map")==sizeof(saved)&&p.getBytes("map",&saved,sizeof(saved))==sizeof(saved)&&validMap(saved)){mapping=saved;Serial.println("Loaded saved touch calibration");}p.end();}
 SPI.begin(12,13,11); touchBegin();
 screen.init(); screen.setRotation(0);
 screen.madctl();
  screen.fillScreen(0);
 screen.setTextColor(0x07ff);screen.setCursor(32,55);screen.setTextSize(4);screen.print(bue::translate("bueOS"));screen.setTextSize(1);
 screen.setTextColor(0xffff);screen.setCursor(24,104);screen.print(bue::translate("Starting your micro OS"));
 screen.drawRoundRect(12,260,216,10,4,0x528a);screen.fillRect(16,263,48,4,0x07e0);
 screen.setCursor(12,140);screen.print(bue::translate("1/4 Display ready (internal flash)"));
 screen.present();
 digitalWrite(LCD_CS,HIGH);
 storage=sdMountProbe();
 if(storage && SD.cardType()==CARD_NONE){SD.end();storage=false;}
 // Never auto-format: a mount failure must not destroy saved data.
 filesReady=storage||LittleFS.begin(false);
 Serial.printf("File storage: %s\n",storage?"SD":filesReady?"LittleFS":"unavailable; USB: format-lfs");
 Serial.printf("Display initialized (write-only; presence not detectable). SD: %s\n",storage?"OK":"absent/error");

 bool prepared=storagePrepareChecked();
 Serial.printf("Storage preparation: %s (no formatting)\n",prepared?"OK":"FAILED / unavailable");
 storageCheck();
 screen.fillRect(16,263,100,4,0x07e0);
 screen.setCursor(12,165);screen.print(bue::translate(storage?"2/4 SD storage mounted":"2/4 SD unavailable; internal only"));
}
bool touch(int &x,int &y){
 const uint32_t now=millis();
 touchCancelled=false;
 // Release events retain the last contact position for gesture consumers.
 x=touchX;y=touchY;
 if(!touchReady){
  // Retry reset is a timed state machine: never delay the UI loop.
  if(resetPhase==1){
   if(int32_t(now-resetDue)<0)return false;
   digitalWrite(TOUCH_RST,HIGH);resetPhase=2;resetDue=now+200;return false;
  }
  if(resetPhase==2){
   if(int32_t(now-resetDue)<0)return false;
   resetPhase=0;if(!touchBegin())return false;
  }else{
   if(int32_t(now-touchRetryAt)<0)return false;
   Wire.end();digitalWrite(TOUCH_RST,LOW);resetPhase=1;resetDue=now+20;return false;
  }
 }
 if(int32_t(now-pollAt)<0){
  x=touchX;y=touchY;
  if(touchDown && uint32_t(now-touchSampleAt)>=120)return cancelContact();
  return touchDown;
 }
 pollAt=now+10; // Sample short taps without changing the five-byte raw read sequence.
 uint8_t d[5];
 if(!readTouchRegisters(0x02,d,sizeof(d))){
  contactSamples=0;touchFailed();
  x=touchX;y=touchY;
  // Brief bus errors must not manufacture taps; stale touches do expire.
  if(!touchReady || uint32_t(now-touchSampleAt)>=120)return cancelContact();
  return touchDown;
 }
 touchErrors=0;
 uint8_t count=d[0]&15,event=d[1]>>6;
 if(startupQuiet){
  if(int32_t(now-settleUntil)<0||count!=0){quietSince=0;return false;}
  if(!quietSince)quietSince=now;
  if(now-quietSince<300)return false;
  startupQuiet=false;return false;
 }
 if(touchQuarantine){if(count==0){if(++upSamples>=2){touchQuarantine=false;upSamples=0;}}else upSamples=0;return false;}
 if(count>1||event==3)return cancelContact();
 // Require two explicit lift reports; a lost/invalid packet is not a tap.
 if(count==0||event==1){
  contactSamples=0;
  if(++upSamples>=2){touchDown=false;contactId=255;}
  return touchDown;
 }
 upSamples=0;
 uint8_t id=d[3]>>4;
 int rawX=((d[1]&15)<<8)|d[2],rawY=((d[3]&15)<<8)|d[4];
 if(rawX>TOUCH_X_MAX||rawY>TOUCH_Y_MAX)return touchUncertain(now);
 rawTouchX=rawX;rawTouchY=rawY;++rawSampleSequence;
 int px=TOUCH_SWAP_XY?rawY:rawX,py=TOUCH_SWAP_XY?rawX:rawY;
 // Bounds are calibration assumptions, not controller-validity limits.
 // Preserve valid raw contacts even when they land beyond an assumed edge.
 px=constrain(px,TOUCH_X_MIN,TOUCH_X_MAX);
 py=constrain(py,TOUCH_Y_MIN,TOUCH_Y_MAX);
 px=(px-TOUCH_X_MIN)*239/(TOUCH_X_MAX-TOUCH_X_MIN);
 py=(py-TOUCH_Y_MIN)*319/(TOUCH_Y_MAX-TOUCH_Y_MIN);
 // Normal portrait preserves raw axes; optional logical rotations follow.
 if(TOUCH_MIRROR_X)px=239-px;
 if(TOUCH_MIRROR_Y)py=319-py;
 if(mapping.magic&&!calibrating){px=int(lroundf(mapping.a*rawX+mapping.b*rawY+mapping.c));
 py=int(lroundf(mapping.d*rawX+mapping.e*rawY+mapping.f));
 if(px < -8 || px > 247 || py < -8 || py > 327)return touchUncertain(now);
 px=constrain(px,0,239);py=constrain(py,0,319);}
 switch(screen.getRotation()&3){
  case 1:x=319-py;y=px;break;
  case 2:x=239-px;y=319-py;break;
  case 3:x=py;y=239-px;break;
  default:x=px;y=py;break;
 }
 static uint32_t traceAt=0;
 if(touchDebug&&now-traceAt>=250){traceAt=now;
 Serial.printf("Touch raw=%d,%d mapped=%d,%d count=%u event=%u rot=%u\n",rawX,rawY,x,y,count,event,screen.getRotation());}
 if(touchDown){
  if(id!=contactId||abs(x-touchX)>65||abs(y-touchY)>65){x=touchX;y=touchY;return cancelContact();}
 }else{
  // Two consecutive nearby samples; tolerate frame rendering between polls.
  if(!contactSamples || id!=contactId || now-candidateAt>120 || abs(x-candidateX)>18 || abs(y-candidateY)>18){
   contactSamples=1;candidateX=x;candidateY=y;contactId=id;
  }else ++contactSamples;
  candidateAt=now;
  if(contactSamples<2){x=touchX;y=touchY;return false;}
 }
 touchSampleAt=now;touchX=x;touchY=y;
 touchDown=x>=0&&y>=0&&x<screen.width()&&y<screen.height();
 return touchDown;
}
}

#endif
