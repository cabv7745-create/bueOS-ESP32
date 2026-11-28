"""Trusted-LAN-only MJPEG desktop server. No TLS or authentication."""
import argparse, io, threading, time, json, subprocess, shutil, os
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import mss
from PIL import Image
import pyautogui

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--bind', default='0.0.0.0')
parser.add_argument('--port', type=int, default=8081)
parser.add_argument('--fps', type=int, choices=(15, 20), default=15)
parser.add_argument('--quality', type=int, default=65)
args = parser.parse_args()
condition = threading.Condition()
frame, sequence, geometry = b'', 0, None
input_lock = threading.Lock()
game_lock = threading.Lock()
game_state = {'stage':'Idle','ready':False,'error':''}
game_process = None
held_keys = set()
last_game_input = 0

def release_keys():
    for key in tuple(held_keys): pyautogui.keyUp(key)
    held_keys.clear()

def launch_game():
    global game_process
    try:
        with game_lock: game_state.update(stage='Checking Flatpak',ready=False,error='')
        if not shutil.which('flatpak'): raise RuntimeError('Flatpak is not installed')
        result=subprocess.run(['flatpak','info','net.luanti.luanti'],capture_output=True,text=True,timeout=15)
        if result.returncode: raise RuntimeError('Install net.luanti.luanti from Flathub first')
        with game_lock: game_state['stage']='Launching Luanti'
        game_process=subprocess.Popen(['flatpak','run','net.luanti.luanti'])
        # Process survival is NOT evidence that a world has loaded.
        time.sleep(2)
        if game_process.poll() is not None: raise RuntimeError('Luanti exited during launch')
        with game_lock: game_state.update(stage='Select a world on PC; tap Ready on device',ready=False)
    except Exception as exc:
        with game_lock: game_state.update(stage='Launch failed',ready=False,error=str(exc))

def watchdog():
    while True:
        time.sleep(.2)
        with input_lock:
            if last_game_input and time.monotonic()-last_game_input>1: release_keys();pyautogui.mouseUp()
        if game_process is not None and game_process.poll() is not None:
            with game_lock: game_state.update(stage='Luanti exited',ready=False,error='Game process stopped')

pyautogui.PAUSE = 0

def capture():
    global frame, sequence, geometry
    with mss.mss() as grabber:
        monitor = grabber.monitors[1]
        while True:
            start = time.monotonic()
            shot = grabber.grab(monitor)
            image = Image.frombytes('RGB', shot.size, shot.rgb)
            with game_lock: gaming=game_state['ready']
            target=(320,160) if gaming else (240,280)
            image.thumbnail(target, Image.Resampling.LANCZOS)
            x, y = (target[0]-image.width)//2, (target[1]-image.height)//2
            canvas = Image.new('RGB', target)
            canvas.paste(image, (x, y))
            out = io.BytesIO()
            canvas.save(out, 'JPEG', quality=max(30,min(85,args.quality)))
            with condition:
                geometry = (monitor, x, y, image.width, image.height)
                frame = out.getvalue()
                sequence += 1
                condition.notify_all()
            time.sleep(max(0, 1/args.fps-(time.monotonic()-start)))

class Handler(BaseHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    def log_message(self, *args): pass
    def do_GET(self):
        if self.path == '/game/status':
            with game_lock: body=json.dumps(game_state).encode()
            self.send_response(200);self.send_header('Content-Type','application/json');self.send_header('Content-Length',str(len(body)));self.end_headers();self.wfile.write(body);return
        if self.path != '/stream': self.send_error(404); return
        self.send_response(200)
        self.send_header('Content-Type', 'multipart/x-mixed-replace; boundary=frame')
        self.send_header('Cache-Control', 'no-store')
        self.end_headers()
        last = -1
        try:
            self.connection.settimeout(3)
            while True:
                with condition:
                    condition.wait_for(lambda: sequence != last, timeout=3)
                    data, last = frame, sequence
                if not data: continue
                self.wfile.write(b'--frame\r\nContent-Type: image/jpeg\r\nContent-Length: '+str(len(data)).encode()+b'\r\n\r\n'+data+b'\r\n')
                self.wfile.flush()
        except (OSError, TimeoutError): pass
        finally:
            with input_lock: pyautogui.mouseUp();release_keys()
    def do_POST(self):
        global last_game_input
        if self.path not in ('/input','/game/launch','/game/ready','/game/stop'): self.send_error(404); return
        try:
            size = int(self.headers.get('Content-Length', '0'))
            if not 0 < size <= 4096: raise ValueError('Invalid input size')
            event = json.loads(self.rfile.read(size))
            if self.path == '/game/launch':
                with game_lock:
                    if game_state['stage'] in ('Checking Flatpak','Launching Luanti'): raise ValueError('Launch already in progress')
                    if game_process is not None and game_process.poll() is None: raise ValueError('Luanti already running; select Ready')
                    game_state.update(stage='Checking Flatpak',ready=False,error='')
                threading.Thread(target=launch_game,daemon=True).start()
            elif self.path == '/game/ready':
                if game_process is None or game_process.poll() is not None: raise ValueError('Launch Luanti first')
                with game_lock: game_state.update(stage='Streaming desktop; world readiness confirmed by user',ready=True,error='')
            elif self.path == '/game/stop':
                with game_lock: game_state.update(stage='Idle',ready=False,error='')
                with input_lock: release_keys();pyautogui.mouseUp()
            else:
              with input_lock:
                if event['type'] == 'pointer':
                    if geometry is None: raise ValueError('Capture not ready')
                    monitor, ox, oy, w, h = geometry
                    x, y = int(event['x']), int(event['y'])
                    if ox <= x < ox+w and oy <= y < oy+h:
                        pyautogui.moveTo(max(1,monitor['left']+(x-ox)*monitor['width']//w), max(1,monitor['top']+(y-oy)*monitor['height']//h))
                        if event.get('down'): pyautogui.mouseDown()
                        else: pyautogui.mouseUp()
                    elif not event.get('down'): pyautogui.mouseUp()
                elif event['type'] == 'gamepad':
                    keys=event.get('keys',[])
                    if not isinstance(keys,list) or len(keys)>8 or any(k not in ('w','a','s','d','space','e','esc') for k in keys): raise ValueError('Invalid game keys')
                    wanted=set(keys)
                    for key in held_keys-wanted: pyautogui.keyUp(key)
                    for key in wanted-held_keys: pyautogui.keyDown(key)
                    held_keys.clear();held_keys.update(wanted);last_game_input=time.monotonic()
                    dx=max(-30,min(30,int(event.get('dx',0))));dy=max(-30,min(30,int(event.get('dy',0))))
                    if dx or dy: pyautogui.moveRel(dx,dy)
                    if event.get('dig'): pyautogui.mouseDown()
                    else: pyautogui.mouseUp()
                    if event.get('place'): pyautogui.click(button='right')
                elif event['type'] == 'text':
                    text = event['text']
                    if not isinstance(text,str) or len(text)>200 or any(ord(c)>127 for c in text): raise ValueError('ASCII text only')
                    pyautogui.write(text, interval=.01)
                elif event['type'] == 'key' and event['key'] in ('enter','backspace','tab','left','right','up','down','esc'):
                    pyautogui.press(event['key'])
                else: raise ValueError('Unsupported input')
            self.send_response(204); self.send_header('Content-Length','0'); self.end_headers()
        except Exception as exc:
            with input_lock: release_keys();pyautogui.mouseUp()
            self.send_error(400, str(exc))

print('WARNING: anyone on this network can view and control your desktop.')
print('Linux: use an X11 session; Wayland capture/input is not supported.')
print(f'Listening on port {args.port}, target {args.fps} FPS. Ctrl+C to stop.')
if os.environ.get('XDG_SESSION_TYPE') == 'wayland': raise SystemExit('Use an X11 desktop session: Wayland input/capture is unsupported')
threading.Thread(target=watchdog,daemon=True).start()
threading.Thread(target=capture, daemon=True).start()
try: ThreadingHTTPServer((args.bind,args.port), Handler).serve_forever()
finally: release_keys();pyautogui.mouseUp()
