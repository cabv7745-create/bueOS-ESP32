#!/usr/bin/env python3
"""USB file sender: Python 3, Tkinter, pyserial. Files land in /files.
Enable Settings > Wallpaper / UI / USB files > USB file transfer first.
Close Schematik's serial monitor before connecting. Existing files are not replaced.
"""
import tkinter as tk
from tkinter import ttk, filedialog, messagebox
import threading, queue, base64, zlib, os, time
import serial
from serial.tools import list_ports
root=tk.Tk();root.title('bueOS USB files — ESP32-C3');root.geometry('540x280')
port=tk.StringVar();path=tk.StringVar();status=tk.StringVar(value='Enable USB file transfer in Settings first.')
link=None;events=queue.Queue();busy=False
ports=ttk.Combobox(root,textvariable=port);ports.pack(fill='x',padx=16,pady=8)
def refresh():
    ports['values']=[p.device for p in list_ports.comports()]
    if ports['values']:port.set(ports['values'][0])
def connect():
    global link
    try:
        if link:link.close()
        link=serial.Serial(port.get(),115200,timeout=0.2);status.set('Connected. Choose a file (maximum 4 MiB).')
    except Exception as e:messagebox.showerror('Connect',str(e))
def choose():path.set(filedialog.askopenfilename())
def send():
    global busy
    if busy:return
    if not link or not link.is_open:messagebox.showerror('Transfer','Connect first');return
    filename=path.get();busy=True
    def worker():
        try:
            size=os.path.getsize(filename)
            if not 0<size<=4*1024*1024:raise ValueError('File must be 1 byte to 4 MiB')
            def request(command,expected='UF OK'):
                link.write((command+'\n').encode('ascii'));deadline=time.monotonic()+8
                while time.monotonic()<deadline:
                    answer=link.readline().decode('utf8','replace').strip()
                    if answer==expected:return
                    if answer.startswith('UF ERR'):raise ValueError(answer)
                raise TimeoutError('No acknowledgement. Enable USB transfer in Settings.')
            link.reset_input_buffer();request('UF BEGIN '+os.path.basename(filename)+' '+str(size));crc=0;done=0
            with open(filename,'rb') as f:
                while True:
                    chunk=f.read(48)
                    if not chunk:break
                    request('UF DATA '+base64.b64encode(chunk).decode());crc=zlib.crc32(chunk,crc);done+=len(chunk);events.put(('progress',done*100/size))
            request('UF END %08x'%crc,'UF DONE');events.put(('status','Verified and saved in /files/'+os.path.basename(filename)))
        except Exception as e:events.put(('status','Failed: '+str(e)))
        finally:events.put(('done',None))
    threading.Thread(target=worker,daemon=True).start()
bar=ttk.Frame(root);bar.pack()
for text,fn in [('Refresh ports',refresh),('Connect to ESP32-C3',connect),('Select file',choose),('Transfer',send)]:ttk.Button(bar,text=text,command=fn).pack(side='left')
ttk.Label(root,textvariable=path,wraplength=500).pack(pady=15)
progress=ttk.Progressbar(root,maximum=100);progress.pack(fill='x',padx=16)
ttk.Label(root,textvariable=status,wraplength=500).pack(pady=16)
def poll():
    global busy
    while not events.empty():
        kind,value=events.get()
        if kind=='progress':progress['value']=value
        elif kind=='status':status.set(value)
        else:busy=False
    root.after(100,poll)
refresh();poll();root.mainloop()
