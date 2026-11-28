#!/usr/bin/env python3
"""bueOS trusted-LAN HTTP server. Python 3.10+, no certificates required.
Usage: artifact_server.py main.bin --version 0.4.0 [--boot-app0 boot_app0.bin] [--flash-image merged.bin]
Source export: artifact_server.py export main --out exports
"""
import argparse, hashlib, http.server, pathlib, threading, socket, sys, hmac
if len(sys.argv)>1 and sys.argv[1]=="export":
    sys.argv.pop(1)
    import argparse, pathlib, shutil
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('role',choices=['main','recovery'])
    p.add_argument('--out',type=pathlib.Path,default=pathlib.Path('exports'))
    a=p.parse_args()
    root=pathlib.Path(__file__).resolve().parents[2]
    folder=a.out/('bueOS_'+a.role);folder.mkdir(parents=True,exist_ok=True)
    for old in folder.iterdir():
        if old.is_file(): old.unlink()
    for f in (root/'src').glob('*.cpp'):
        if a.role=='recovery' and f.name!='diagnostic.cpp': continue
        shutil.copyfile(f,folder/((folder.name+'.ino') if (f.name=='main.cpp' or a.role=='recovery') else f.name))
    for f in (root/'include').glob('*.h'):
        if a.role=='recovery' and f.name not in ('build_role.h','display.h'): continue
        shutil.copyfile(f,folder/f.name)
    f=folder/'build_role.h';f.write_text(__import__('re').sub(r'BUE_RECOVERY_BUILD [01]', 'BUE_RECOVERY_BUILD '+str(int(a.role=='recovery')), f.read_text()))
    print(folder)
    sys.exit(0)
import json, re, subprocess, atexit
from app_format import validate, NAME
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('image', type=pathlib.Path, nargs='?', help='Optional OTA application binary')
p.add_argument('--apps-dir',type=pathlib.Path,default=pathlib.Path('apps'))
p.add_argument('--test-http',action='store_true',help='Compatibility flag; HTTP is now the default')
p.add_argument('--ip', help='LAN IP printed for the device URL')
p.add_argument('--flash-image', type=pathlib.Path, help='Optional merged image, delivery only; never used for OTA')
p.add_argument('--boot-app0', type=pathlib.Path, help='Optional boot_app0.bin for USB flashing only; never installed through OTA')
p.add_argument('--app', type=pathlib.Path, help='BUE1 app delivered to file manager over HTTP')
p.add_argument('--logo', type=pathlib.Path, help='Optional five-byte 5x5 logo matrix')
p.add_argument('--version', default='0.5.0')
p.add_argument('--bind', default='0.0.0.0')
p.add_argument('--port', type=int, default=8443)
p.add_argument('--test-pairing',action='store_true',help='UNSAFE LAN testing only: expose token at /test/token; never expose through a tunnel')
p.add_argument('--compat-gui',action='store_true',help='Lightweight animated Tkinter tiled GUI')
p.add_argument('--remote',action='store_true',help='Start private-LAN desktop/game helper on port 8081')
p.add_argument('--gui', action='store_true', help='Open Flet tiled configuration and server controls')
p.add_argument('--legacy-gui', action='store_true', help='Keep original Tkinter controls available')
p.add_argument('--token', help='Override shared firmware token')
a = p.parse_args()
if a.token is None: a.token=pathlib.Path(__file__).with_name('artifact_token.txt').read_text().strip()
if not re.fullmatch(r'[A-Za-z0-9_-]{32,128}',a.token): p.error('Token must be 32..128 URL-safe characters')
lock = threading.Lock()
latest = b''
class Handler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        global latest
        self.connection.settimeout(10)
        if self.path == '/test/token' and a.test_pairing:
            body=json.dumps({'token':a.token,'authorization':'Bearer '+a.token}).encode()
            self.send_response(200);self.send_header('Content-Type','application/json')
            self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(body)))
            self.end_headers();self.wfile.write(body);return
        if not hmac.compare_digest(self.headers.get('Authorization','').encode(), ('Bearer '+a.token).encode()):
            self.send_response(401)
            self.send_header('WWW-Authenticate','Bearer')
            self.send_header('Content-Length','0')
            self.end_headers()
            return
        if self.path == '/handshake':
            body=json.dumps({'protocol':'bue-artifact-1','status':'ready',
                'token':a.token,'authorization':'Bearer '+a.token,
                'endpoints':{'catalog':'/catalog','apps':'/apps/NAME.bue',
                             'manifest':'/manifest','firmware':'/firmware.bin'},
                'transfer':'GET','firmware_requires_manifest':True}).encode()
        elif self.path == '/catalog':
            a.apps_dir.mkdir(parents=True,exist_ok=True)
            names=[]
            for f in sorted(a.apps_dir.glob('*.bue')):
                if len(names)>=32: break
                try:
                    if NAME.fullmatch(f.name) and not f.is_symlink(): validate(f.read_bytes());names.append(f.name)
                except (OSError,ValueError,UnicodeError): pass
            body=('\n'.join(names)+'\n').encode() if names else b''
        elif self.path.startswith('/apps/'):
            name=self.path[6:]
            if not NAME.fullmatch(name) or '..' in name: self.send_error(400);return
            f=a.apps_dir/name
            try:
                if f.is_symlink(): raise ValueError('Symlink forbidden')
                body=validate(f.read_bytes())
            except (OSError,ValueError,UnicodeError): self.send_error(404);return
        elif self.path == '/manifest':
            if not a.image: self.send_error(503,'No firmware configured');return
            try:
                stat = a.image.stat()
                image = a.image.read_bytes()
                if not image:
                    raise ValueError('Firmware file is empty; OTA validation occurs on device')
                if a.image.stat().st_mtime_ns != stat.st_mtime_ns:
                    raise ValueError('Build is changing; retry shortly')
                with lock: latest = image  # Immutable snapshot, replaced on next manifest.
                body = f'{hashlib.sha256(image).hexdigest()}\n{len(image)}\n{a.version}\n'.encode()
            except (OSError, ValueError) as e:
                self.send_error(503, str(e)); return
        elif self.path == '/boot_app0.bin':
            if not a.boot_app0: self.send_error(404, 'No boot_app0.bin configured'); return
            try:
                body = a.boot_app0.read_bytes()
                if len(body) != 8192:
                    raise ValueError('Expected an 8192-byte Arduino boot_app0.bin; use the file from the matching build')
            except (OSError, ValueError) as e:
                self.send_error(503, str(e)); return
        elif self.path == '/usb-files.json':
            # Informational only: offsets must come from the matching build.
            body = json.dumps({
                'purpose': 'USB flashing only; not an OTA installation manifest',
                'firmware': '/firmware.bin' if a.image else None,
                'boot_app0': '/boot_app0.bin' if a.boot_app0 else None,
                'merged_image': '/flash-image.bin' if a.flash_image else None,
                'instructions': 'Fetch /manifest before /firmware.bin. Use matching bootloader, partition table and FLASH-OFFSETS.txt from your build. Do not concatenate these files or write boot_app0 through OTA.'
            }).encode()
        elif self.path == '/app.bue' and a.app:
            try:
                body = a.app.read_bytes()
                if not 5 <= len(body) <= 8192 or not body.startswith(b'BUE1\n'):
                    raise ValueError('Expected BUE1 app, maximum 8192 bytes')
            except (OSError, ValueError) as e:
                self.send_error(503, str(e)); return
        elif self.path == '/boot.logo':
            body = a.logo.read_bytes() if a.logo else bytes([0x19,0x15,0x19,0x15,0x19])
            if len(body) != 5: self.send_error(503, 'Logo must be five bytes'); return
        elif self.path == '/flash-image.bin' and (a.flash_image or a.image):
            try: body = (a.flash_image or a.image).read_bytes()
            except OSError as e: self.send_error(503, str(e)); return
        elif self.path == '/firmware.bin':
            with lock: body = latest
            if not body: self.send_error(409, 'Fetch manifest first'); return
        else:
            self.send_error(404); return
        self.send_response(200)
        self.send_header('Content-Length', str(len(body)))
        self.send_header('Cache-Control', 'no-store')
        self.send_header('Content-Type', 'application/json' if self.path == '/handshake' else 'application/octet-stream')
        self.end_headers()
        try:
            for i in range(0, len(body), 2048): self.wfile.write(body[i:i+2048])
        except (BrokenPipeError, ConnectionResetError): pass
def local_ip():
    sock=socket.socket(socket.AF_INET,socket.SOCK_DGRAM)
    try:
        sock.connect(('192.0.2.1',80)); return sock.getsockname()[0]
    except OSError: return '127.0.0.1'
    finally: sock.close()
remote_process=None
def start_remote():
    global remote_process
    if remote_process is None or remote_process.poll() is not None:
        remote_process=subprocess.Popen([sys.executable,str(pathlib.Path(__file__).with_name('remote_viewer_server.py')),'--bind',a.bind])
def stop_remote():
    global remote_process
    if remote_process is not None:
        remote_process.terminate()
        try: remote_process.wait(timeout=4)
        except subprocess.TimeoutExpired: remote_process.kill();remote_process.wait()
        remote_process=None
atexit.register(stop_remote)
def run_cli():
    ip=a.ip or local_ip()
    server=http.server.ThreadingHTTPServer((a.bind,a.port),Handler)
    print(f'PC IP: {ip} | server http://{ip}:{a.port}',flush=True)
    print('Token enabled. HTTP exposes the token; use HTTPS ngrok. OTA requires a board-compatible application-only binary; merged images are for USB flashing.',flush=True)
    if a.boot_app0: print('boot_app0 download: /boot_app0.bin (USB only; use matching build offsets)',flush=True)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
    finally: server.server_close()

def run_legacy_gui():
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    root=tk.Tk();root.title('bueOS Artifact Server');root.geometry('820x660');root.option_add('*Font', ('Segoe UI',10))
    from honeycomb_theme import apply
    apply(root)
    if a.compat_gui:
        root.configure(bg='#101820')
        style=ttk.Style(root);style.theme_use('clam')
        style.configure('TLabel',background='#101820',foreground='white')
        style.configure('TButton',background='#0078a0',foreground='white',padding=9)
        banner=tk.Canvas(root,height=56,bg='#101820',highlightthickness=0)
        banner.grid(row=99,column=0,columnspan=3,sticky='ew')
        tile=banner.create_rectangle(-180,4,0,52,fill='#00a4cc',outline='')
        title=banner.create_text(-90,28,text='bueOS • artifact hub',fill='white')
        def animate_tile(step=0):
            if step>20:return
            x=int(200*(1-(1-step/20)**3));banner.coords(tile,x-180,4,x,52);banner.coords(title,x-90,28)
            root.after(20,lambda:animate_tile(step+1))
        animate_tile()
    fields={}; active=[None]; worker=[None]
    status=tk.StringVar(value='Stopped')
    def browse(key, directory=False):
        value=filedialog.askdirectory() if directory else filedialog.askopenfilename()
        if value: fields[key].set(value)
    specs=[('image','OTA binary',str(a.image or '')),('flash_image','Full flash binary',str(a.flash_image or '')),('boot_app0','boot_app0.bin (USB only)',str(a.boot_app0 or '')),('apps_dir','App Hub folder',str(a.apps_dir)),('app','Legacy app package',str(a.app or '')),('logo','Boot logo',str(a.logo or '')),('token','Access token',a.token),('version','Version',a.version),('bind','Listen address',a.bind),('port','Port',str(a.port)),('ip','Advertised IP',a.ip or local_ip())]
    for row,(key,label,value) in enumerate(specs):
        fields[key]=tk.StringVar(value=value)
        ttk.Label(root,text=label).grid(row=row,column=0,padx=8,pady=5,sticky='w')
        ttk.Entry(root,textvariable=fields[key],width=64).grid(row=row,column=1,padx=8,sticky='ew')
        if key in ('image','flash_image','boot_app0','apps_dir','app','logo'):
            ttk.Button(root,text='Browse',command=lambda k=key:browse(k,k=='apps_dir')).grid(row=row,column=2)
    def start():
        global latest
        if active[0]: messagebox.showinfo('Running','Stop the server before changing configuration.');return
        try:
            token=fields['token'].get().strip()
            if not re.fullmatch(r'[A-Za-z0-9_-]{32,128}',token): raise ValueError('Token must be 32..128 URL-safe characters')
            a.token=token
            port=int(fields['port'].get())
            if not 1<=port<=65535: raise ValueError('Port must be 1..65535')
            for key in ('image','flash_image','boot_app0','app','logo'):
                value=fields[key].get().strip()
                if value and not pathlib.Path(value).is_file(): raise ValueError(f'{key}: file not found')
            for key in ('image','flash_image','boot_app0','apps_dir','app','logo'):
                value=fields[key].get().strip();setattr(a,key,pathlib.Path(value) if value else None)
            if a.boot_app0 and a.boot_app0.stat().st_size != 8192: raise ValueError('boot_app0.bin must be 8192 bytes and come from the matching build')
            if a.apps_dir is None: raise ValueError('Choose an App Hub folder')
            a.apps_dir.mkdir(parents=True,exist_ok=True)
            a.version=fields['version'].get().replace('\n','').replace('\r','')
            a.bind=fields['bind'].get();a.port=port;a.ip=fields['ip'].get()
            with lock: latest=b''
            active[0]=http.server.ThreadingHTTPServer((a.bind,a.port),Handler)
            worker[0]=threading.Thread(target=active[0].serve_forever,daemon=True);worker[0].start()
            status.set(f'Running: http://{a.ip or local_ip()}:{a.port}')
        except (OSError,ValueError) as e: messagebox.showerror('Cannot start',str(e))
    def stop():
        if active[0]:
            active[0].shutdown();active[0].server_close();active[0]=None
        status.set('Stopped')
    def add_app():
        path=filedialog.askopenfilename(filetypes=[('bueOS apps','*.bue')])
        if not path:return
        try:
            source=pathlib.Path(path)
            if not NAME.fullmatch(source.name): raise ValueError('Invalid app filename')
            data=validate(source.read_bytes());folder=pathlib.Path(fields['apps_dir'].get());folder.mkdir(parents=True,exist_ok=True)
            (folder/source.name).write_bytes(data)
            messagebox.showinfo('App Hub','Validated app added to catalog.')
        except (OSError,ValueError,UnicodeError) as e: messagebox.showerror('Invalid app',str(e))
    menu=tk.Menu(root);root.config(menu=menu)
    controls=tk.Menu(menu,tearoff=False);menu.add_cascade(label='Server',menu=controls)
    controls.add_command(label='Start',command=start);controls.add_command(label='Stop',command=stop)
    functions=tk.Menu(menu,tearoff=False);menu.add_cascade(label='Functions',menu=functions)
    functions.add_command(label='Validate and add app to Hub',command=add_app)
    functions.add_command(label='Endpoint help',command=lambda:messagebox.showinfo('Compatible endpoints','/catalog, /apps/NAME.bue, /app.bue, /manifest, /firmware.bin, /flash-image.bin, /boot_app0.bin, /usb-files.json, /boot.logo\nExisting builders and App Hub entry point remain compatible.'))
    ttk.Button(root,text='Start server',command=start).grid(row=len(specs),column=0,pady=12)
    ttk.Button(root,text='Stop server',command=stop).grid(row=len(specs),column=2)
    ttk.Label(root,textvariable=status).grid(row=len(specs),column=1)
    ttk.Label(root,text='Bearer token required. Internet access requires an HTTPS tunnel.\nAny binary can be served. OTA needs an application-only binary for the target board.\nboot_app0 is USB-only; it does not fix an unsafe OTA destination.\nUse matching build files and FLASH-OFFSETS.txt for USB flashing.',foreground='red').grid(row=len(specs)+1,column=0,columnspan=3,padx=8,sticky='w')
    ttk.Button(root,text='Start LAN / Luanti helper',command=start_remote).grid(row=len(specs)+3,column=0)
    ttk.Button(root,text='Stop LAN helper',command=stop_remote).grid(row=len(specs)+3,column=2)
    ttk.Label(root,text='Remote helper: private LAN port 8081, X11 only; NEVER tunnel it.').grid(row=len(specs)+4,column=0,columnspan=3)
    def close():stop_remote();stop();root.destroy()
    root.protocol('WM_DELETE_WINDOW',close);root.mainloop()

def run_gui():
    try:
        from server_gui import run
    except ModuleNotFoundError as e:
        if e.name != "server_gui": raise
        print("server_gui.py is missing beside artifact_server.py; opening the built-in legacy GUI instead.", file=sys.stderr)
        return run_legacy_gui()
    try:
        run(a, Handler, lock, local_ip, validate, NAME)
    except ModuleNotFoundError as e:
        if e.name != "flet": raise
        print("Flet is missing; opening the built-in legacy GUI instead.", file=sys.stderr)
        run_legacy_gui()

if a.remote: start_remote()
if a.test_pairing: print("WARNING: /test/token exposes your credential. Isolated LAN testing only; disable before using tunnels.",flush=True)
if a.legacy_gui or a.compat_gui: run_legacy_gui()
elif a.gui: run_legacy_gui()  # Tkinter is the default GUI; Flet module remains available
else: run_cli()
