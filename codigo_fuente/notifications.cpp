#include "bue_locale.h"
#include "bue.h"
#include "sounds.h"
namespace bue {
static String notice;static bool held=false,drag=false,open=false;static int height=0,anchor=0,origin=0;
void notifyUpdate(const String& text){if(text.length()&&notice!=text)soundPlay(Sound::Notice);notice=text;}
static void paint(){screen.fillRect(0,0,240,height,0x2104);screen.setTextSize(1);screen.setTextColor(0xffff);if(height>24){screen.setCursor(8,8);screen.print(bue::translate("Notifications - swipe up"));}if(height>120){screen.fillRoundRect(8,38,224,80,12,0x52aa);screen.setCursor(18,52);screen.print(bue::translate(notice.length()?notice:"No updates"));screen.setCursor(18,82);screen.print(bue::translate("Tap bubble to install"));}if(height>8)screen.fillRoundRect(95,height-7,50,4,2,0xbdf7);}
void notificationCancelTouch(){held=true;drag=false;}
bool notificationInput(bool down,int x,int y){
 if(!uiOverlayAllowed()||rescueActive()){held=down;drag=false;open=false;height=0;return false;}
 bool tap=down&&!held;held=down;
 if(tap&&(open||y<20)){drag=true;anchor=y;origin=height;}
 if(drag&&down){int h=constrain(origin+y-anchor,0,320);if(h!=height){if(h<height){screen.fillRect(0,h,240,height-h,0x1082);}height=h;paint();}return true;}
 if(drag&&!down){drag=false;if(abs(height-origin)<12&&open&&y>=38&&y<118&&notice.length()){height=0;open=false;requestRepair(false);return true;}open=height>=100;height=open?320:0;if(open)paint();else home();return true;}
 return open;
}
}
