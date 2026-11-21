#!/usr/bin/env python3
"""bueOS S3 USB updater. Requires Python Tkinter and pyserial.
Close the serial monitor first. microSD is optional; existing files are preserved.
Only application firmware.bin, never a merged USB flash image.
"""
import tkinter as tk
from tkinter import ttk, filedialog
import threading, queue, time, base64, hashlib
import serial
from serial.tools import list_ports
root=tk.Tk();root.title('bueOS USB firmware update — ESP32-S3');root.geometry('650x340')
port=tk.StringVar();path=tk.StringVar();status=tk.StringVar(value='SD optional. Close the serial monitor. Choose application firmware.bin.')
events=queue.Queue();busy=False
ports=ttk.Combobox(root,textvariable=port);ports.pack(fill='x',padx=16,pady=12)
def refresh():
 ports['values']=[p.device for p in list_ports.comports()]
 if ports['values']:port.set(ports['values'][0])
def choose():path.set(filedialog.askopenfilename(filetypes=[('Application firmware','*.bin')]))
def send():
 global busy
 if busy:return
 selected=path.get();device=port.get();busy=True
 def worker():
  link=None
  try:
   data=open(selected,'rb').read()
   if not data or data[0]!=0xe9:raise ValueError('Not an ESP32 application image')
   link=serial.Serial(device,115200,timeout=.2);time.sleep(1);link.reset_input_buffer()
   def request(cmd,expected='BU OK',timeout=180):
    link.write((cmd+'\n').encode());deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
     line=link.readline().decode('utf8','replace').strip()
     if line.startswith('BU STEP'):events.put(('status',line[8:]))
     if line.startswith('BU ERR'):raise RuntimeError(line)
     if line.startswith(expected):return
    raise TimeoutError('No reply. Deploy this USB-enabled firmware first, check the USB port.')
   events.put(('status','Starting direct firmware update (SD optional)…'))
   request(f'BU BEGIN {len(data)} {hashlib.sha256(data).hexdigest()}')
   for offset in range(0,len(data),96):
    chunk=data[offset:offset+96];request('BU DATA '+base64.b64encode(chunk).decode(),timeout=35)
    events.put(('progress',100*(offset+len(chunk))/len(data)))
    if offset%3072==0:events.put(('status',f'Receiving {offset+len(chunk)} / {len(data)} bytes'))
   events.put(('status','Verifying firmware; SD and internal files remain unchanged…'))
   request('BU END','BU DONE');events.put(('status','Verified; files preserved. Restart requested; check the device.'))
  except Exception as e:
   events.put(('status','Failed: '+str(e)))
   if link:
    try:link.write(b'BU ABORT\n')
    except Exception:pass
  finally:
   if link:link.close()
   events.put(('done',None))
 threading.Thread(target=worker,daemon=True).start()
bar=ttk.Frame(root);bar.pack()
for text,fn in [('Refresh ports',refresh),('Choose firmware.bin',choose),('Update over USB',send)]:ttk.Button(bar,text=text,command=fn).pack(side='left')
ttk.Label(root,textvariable=path,wraplength=610).pack(pady=15)
progress=ttk.Progressbar(root,maximum=100);progress.pack(fill='x',padx=16)
ttk.Label(root,textvariable=status,wraplength=610).pack(pady=16)
ttk.Label(root,text='Keep USB power connected. No SD required; existing files are not formatted.\nUSB updates cannot change partitions or repair an unbootable application.',wraplength=610).pack()
def poll():
 global busy
 while not events.empty():
  kind,value=events.get()
  if kind=='progress':progress['value']=value
  elif kind=='status':status.set(value)
  else:busy=False
 root.after(100,poll)
refresh();poll();root.mainloop()
