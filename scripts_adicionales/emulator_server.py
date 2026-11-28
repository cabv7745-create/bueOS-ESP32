#!/usr/bin/env python3
"""Trusted-LAN QEMU display/input bridge. Never expose this port publicly."""
import argparse, atexit, io, json, pathlib, socket, subprocess, tempfile, threading, time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from PIL import Image

p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--disk', type=pathlib.Path, required=True)
p.add_argument('--bind', default='127.0.0.1')
p.add_argument('--port', type=int, default=8081)
p.add_argument('--language', choices=('en','es'), default='en')
a = p.parse_args()
if not a.disk.is_file(): p.error('Installed Android-x86 QCOW2 disk does not exist')
tmp = tempfile.TemporaryDirectory(prefix='bue-emulator-')
qpath = str(pathlib.Path(tmp.name)/'qmp.sock')
shot = str(pathlib.Path(tmp.name)/'screen.ppm')
proc = subprocess.Popen(['qemu-system-i386','-m','512','-accel','tcg','-vga','std',
    '-drive',f'file={a.disk.resolve()},format=qcow2', '-device','usb-tablet','-usb',
    '-netdev','user,id=net0','-device','rtl8139,netdev=net0','-display','none',
    '-qmp',f'unix:{qpath},server=on,wait=off'])
lock = threading.Lock()
sock = socket.socket(socket.AF_UNIX)
for i in range(100):
    try: sock.connect(qpath); break
    except OSError:
        if proc.poll() is not None: raise SystemExit('QEMU exited during launch')
        time.sleep(.1)
else: proc.terminate(); raise SystemExit('QMP startup timed out')
sock.settimeout(5)
rf = sock.makefile('rb')
json.loads(rf.readline())
def qmp(command, arguments=None):
    with lock:
        sock.sendall(json.dumps({'execute':command,'arguments':arguments or {}}).encode()+b'\n')
        while True:
            line=rf.readline()
            if not line: raise RuntimeError('QEMU disconnected')
            result=json.loads(line)
            if 'error' in result: raise RuntimeError(str(result['error']))
            if 'return' in result: return result['return']
qmp('qmp_capabilities')
condition=threading.Condition()
frame=b''; sequence=0; geometry=None; capture_error=''; last_input=0

def release():
    qmp('input-send-event',{'events':[{'type':'btn','data':{'down':False,'button':'left'}}]})

def capture():
    global frame, sequence, geometry, capture_error
    while proc.poll() is None:
        try:
            qmp('screendump',{'filename':shot})
            with Image.open(shot) as source:
                image=source.convert('RGB'); image.thumbnail((240,280),Image.Resampling.LANCZOS)
            ox,oy=(240-image.width)//2,(280-image.height)//2
            canvas=Image.new('RGB',(240,280));canvas.paste(image,(ox,oy))
            out=io.BytesIO();canvas.save(out,'JPEG',quality=65)
            with condition:
                geometry=(ox,oy,image.width,image.height)
                frame=out.getvalue();sequence+=1;capture_error='';condition.notify_all()
            if last_input and time.monotonic()-last_input>1.5: release()
        except Exception as exc: capture_error=str(exc)
        time.sleep(.1)

class Handler(BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_request(self, code='-', size='-'):
        if self.path != '/input' or str(code) != '204':
            super().log_request(code, size)
    def status(self):
        body=json.dumps({'stage':('VM en ejecucion; espera el inicio de Android' if a.language=='es' else 'VM running; wait for Android boot'),
                         'running':proc.poll() is None,'android_ready':'not automatically detected','error':capture_error}).encode()
        self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body)
    def do_GET(self):
        if self.path=='/emulator/status': self.status();return
        if self.path!='/stream': self.send_error(404);return
        self.send_response(200);self.send_header('Content-Type','multipart/x-mixed-replace; boundary=frame');self.end_headers()
        last=-1
        try:
            self.connection.settimeout(5)
            while proc.poll() is None:
                with condition:
                    condition.wait_for(lambda:sequence!=last,timeout=3)
                    data,last=frame,sequence
                if not data: continue
                self.wfile.write(b'--frame\r\nContent-Type: image/jpeg\r\nContent-Length: '+str(len(data)).encode()+b'\r\n\r\n'+data+b'\r\n');self.wfile.flush()
        except (OSError,TimeoutError): pass
        finally:
            try: release()
            except Exception: pass
    def do_POST(self):
        global last_input
        try:
            size=int(self.headers.get('Content-Length','0'))
            if not 0<size<=4096: raise ValueError('Invalid request size')
            event=json.loads(self.rfile.read(size))
            if self.path=='/emulator/launch':
                if proc.poll() is not None: raise ValueError('VM exited; restart script')
                self.status();return
            if self.path!='/input': self.send_error(404);return
            if event['type']=='pointer':
                if geometry is None: raise ValueError('Display not ready')
                ox,oy,w,h=geometry;x,y=int(event['x']),int(event['y'])
                if not event.get('down'): release()
                elif ox<=x<ox+w and oy<=y<oy+h:
                    qmp('input-send-event',{'events':[
                        {'type':'abs','data':{'axis':'x','value':min(32767,(x-ox)*32767//max(1,w-1))}},
                        {'type':'abs','data':{'axis':'y','value':min(32767,(y-oy)*32767//max(1,h-1))}},
                        {'type':'btn','data':{'button':'left','down':True}}]})
                last_input=time.monotonic()
            elif event['type']=='key':
                key={'enter':'ret','backspace':'backspace','tab':'tab','left':'left','right':'right','up':'up','down':'down','esc':'esc'}.get(event['key'])
                if not key: raise ValueError('Unsupported key')
                qmp('send-key',{'keys':[{'type':'qcode','data':key}]})
            elif event['type']=='text':
                text=event['text']
                if not isinstance(text,str) or len(text)>200: raise ValueError('Invalid text')
                # Prevalidate entire input: no partial writes for unsupported symbols.
                keys=[]
                for c in text:
                    shift=c.isupper()
                    key=c.lower() if c.isascii() and c.isalnum() else {' ':'spc','.':'dot',',':'comma','-':'minus','/':'slash','\n':'ret'}.get(c)
                    if not key: raise ValueError('Only ASCII letters, numbers, space . , - / supported')
                    keys.append(([{'type':'qcode','data':'shift'}] if shift else [])+[{'type':'qcode','data':key}])
                for keyspec in keys: qmp('send-key',{'keys':keyspec});time.sleep(.04)
            else: raise ValueError('Unsupported input')
            self.send_response(204);self.send_header('Content-Length','0');self.end_headers()
        except Exception as exc:
            try: release()
            except Exception: pass
            self.send_error(400,str(exc))

def cleanup():
    try: qmp('quit')
    except Exception: pass
    try: proc.wait(timeout=5)
    except subprocess.TimeoutExpired: proc.terminate();proc.wait(timeout=5)
    sock.close();tmp.cleanup()
atexit.register(cleanup)
threading.Thread(target=capture,daemon=True).start()
print('WARNING: unauthenticated control of VM. Trusted private WiFi only; no tunnels.')
try:
    server = ThreadingHTTPServer((a.bind,a.port),Handler)
except OSError as exc:
    p.exit(1, f'Cannot listen on {a.bind}:{a.port}: {exc}\n')
with server:
    print(f'Listening on http://{a.bind}:{a.port}/emulator/status', flush=True)
    if a.bind.startswith('127.') or a.bind == 'localhost':
        print('Local PC only. For ESP32 access, restart with --bind set to your PC private Wi-Fi IPv4 address.', flush=True)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
