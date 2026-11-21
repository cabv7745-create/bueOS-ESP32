#include "bue_locale.h"
#include "build_role.h"
#if !BUE_RECOVERY_BUILD
#include "bue.h"
#include <math.h>
namespace bue {
static bool active=false;static int mode=0,objects=64;static uint32_t due=0,frames=0,epoch=0;static float angle=0;
static const char* maze[]={"11111111","10000001","10111001","10001001","10100001","10111001","10000001","11111111"};
static uint16_t tex(int u,int v){return ((u/4+v/4)&1)?0xfca0:0x326a;}
static void textAt(int y,const String&s){screen.setTextColor(0xffff);screen.setTextSize(1);screen.setCursor(5,y);screen.print(s);}
bool graphicsActive(){return active;}
void graphicsOpen(){active=true;mode=0;objects=64;due=0;frames=0;epoch=millis();}
bool graphicsInput(bool tap,int x,int y){if(!active)return false;if(tap&&y>=295){if(x>=180){active=false;home();return true;}if(x<80){mode=(mode+1)%3;frames=0;epoch=millis();}else objects=objects>=1024?64:objects*2;due=0;}
 if(millis()<due)return true;due=millis()+33;uint32_t begin=micros();screen.fillScreen(0x1082);
 if(mode==0){ // Rotating, perspective-projected textured cube; back-face culling.
 float px[8],py[8],pz[8];for(int i=0;i<8;i++){float x=(i&1)?1:-1,y=(i&2)?1:-1,z=(i&4)?1:-1;float a=x*cosf(angle)-z*sinf(angle),b=x*sinf(angle)+z*cosf(angle);float c=y*cosf(.45f)-b*sinf(.45f);pz[i]=4+y*sinf(.45f)+b*cosf(.45f);px[i]=120+100*a/pz[i];py[i]=150+100*c/pz[i];}
 const int faces[6][4]={{0,2,3,1},{4,5,7,6},{0,1,5,4},{2,6,7,3},{0,4,6,2},{1,3,7,5}};
 for(auto &f:faces){int a=f[0],b=f[1],c=f[2];if((px[b]-px[a])*(py[c]-py[a])-(py[b]-py[a])*(px[c]-px[a])<=0)continue;
 // Subdivide faces into texture cells; perspective projection of each cell.
 for(int v=0;v<16;v++)for(int u=0;u<16;u++){int xx[4],yy[4];for(int k=0;k<4;k++){float s=(u+((k==1||k==2)?1:0))/16.f,t=(v+(k>=2?1:0))/16.f;float w[4]={(1-s)*(1-t),s*(1-t),s*t,(1-s)*t};float X=0,Y=0,Z=0;for(int j=0;j<4;j++){int n=f[j];X+=w[j]*(px[n]-120)*pz[n]/100;Y+=w[j]*(py[n]-150)*pz[n]/100;Z+=w[j]*pz[n];}xx[k]=120+100*X/Z;yy[k]=150+100*Y/Z;}uint16_t color=tex(u,v);screen.fillTriangle(xx[0],yy[0],xx[1],yy[1],xx[2],yy[2],color);screen.fillTriangle(xx[0],yy[0],xx[2],yy[2],xx[3],yy[3],color);}}
 }else if(mode==1){screen.fillRect(0,35,240,115,0x328a);screen.fillRect(0,150,240,125,0x4208);for(int x=0;x<240;x+=2){float a=angle+(x-120)*.004f,dx=cosf(a),dy=sinf(a),d=.03f,xx=1.5f,yy=1.5f;for(int step=0;step<400;step++){xx=1.5f+dx*d;yy=1.5f+dy*d;if(xx<0||yy<0||xx>=8||yy>=8||maze[int(yy)][int(xx)]=='1')break;d+=.025f;}float depth=max(.05f,d*cosf((x-120)*.004f));int h=min(230,int(100/depth)),top=150-h/2;int u=int((fabsf(dx)>fabsf(dy)?yy:xx)*32)&31;for(int y=0;y<h;y+=2)screen.fillRect(x,top+y,2,2,tex(u,y*32/max(1,h)));}}
 else { // Object overflow means bounded render saturation, NOT corrupting memory.
 for(int i=0;i<objects;i++){int x=(i*37+int(angle*35))%240,y=40+(i*53+int(angle*17))%230;screen.fillCircle(x,y,2+i%6,tex(i,int(angle*10)));if((i&31)==0)yield();}textAt(60,"Objects: "+String(objects)+" / 1024 cap");textAt(74,objects==1024?"Overflow guarded: cap reached":"Tap Load to double objects");}
 angle+=.025f;frames++;uint32_t elapsed=millis()-epoch;screen.fillRect(0,0,240,35,0);textAt(5,mode==0?"Textured 3D cube":mode==1?"Textured maze raycasting":"Object saturation / overflow guard");textAt(19,"FPS "+String(elapsed?frames*1000.f/elapsed:0,1)+" CPU "+String((micros()-begin)/1000.f,1)+"ms");screen.fillRect(0,275,240,45,0);textAt(279,"Heap "+String(ESP.getFreeHeap())+" PSRAM "+String(ESP.getFreePsram()));textAt(299,"Mode       Load        Home");yield();return true;}
}
#endif
