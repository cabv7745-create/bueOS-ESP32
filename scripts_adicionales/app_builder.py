#!/usr/bin/env python3
"""bueOS block app builder. Python 3.10 + Tkinter; no third-party packages.
Launch: python3 app_builder.py. Copy exported .bue in to SD /apps, then install
from Settings > Developer > Repair / Apps / SD tools > Install apps from SD.
Packages are interpreted data, NOT arbitrary Python or native machine code.
"""
from app_format import validate
import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
root = tk.Tk(); root.title('bueOS block app builder');root.geometry('860x680');root.minsize(700,580)
from honeycomb_theme import apply
apply(root)
blocks = []
listing = tk.Listbox(root, width=65, height=18); listing.pack(fill='both', expand=True)

def add(kind):
    defaults = {'TEXT': '12 50 Hello bueOS', 'MOVE': '80 120', 'WAIT': '1000',
                'SAVE': 'A note', 'COLOR':'65535', 'CLEAR':'0', 'RECT':'10 40 80 30 2016', 'CIRCLE':'100 100 20 65504', 'INPUT':'8 80', 'PRINT_INPUT':'', 'LINE':'10 40 200 200 65535', 'WIFI': 'STATUS', 'WAIT_TOUCH': '', 'END':'', 'YIELD':'', 'WEB':'http://example.com/', 'GAME':'', 'CLOCK':'', 'RANDOM':''}
    value = defaults[kind]  # Joined blocks get safe parameters automatically.
    if value is None: return
    try:
        if '\n' in value or '\r' in value: raise ValueError('One line per block')
        if kind in ('TEXT', 'MOVE'):
            parts = value.split(maxsplit=2)
            x, y = map(int, parts[:2])
            if not (0 <= x < 240 and 30 <= y <= 244): raise ValueError('Position must be within the app area')
            if kind == 'TEXT' and (len(parts) < 3 or len(parts[2]) > 40): raise ValueError('Text: 1–40 characters')
        if kind == 'WAIT' and not 0 <= int(value) <= 10000: raise ValueError('Wait: 0–10000 ms')
        if kind == 'WIFI' and value not in ('STATUS', 'CONNECT', 'DISCONNECT'): raise ValueError('Use STATUS, CONNECT or DISCONNECT')
        if not value.isascii() or len(value) > 90: raise ValueError('Use up to 90 ASCII characters')
        block = (kind + ' ' + value).strip()
        blocks.append(block); listing.insert(tk.END, block)
    except (ValueError, IndexError) as e: messagebox.showerror('Invalid block', str(e))

def remove():
    selected = listing.curselection()
    if selected:
        i = selected[0]; del blocks[i]; listing.delete(i)

def move(delta):
    selected = listing.curselection()
    if not selected: return
    i = selected[0]; j = i + delta
    if not 0 <= j < len(blocks): return
    blocks[i], blocks[j] = blocks[j], blocks[i]
    listing.delete(0, tk.END)
    for block in blocks: listing.insert(tk.END, block)
    listing.selection_set(j)

def save():
    try:
        data = validate(('BUE1\n' + '\n'.join(blocks) + '\n').encode('ascii'))
    except (ValueError, UnicodeError) as e:
        messagebox.showerror('Cannot export',str(e));return
    if len(data) > 8192: messagebox.showerror('Too large', 'Maximum package size: 8192 bytes'); return
    path = filedialog.asksaveasfilename(defaultextension='.bue', filetypes=[('bueOS app', '*.bue')])
    if path:
        with open(path, 'wb') as f: f.write(data)
def open_app():
    path = filedialog.askopenfilename(filetypes=[('bueOS app', '*.bue')])
    if not path: return
    try:
        with open(path, 'rb') as f: data = f.read(8193)
        if len(data)>8192 or not data.startswith(b'BUE1\n'): raise ValueError('Invalid or oversized app')
        validate(data)
        lines = data.decode('ascii').splitlines()[1:]
        if any(len(line)>126 for line in lines): raise ValueError('A block is too long')
        blocks[:] = lines; listing.delete(0, tk.END)
        for line in blocks: listing.insert(tk.END, line)
    except Exception as e: messagebox.showerror('Open app', str(e))
def edit_block():
    sel=listing.curselection()
    if not sel: return
    i=sel[0]; value=simpledialog.askstring('Edit block','Instruction:',initialvalue=blocks[i])
    if value is None: return
    if not value.isascii() or len(value)>126 or '\n' in value or '\r' in value:
        messagebox.showerror('Invalid','Use one ASCII line, maximum 126 characters'); return
    blocks[i]=value;listing.delete(i);listing.insert(i,value)
menu=tk.Menu(root);root.config(menu=menu)
menu.add_command(label='Open app',command=open_app)
menu.add_command(label='Edit selected block',command=edit_block)
menu.add_command(label='Export app',command=save)
def check_app():
    try:
        data=validate(('BUE1\n'+'\n'.join(blocks)+'\n').encode('ascii'))
        permissions=sorted({line.split()[0] for line in blocks if line.startswith(('SAVE ','WIFI ','MOVE '))})
        messagebox.showinfo('Validation',f'{len(data)} bytes; {len(blocks)} blocks.\nPermissions: '+(', '.join(permissions) or 'none'))
    except (ValueError,UnicodeError) as exc: messagebox.showerror('Validation',str(exc))
menu.add_command(label='Validate / permissions',command=check_app)
menu.add_command(label='Add END',command=lambda:(blocks.append('END'),listing.insert(tk.END,'END')))

listing.bind('<Double-1>',lambda event:edit_block())
bar = tk.Frame(root); bar.pack()
for k in ('TEXT', 'MOVE', 'WAIT', 'WAIT_TOUCH', 'SAVE', 'WIFI', 'COLOR', 'CLEAR', 'RECT', 'CIRCLE', 'INPUT', 'PRINT_INPUT', 'LINE', 'WEB', 'GAME', 'CLOCK', 'RANDOM', 'END', 'YIELD'):
    ttk.Button(bar, text=k, command=lambda k=k: add(k)).grid(row=list(('TEXT', 'MOVE', 'WAIT', 'WAIT_TOUCH', 'SAVE', 'WIFI', 'COLOR', 'CLEAR', 'RECT', 'CIRCLE', 'INPUT', 'PRINT_INPUT', 'LINE', 'WEB', 'GAME', 'CLOCK', 'RANDOM', 'END', 'YIELD')).index(k)//5,column=list(('TEXT', 'MOVE', 'WAIT', 'WAIT_TOUCH', 'SAVE', 'WIFI', 'COLOR', 'CLEAR', 'RECT', 'CIRCLE', 'INPUT', 'PRINT_INPUT', 'LINE', 'WEB', 'GAME', 'CLOCK', 'RANDOM', 'END', 'YIELD')).index(k)%5,padx=4,pady=4)
controls = tk.Frame(root); controls.pack()
for text, cmd in [('Remove', remove), ('Up', lambda: move(-1)), ('Down', lambda: move(1)), ('Export app', save)]:
    ttk.Button(controls, text=text, command=cmd).pack(side='left')
tk.Label(root, text='MOVE draws a green object. SAVE appends a note. WIFI requires permission.\nCONNECT uses Wi-Fi credentials provisioned over USB.').pack()
def template(lines):
    blocks[:]=lines; listing.delete(0,tk.END)
    for line in blocks: listing.insert(tk.END,line)
presets=tk.Frame(root);presets.pack()
for name,lines in [('Emulator',['EMULATOR','END']),('PC Luanti',['PCGAME LUANTI','END']),('Browser',['WEB http://example.com/','END']),('Flappy game',['GAME','END']),('Notepad',['TEXT 8 40 Tap the input field','INPUT 8 80','WAIT_TOUCH','WAIT 5000','PRINT_INPUT','END']),('Dice',['TEXT 8 50 Your dice roll:','RANDOM','END']),('Status',['WIFI STATUS','CLOCK','END'])]:
    ttk.Button(presets,text=name,command=lambda lines=lines:template(lines)).pack(side='left')
tk.Label(root,text='Blocks connect in list order. Safe values are filled in automatically.\nDouble-click only if you want to customize. Browser: HTTP text pages, no JavaScript.').pack()
root.mainloop()
