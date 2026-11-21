"""Standard-library GIF decoder: creates compact RGB565 update frames."""
import struct
from pathlib import Path
b=Path('/uploads/chat/android.gif').read_bytes();p=6
w,h,flags,bg,_=struct.unpack_from('<HHBBB',b,p);p+=7
def palette(n):
 global p
 a=[tuple(b[i:i+3]) for i in range(p,p+3*n,3)];p+=3*n;return a
globalpal=palette(2**((flags&7)+1)) if flags&128 else []
def blocks():
 global p
 out=b''
 while b[p]:
  n=b[p];p+=1;out+=b[p:p+n];p+=n
 p+=1;return out
canvas=[(0,0,0)]*(w*h);frames=[];transparent=None;disposal=0;delay=10
while p<len(b):
 tag=b[p];p+=1
 if tag==59:break
 if tag==33:
  typ=b[p];p+=1;data=blocks()
  if typ==249:disposal=(data[0]>>2)&7;delay=int.from_bytes(data[1:3],'little') or 10;transparent=data[3] if data[0]&1 else None
  continue
 if tag!=44:raise ValueError('GIF block')
 x,y,iw,ih,f=struct.unpack_from('<HHHHB',b,p);p+=9;pal=palette(2**((f&7)+1)) if f&128 else globalpal
 minimum=b[p];p+=1;data=blocks();clear=1<<minimum;end=clear+1;bits=minimum+1;table={i:bytes([i]) for i in range(clear)};nextcode=end+1;bit=0;prev=None;pixels=bytearray()
 while bit+bits<=len(data)*8:
  code=(int.from_bytes(data[bit//8:bit//8+3],'little')>>(bit%8))&((1<<bits)-1);bit+=bits
  if code==clear:table={i:bytes([i]) for i in range(clear)};bits=minimum+1;nextcode=end+1;prev=None;continue
  if code==end:break
  entry=table.get(code,prev+prev[:1] if prev and code==nextcode else None)
  if entry is None:raise ValueError('LZW')
  pixels.extend(entry)
  if prev is not None and nextcode<4096:
   table[nextcode]=prev+entry[:1];nextcode+=1
   if nextcode==(1<<bits) and bits<12:bits+=1
  prev=entry
 old=canvas[:];rows=list(range(ih))
 if f&64:rows=[r for start,step in [(0,8),(4,8),(2,4),(1,2)] for r in range(start,ih,step)]
 for row,yy in enumerate(rows):
  for xx in range(iw):
   v=pixels[row*iw+xx]
   if v!=transparent and x+xx<w and y+yy<h:canvas[(y+yy)*w+x+xx]=pal[v]
 # Preserve every source frame, downsample to fit the small OTA slot.
 small=[]
 for yy in range(80):
  for xx in range(56):
   r,g,bb=canvas[min(h-1,yy*h//80)*w+min(w-1,xx*w//56)];small.append((r>>3)<<11|(g>>2)<<5|(bb>>3))
 frames.append((delay*10,small))
 if disposal==2:
  for yy in range(y,min(y+ih,h)):
   for xx in range(x,min(x+iw,w)):canvas[yy*w+xx]=(0,0,0)
 elif disposal==3:canvas=old
out=['#pragma once','#include <Arduino.h>','static const uint16_t updateFrames[][4480] PROGMEM = {']
for _,a in frames:out.append('{'+','.join(hex(v) for v in a)+'},')
out+=['};','static const uint16_t updateDelays[] = {'+','.join(str(d) for d,_ in frames)+'};',f'static const unsigned updateFrameCount={len(frames)};']
Path('include/update_gif.h').write_text('\n'.join(out));print(len(frames),'embedded GIF frames')
