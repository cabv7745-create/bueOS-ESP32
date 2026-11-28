"""Shared, bounded BUE1 package validator; no code execution."""
import re
NAME = re.compile(r'[A-Za-z0-9_-][A-Za-z0-9_.-]{0,43}\.bue\Z')
def validate(data):
    if not 5 <= len(data) <= 8192 or not data.startswith(b'BUE1\n'):
        raise ValueError('Expected BUE1 package, at most 8192 bytes')
    lines = data.decode('ascii').splitlines()[1:]
    if len(lines) > 512: raise ValueError('Maximum 512 instructions')
    counts = {'TEXT':3,'MOVE':2,'WAIT':1,'COLOR':1,'CLEAR':1,'RECT':5,'CIRCLE':4,'INPUT':2,'LINE':5}
    for num, line in enumerate(lines, 2):
        if not line.strip(): continue
        parts = line.split(); op = parts[0]
        try:
            if len(line)>126: raise ValueError('Line too long')
            if op in counts:
                if op=='TEXT':
                    if len(parts)<4: raise ValueError('TEXT x y message')
                    int(parts[1]);int(parts[2])
                else:
                    if len(parts)-1!=counts[op]: raise ValueError('Wrong argument count')
                    values=list(map(int,parts[1:]))
                    if any(abs(v)>65535 for v in values): raise ValueError('Number out of range')
                    if op=='WAIT' and not 0<=values[0]<=10000: raise ValueError('WAIT 0..10000')
            elif op=='PCGAME':
                if parts!=['PCGAME','LUANTI']: raise ValueError('Only PCGAME LUANTI supported')
            elif op=='WEB':
                if len(parts)!=2 or not parts[1].startswith('http://') or len(parts[1])>110: raise ValueError('WEB needs HTTP URL')
            elif op=='SAVE':
                if len(parts)<2: raise ValueError('SAVE needs text')
            elif op=='WIFI':
                if parts[1:] not in [['STATUS'],['CONNECT'],['DISCONNECT']]: raise ValueError('Unknown WiFi operation')
            elif op not in ('EMULATOR','END','YIELD','WAIT_TOUCH','PRINT_INPUT','GAME','CLOCK','RANDOM') or len(parts)!=1:
                raise ValueError('Unknown instruction')
        except (ValueError,IndexError) as exc: raise ValueError(f'Line {num}: {exc}') from exc
    if not lines or lines[-1]!='END': raise ValueError('Last block must be END')
    return data

import hashlib, json, os, random, subprocess, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.parse import urlsplit
from urllib.request import Request, build_opener, HTTPRedirectHandler

ROOT = Path(os.getenv('XDG_DATA_HOME', Path.home()/'.local/share'))/'bueos-emulator'
THEMES = dict(Blue=(40,100,170), Red=(150,48,58), Green=(35,120,77),
              Honeycomb=(32,83,113), Tiles=(20,112,152), **{'X-mas':(120,35,52)})

class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args, **kwargs): return None


def fetch(url, token, limit):
    u = urlsplit(url)
    if not u.hostname or u.username or u.scheme not in ('https','http'):
        raise ValueError('Enter a full HTTP or HTTPS URL without credentials')
    if token and u.scheme != 'https': raise ValueError('Tokens require HTTPS')
    headers = {'Authorization':'Bearer '+token} if token else {}
    with build_opener(NoRedirect()).open(Request(url, headers=headers), timeout=8) as r:
        data = r.read(limit+1)
    if not 0 < len(data) <= limit: raise ValueError('Empty or oversized download')
    return data


def write(path, data):
    tmp = path.with_suffix(path.suffix+'.tmp'); tmp.write_bytes(data); tmp.replace(path)


def main():
    import pygame as p
    p.init(); screen = p.display.set_mode((480,640))
    p.display.set_caption('bueOS 0.60.1-alpha — Lluta')
    font = p.font.SysFont('monospace',17); large = p.font.SysFont('monospace',27,bold=True)
    ROOT.mkdir(parents=True, exist_ok=True); apps = ROOT/'apps'; apps.mkdir(exist_ok=True)
    config = ROOT/'settings.json'; defaults = dict(theme='Blue',lang='en',ready=False,url='',sha='',wall=0)
    state = defaults.copy()
    try: state.update(json.loads(config.read_text()))
    except (OSError, ValueError, TypeError): pass
    page='Boot'; entered=time.monotonic(); start=entered; history=[]; suspended=[]
    clock=p.time.Clock(); hits=[]; notice=''; offset=0; field=''; draft=''; token=''; drag=None
    pool=ThreadPoolExecutor(max_workers=1); future=None; package=None; points=set()
    bird=None; lines=[]; ip=0; wake=0; canvas=p.Surface((240,320)); ink=(255,255,255); origin=(0,0)
    snow=[(random.randrange(480),random.randrange(640),random.randrange(12,48)) for _ in range(65)]
    def setval(k,v): state[k]=v; write(config,json.dumps(state).encode())
    def go(target, push=True):
        nonlocal page, entered, offset, field, notice, hits
        if push: history.append(page)
        page=target; entered=time.monotonic(); offset=0; field=''; notice=''; hits=[]
    def back(): go(history.pop() if history else 'Home',False)
    def home(minimize=False):
        if page in ('Flappy','Clock','Notes','Runner'):
            if minimize and page not in suspended: suspended.append(page)
            if not minimize and page in suspended: suspended.remove(page)
        history.clear(); go('Home',False)
    def edit(k):
        nonlocal field,draft
        field=k; draft=token if k=='token' else (ROOT/'notes.txt').read_text() if k=='note' and (ROOT/'notes.txt').exists() else str(state.get(k,''))
    def commit():
        nonlocal field,token,notice
        if field=='token': token=draft
        elif field=='note': write(ROOT/'notes.txt',draft.encode())
        else: setval(field,draft)
        field=''; notice='Saved'
    def job(fn):
        nonlocal future,notice
        if future is None: future=pool.submit(fn); notice='Working…'
    def artifact(install):
        url,auth,sha=state['url'],token,state['sha'].strip().lower()
        def work():
            if install:
                name=urlsplit(url).path.rsplit('/',1)[-1]
                if not NAME.fullmatch(name): raise ValueError('Use a direct URL ending in a valid .bue filename')
                write(apps/name,validate(fetch(url,auth,8192))); return 'Installed '+name
            if not re.fullmatch('[0-9a-f]{64}',sha): raise ValueError('Enter expected SHA-256 first')
            data=fetch(url,auth,8*1024*1024)
            if hashlib.sha256(data).hexdigest()!=sha: raise ValueError('SHA-256 mismatch')
            return f'{len(data)} bytes verified. Nothing flashed.'
        job(work)
    def wifi():
        job(lambda: subprocess.check_output(['nmcli','-t','-f','DEVICE,TYPE,STATE','device'],timeout=5,text=True).strip().replace('\n',' | '))
    def game():
        nonlocal bird
        bird=[240.,0.,450.,170,0]; go('Flappy')
    def open_app(path):
        nonlocal package
        package=path; go('Package')
    def launch():
        nonlocal lines,ip,wake,ink,origin
        lines=validate(package.read_bytes()).decode().splitlines()[1:]
        ip=0; wake=0; ink=(255,255,255); origin=(0,0); canvas.fill(0); go('Runner')
    def erase():
        nonlocal token,notice
        if future is not None: notice='Wait for the current download'; return
        for path in apps.glob('*.bue'): path.unlink()
        for path in (config, ROOT/'notes.txt'): path.unlink(missing_ok=True)
        state.clear(); state.update(defaults); token=''; suspended.clear(); history.clear(); go('Language',False)
    def reboot(): history.clear(); suspended.clear(); go('Boot',False)
    def language(code): setval('lang',code); go('Setup' if not state['ready'] else 'Settings',False)
    def finish(): setval('ready',True); history.clear(); go('Lock',False)
    def safe(fn):
        nonlocal notice
        try: fn()
        except (OSError,ValueError) as exc: notice=str(exc)
    def draw(value,x,y,f=font): screen.blit(f.render(str(value),True,(235,248,255)),(x,y))
    def rgb(n): return ((n>>11&31)*255//31,(n>>5&63)*255//63,(n&31)*255//31)
    running=True
    try:
        while running:
            dt=min(clock.tick(60)/1000,.04); now=time.monotonic()
            if future and future.done():
                try: notice=future.result()
                except Exception as exc: notice=str(exc)
                future=None
            if page=='Boot' and now-entered>2: go('Lock' if state['ready'] else 'Language',False)
            if page=='Runner' and now>=wake:
                for _ in range(24):
                    if ip>=len(lines): break
                    a=lines[ip].split(); ip+=1
                    if not a: continue
                    op=a[0]
                    try:
                        if op=='TEXT': canvas.blit(font.render(' '.join(a[3:]),True,ink),(int(a[1])+origin[0],int(a[2])+origin[1]))
                        elif op=='COLOR': ink=rgb(int(a[1]))
                        elif op=='CLEAR': canvas.fill(rgb(int(a[1])))
                        elif op=='MOVE': origin=tuple(map(int,a[1:]))
                        elif op in ('RECT','LINE','CIRCLE'):
                            v=list(map(int,a[1:])); x=v[0]+origin[0]; y=v[1]+origin[1]; c=rgb(v[-1])
                            if op=='RECT': p.draw.rect(canvas,c,(x,y,*v[2:4]))
                            if op=='LINE': p.draw.line(canvas,c,(x,y),(v[2]+origin[0],v[3]+origin[1]))
                            if op=='CIRCLE': p.draw.circle(canvas,c,(x,y),max(0,min(640,v[2])))
                        elif op=='WAIT': wake=now+int(a[1])/1000; break
                        elif op=='YIELD': break
                        elif op=='END': ip=len(lines); break
                        elif op=='CLOCK': go('Clock'); break
                        elif op=='GAME': game(); break
                        else: raise ValueError(f'Unsupported desktop instruction: {op}')
                    except (ValueError,OverflowError,p.error) as exc: notice=str(exc); ip=len(lines); break
            if page=='Flappy' and bird:
                bird[1]+=520*dt; bird[0]+=bird[1]*dt; bird[2]-=155*dt
                if bird[2]<-50: bird[2]=480; bird[3]=random.randrange(135,370); bird[4]+=1
                if not 67<bird[0]<558 or (95<bird[2]+50 and bird[2]<115 and not bird[3]+10<bird[0]<bird[3]+150):
                    notice=f'Score: {bird[4]}'; bird=None
            for e in p.event.get():
                if e.type==p.QUIT: running=False
                elif e.type==p.KEYDOWN:
                    if field:
                        if e.key==p.K_RETURN: safe(commit)
                        elif e.key==p.K_ESCAPE: field=''
                        elif e.key==p.K_BACKSPACE: draft=draft[:-1]
                        elif e.unicode.isprintable() and len(draft)<2048: draft+=e.unicode
                    elif e.key==p.K_F1: go('Recovery')
                    elif e.key==p.K_HOME and page not in ('Boot','Lock','Language','Setup'): home(True)
                    elif e.key==p.K_ESCAPE and page not in ('Boot','Lock','Language','Setup'): back()
                    elif e.key==p.K_RETURN and page=='Lock': home()
                    elif e.key==p.K_SPACE and page=='Flappy' and bird: bird[1]=-225
                elif e.type==p.MOUSEWHEEL and not field: offset=max(0,offset-e.y)
                elif e.type==p.MOUSEBUTTONDOWN and e.button==1: drag=e.pos
                elif e.type==p.MOUSEBUTTONUP and e.button==1:
                    if page=='Lock' and drag and e.pos[0]-drag[0]>95: home(); continue
                    for rect,action in reversed(hits):
                        if rect.collidepoint(e.pos): safe(action); break
                    else:
                        if page=='Flappy' and bird: bird[1]=-225
                    drag=None
            hits=[]; accent=THEMES.get(state['theme'],THEMES['Blue']); wall=state['wall']%4
            screen.fill((10+wall*8,21,34+wall*10))
            if state['theme']=='X-mas':
                for x,y,s in snow: p.draw.circle(screen,(172,202,217),(x,int((y+(now-start)*s)%640)),1+s//22)
            def button(label,fn,x,y,w=440,h=39):
                r=p.Rect(x,y,w,h); p.draw.rect(screen,(1,8,17),r.move(0,4),border_radius=4)
                p.draw.rect(screen,accent,r,border_radius=4); p.draw.line(screen,(143,178,198),r.topleft,r.topright)
                draw(label[:max(1,(w-10)//10)],x+6,y+7); hits.append((r,fn))
            def nav(label,target): return label,lambda:go(target)
            es=state['lang']=='es'; items=[]
            p.draw.rect(screen,accent,(0,0,480,54)); draw(page,57,10,large)
            if page not in ('Boot','Home','Lock','Language','Setup'):
                button('←',back,4,7,42,34); button('X',lambda:home(),434,7,42,34)
            if page=='Boot':
                draw('bueOS • Lluta',120,245,large); draw('Starting desktop services…',80,294)
                p.draw.rect(screen,accent,(40,335,int(400*min(1,(now-entered)/2)),8)); button('Recovery',lambda:go('Recovery'),325,550,145)
            elif page=='Language': items=[('English',lambda:language('en')),('Español',lambda:language('es'))]
            elif page=='Setup': items=[nav('Wi-Fi / Server','Network'),nav('Theme / Tema','Themes'),nav('Partitions','Partitions'),('Finalizar' if es else 'Finish setup',finish)]
            elif page=='Lock': draw(time.strftime('%H:%M'),185,230,large); draw('Desliza a la derecha' if es else 'Slide right or press Enter',90,480)
            elif page=='Home':
                tiles=[nav('Ajustes' if es else 'Settings','Settings'),nav('App Hub','App Hub'),nav('Archivos' if es else 'Files','Files'),nav('Clock','Clock'),('Flappy',game),nav('Recovery','Recovery'),nav('Tasks','Tasks'),nav('Notes','Notes')]
                for i,(label,fn) in enumerate(tiles):
                    x=20+i%2*225; x+=int((x-240)*max(0,1-(now-entered)*5)**2)
                    button(label,fn,x,98+i//2*100,215,76)
                button('Bloquear' if es else 'Lock',lambda:go('Lock'),20,530)
            elif page=='Settings': items=[nav('Wi-Fi / Server','Network'),nav('Developer options','Developer options'),nav('Theme / Wallpaper','Themes'),nav('Language / Idioma','Language'),nav('Update verification','Update'),nav('Recovery','Recovery')]
            elif page=='Network':
                draw('Uses the computer network connection.',20,71)
                items=[('Read Linux Wi-Fi status (nmcli)',wifi),('URL: '+state['url'],lambda:edit('url')),('Bearer token (session only)',lambda:edit('token'))]
            elif page=='Themes': items=[(k+(' *' if k==state['theme'] else ''),lambda k=k:setval('theme',k)) for k in THEMES]+[('Cycle wallpaper',lambda:setval('wall',(wall+1)%4))]
            elif page in ('Recovery','Developer options'):
                items=[nav('Diagnostics','Diagnostics'),nav('Pointer test','Pointer test'),nav('Wi-Fi / Server','Network'),nav('Storage / partition information','Partitions'),nav('Preserving check (no flashing)','Update'),nav('Return to first OTA slot','OTA slots'),nav('Erase emulator data…','Erase'),('Reboot desktop UI',reboot)]
            elif page=='Diagnostics':
                for i,msg in enumerate((f'Uptime: {now-start:.1f}s',f'FPS: {clock.get_fps():.0f}',f'Installed apps: {len(list(apps.glob("*.bue")))}','ESP32 peripherals: not emulated')): draw(msg,20,110+i*30)
            elif page=='Partitions': draw('Local files; no ESP32 partition table.',20,115)
            elif page=='OTA slots': draw('Unavailable: no physical OTA slots.',20,115)
            elif page=='Pointer test':
                draw('Click four targets and the center.',20,79)
                for i,(x,y) in enumerate(((20,135),(415,135),(20,480),(415,480),(218,300))): button('✓' if i in points else '+',lambda i=i:points.add(i),x,y,44,38)
                button('Reset targets',points.clear,20,537)
            elif page=='Update': items=[nav('Set binary URL / token','Network'),('Expected SHA-256',lambda:edit('sha')),('Download and verify only',lambda:artifact(False))]
            elif page=='Erase':
                wait=max(0,60-int(now-entered)); draw(f'Emulator files only. Wait: {wait}s',20,75)
                items=[('Cancel',back)] + ([] if wait else [('Confirm erase of local data',erase)])
            elif page in ('App Hub','Files'):
                items=([nav('Set direct app URL','Network'),('Download / update .bue',lambda:artifact(True))] if page=='App Hub' else [nav('Open notes','Notes')])
                items.extend((path.name,lambda path=path:open_app(path)) for path in sorted(apps.glob('*.bue')))
            elif page=='Package':
                draw(package.name,20,76); items=[('Launch',launch),('Uninstall',lambda:(package.unlink(),back()))]
            elif page=='Notes': items=[('Edit local note',lambda:edit('note'))]
            elif page=='Tasks':
                items=[(target,lambda target=target:go(target)) for target in suspended]
                if not items: draw('Press Home to suspend an app.',20,100)
            elif page=='Clock': draw(time.strftime('%H:%M:%S'),155,250,large)
            elif page=='Runner': screen.blit(canvas,(120,130))
            elif page=='Flappy':
                if bird:
                    x,g=int(bird[2]),bird[3]; p.draw.rect(screen,(58,160,85),(x,55,50,g-55)); p.draw.rect(screen,(58,160,85),(x,g+160,50,560-g-160)); p.draw.circle(screen,(243,201,53),(105,int(bird[0])),10); draw(bird[4],20,65)
                else: button('Play again',game,20,245)
            if items:
                offset=min(offset,max(0,len(items)-9))
                for i,(label,fn) in enumerate(items[offset:offset+9]): button(label,fn,20,111+i*49)
            message=notice or ('Working…' if future else '')
            for i in range(0,min(len(message),132),44): draw(message[i:i+44],15,568+i//44*19)
            if field:
                hits.clear(); p.draw.rect(screen,(11,25,42),(8,335,464,300),border_radius=6)
                draw(field+' — Enter saves, Esc cancels',18,345)
                draw(('•'*len(draft) if field=='token' else draft)[-42:],18,373)
                def key(ch):
                    nonlocal draft,field
                    if ch=='Cancel': field=''
                    elif ch=='⌫': draft=draft[:-1]
                    elif len(draft)<2048: draft+=ch
                for i,ch in enumerate('1234567890qwertyuiopasdfghjkl-zxcvbnm./:@_?&=%+'):
                    button(ch,lambda ch=ch:key(ch),16+i%10*45,403+i//10*32,42,27)
                button('Space',lambda:key(' '),16,579,83,34); button('⌫',lambda:key('⌫'),105,579,50,34)
                button('Save',commit,164,579,82,34); button('Cancel',lambda:key('Cancel'),254,579,100,34)
            p.display.flip()
    finally:
        pool.shutdown(wait=False,cancel_futures=True); p.quit()


if __name__=='__main__':
    main()
