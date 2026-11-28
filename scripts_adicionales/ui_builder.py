#!/usr/bin/env python3
"""Data-only bueOS UI editor. Python 3 + Tkinter. Run: python3 ui_builder.py.
Icon packs are three 16x16 PPM images; selected separately, embedded in the binary.
"""
import tkinter as tk
from tkinter import filedialog, messagebox, colorchooser
import struct, zlib, json
from tkinter import ttk
root=tk.Tk(); root.title('bueOS UX Studio'); root.geometry('640x650'); root.minsize(520,580)
from honeycomb_theme import apply
apply(root)
values={'title':'bueOS','Flappy':'Flappy','Clock':'Clock','Settings':'Settings','bg':'#101010','accent':'#00ff00','panel':'#cecfce','wallpaper':'0','speed':'4'}
vars={k:tk.StringVar(value=v) for k,v in values.items()}; icons=[bytes(3872)]*4
frame=tk.Frame(root);frame.pack(fill='both',expand=True)
def clear():
    for w in frame.winfo_children():w.destroy()
def back(): menu()
def section(name,fields):
    clear();tk.Label(frame,text=name).pack()
    for k in fields:
        r=tk.Frame(frame);r.pack(fill='x');tk.Label(r,text=k,width=14).pack(side='left');tk.Entry(r,textvariable=vars[k]).pack(side='left')
        if k in ('bg','accent','panel'):ttk.Button(r,text='Color',command=lambda k=k:pick(k)).pack(side='left')
    ttk.Button(frame,text='< Back',command=back).pack()
def pick(k):
    c=colorchooser.askcolor(vars[k].get())[1]
    if c:vars[k].set(c)
def rgb565(s):
    n=int(s.lstrip('#'),16);return ((n>>19)<<11)|(((n>>10)&63)<<5)|((n>>3)&31)
def icon(i):
    p=filedialog.askopenfilename(filetypes=[('Images (PNG, PPM, GIF)','*.png *.ppm *.gif')])
    if not p:return
    try:
        im=tk.PhotoImage(file=p)
        if (im.width(),im.height()) not in ((16,16),(44,44)):raise ValueError('Choose a 16×16 or 44×44 image')
        pixels=[]
        for y in range(44):
            for x in range(44):
                # Area averaging preserves detail without nearest-neighbour enlargement.
                samples=[im.get(a,b) for b in range(y*im.height()//44,max(y*im.height()//44+1,(y+1)*im.height()//44)) for a in range(x*im.width()//44,max(x*im.width()//44+1,(x+1)*im.width()//44))]
                r,g,b=[sum(v[k] for v in samples)//len(samples) for k in range(3)];pixels.append(((r>>3)<<11)|((g>>2)<<5)|(b>>3))
        icons[i]=struct.pack('<1936H',*pixels);messagebox.showinfo('Icon','Icon embedded')
    except Exception as e:messagebox.showerror('Icon',str(e))
def iconmenu():
    clear()
    for i,n in enumerate(('Flappy','Clock','Settings','Generic app')):ttk.Button(frame,text='Choose '+n+' icon',command=lambda i=i:icon(i)).pack()
    ttk.Button(frame,text='< Back',command=back).pack()
def make():
    try:
        def fixed(k,n):
            b=vars[k].get().encode('ascii')
            if len(b)>n or any(c<32 or c>126 for c in b):raise ValueError(k+': use printable ASCII, maximum '+str(n))
            return b.ljust(n,b'\0')
        payload=fixed('title',24)+b''.join(fixed(k,12) for k in ('Flappy','Clock','Settings'))+b''.join(icons)
        wall=int(vars['wallpaper'].get());speed=int(vars['speed'].get())
        if wall not in range(3) or not 1<=speed<=20:raise ValueError('Wallpaper 0=static, 1=bubbles, 2=lines; speed 1–20')
        custom=all(any(i) for i in icons)
        header=struct.pack('<8sIIHHHBBB3x',b'BUEOSUX3',len(payload),zlib.crc32(payload),*(rgb565(vars[k].get()) for k in ('bg','accent','panel')),wall,speed,int(custom))
        path=filedialog.asksaveasfilename(defaultextension='.bueosux',initialfile='theme.bueosux')
        if path:
            with open(path,'wb') as f:f.write(header+payload)
            messagebox.showinfo('Made your UI','Copy as /theme.bueosux on SD, or upload using Settings > Wallpaper / Change UI. Installation restarts the board.')
    except Exception as e:messagebox.showerror('Export',str(e))
def export_azapa():
    from ux_pack import azapa
    from pathlib import Path
    path=filedialog.asksaveasfilename(defaultextension='.bueosux',initialfile='Azapa-Gingerbread.bueosux')
    if path:
        try: Path(path).write_bytes(azapa())
        except OSError as e: messagebox.showerror('Export Azapa',str(e))

def reset_colors():
    for k,v in {'bg':'#101010','accent':'#00ff00','panel':'#cecfce','wallpaper':'0','speed':'4'}.items():vars[k].set(v)
    menu()
def menu():
    clear()
    for text,cmd in [('Labels',lambda:section('Labels',['title','Flappy','Clock','Settings'])),('Colors',lambda:section('Colors',['bg','accent','panel'])),('Animated wallpaper',lambda:section('Wallpaper',['wallpaper','speed'])),('Icon pack',iconmenu),('Preview',preview),('Reset firmware colors',reset_colors),('Make my UI',make)]:ttk.Button(frame,text=text,width=28,command=cmd).pack(pady=4)
def save_project():
    path=filedialog.asksaveasfilename(defaultextension='.json')
    if not path:return
    try:
        with open(path,'w') as f:json.dump({'values':{k:v.get() for k,v in vars.items()},'icons':[i.hex() for i in icons]},f)
    except Exception as e:messagebox.showerror('Save project',str(e))
def open_project():
    path=filedialog.askopenfilename(filetypes=[('UI project','*.json')])
    if not path:return
    try:
        with open(path) as f:data=json.load(f)
        newicons=[bytes.fromhex(i) for i in data['icons']]
        if len(newicons) not in (3,4) or any(len(i)!=3872 for i in newicons):raise ValueError('Invalid icons')
        newvalues=data['values']
        if set(newvalues)!=set(vars) or any(not isinstance(v,str) for v in newvalues.values()):raise ValueError('Invalid fields')
        for k,v in newvalues.items():vars[k].set(v)
        icons[:]=newicons+[bytes(3872)]*(4-len(newicons));menu()
    except Exception as e:messagebox.showerror('Open project',str(e))
def preview():
    clear()
    try:
        c=tk.Canvas(frame,width=240,height=320,bg=vars['bg'].get());c.pack()
        c.create_rectangle(8,30,232,66,fill=vars['panel'].get())
        c.create_text(20,48,anchor='w',text=vars['title'].get())
        for i,k in enumerate(('Flappy','Clock','Settings','Generic app')):
            x=8+i*58;c.create_rectangle(x,178,x+44,222,fill=vars['accent'].get())
            if any(icons[i]):
                image=tk.PhotoImage(width=44,height=44)
                data=struct.unpack('<1936H',icons[i])
                for yy in range(44):
                    image.put('{'+' '.join('#%02x%02x%02x'%(((v>>11)&31)*255//31,((v>>5)&63)*255//63,(v&31)*255//31) for v in data[yy*44:(yy+1)*44])+'}',to=(0,yy))
                if not hasattr(c,'icons'):c.icons=[]
                c.icons.append(image);c.create_image(x,178,image=image,anchor='nw')
            c.create_text(x+22,240,text=vars[k].get(),fill='white')
        c.create_text(120,300,text='Approximate layout preview',fill='white')
    except Exception as e:messagebox.showerror('Preview',str(e))
    ttk.Button(frame,text='< Back',command=back).pack()
m=tk.Menu(root);root.config(menu=m);f=tk.Menu(m,tearoff=False);m.add_cascade(label='Menu',menu=f);f.add_command(label='Save editable project',command=save_project);f.add_command(label='Open editable project',command=open_project);f.add_command(label='Preview',command=preview);f.add_command(label='Home / Back',command=menu);f.add_command(label='Make my UI',command=make);f.add_command(label='Export Azapa Gingerbread preset',command=export_azapa);f.add_separator();f.add_command(label='Quit',command=root.destroy)
menu();root.mainloop()
