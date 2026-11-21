"""Windows Phone / Windows 8.1 inspired tiles for the shared artifact server."""
import pathlib
import threading
import http.server
import re
import shutil

def run(args, handler, lock, local_ip, validate, name_pattern):
    import flet as ft
    def main(page):
        page.title = 'bueOS • server'
        page.bgcolor = '#101018'
        page.theme_mode = ft.ThemeMode.DARK
        page.padding = 24
        page.scroll = ft.ScrollMode.AUTO
        fields = {}
        status = ft.Text('stopped', size=24, color='#55d6ee')
        active = [None]
        specs = [('image','OTA binary',str(args.image or '')), ('flash_image','USB merged binary',str(args.flash_image or '')),
                 ('boot_app0','USB boot_app0',str(args.boot_app0 or '')), ('apps_dir','App catalog folder',str(args.apps_dir)),
                 ('app','Legacy app package',str(args.app or '')), ('logo','Five-byte boot logo',str(args.logo or '')),
                 ('token','Bearer access token',args.token), ('version','Release version',args.version),
                 ('bind','Listen address',args.bind), ('port','Port',str(args.port)), ('ip','Advertised IP',args.ip or local_ip())]
        for key,label,value in specs:
            fields[key] = ft.TextField(label=label,value=value,password=key=='token',expand=True)
        def report(text):
            status.value=text
            page.update()
        async def start(e):
            if active[0]:
                report('Stop before changing configuration');return
            try:
                token=fields['token'].value.strip()
                if not re.fullmatch(r'[A-Za-z0-9_-]{32,128}', token): raise ValueError('Token: 32–128 URL-safe characters required')
                port=int(fields['port'].value)
                if not 1<=port<=65535: raise ValueError('Port must be 1–65535')
                values={}
                for key in ('image','flash_image','boot_app0','app','logo','apps_dir'):
                    value=fields[key].value.strip();values[key]=pathlib.Path(value) if value else None
                    if key!='apps_dir' and value and not values[key].is_file(): raise ValueError(key+': file not found')
                if not values['apps_dir']: raise ValueError('Choose a catalog folder')
                if values['boot_app0'] and values['boot_app0'].stat().st_size!=8192: raise ValueError('boot_app0 must be 8192 bytes, USB only')
                if values['logo'] and values['logo'].stat().st_size!=5: raise ValueError('Logo must be five bytes')
                values['apps_dir'].mkdir(parents=True,exist_ok=True)
                for key,value in values.items():setattr(args,key,value)
                args.token=token;args.port=port;args.bind=fields['bind'].value.strip();args.ip=fields['ip'].value.strip()
                args.version=fields['version'].value.replace('\n','').replace('\r','')
                # Reset the immutable firmware snapshot before accepting new requests.
                with lock: handler.do_GET.__globals__['latest']=b''
                active[0]=http.server.ThreadingHTTPServer((args.bind,port),handler)
                threading.Thread(target=active[0].serve_forever,daemon=True).start()
                report(f'online • http://{args.ip or local_ip()}:{port}')
            except (OSError,ValueError) as exc: report('Cannot start: '+str(exc))
        async def stop(e):
            import asyncio
            if active[0]:
                server=active[0];active[0]=None
                await asyncio.to_thread(server.shutdown)
                server.server_close()
            report('stopped')
        async def browse(e, key):
            picker=ft.FilePicker()
            if key=='apps_dir': value=await picker.get_directory_path()
            else:
                files=await picker.pick_files(allow_multiple=False)
                value=files[0].path if files else None
            if value: fields[key].value=value;page.update()
        async def add_app(e):
            files=await ft.FilePicker().pick_files(allow_multiple=False)
            if not files:return
            try:
                source=pathlib.Path(files[0].path)
                if not name_pattern.fullmatch(source.name): raise ValueError('Invalid app filename')
                data=validate(source.read_bytes());folder=pathlib.Path(fields['apps_dir'].value);folder.mkdir(parents=True,exist_ok=True)
                target=folder/source.name
                if target.exists(): raise ValueError('Already exists; remove the old package first')
                with target.open('xb') as out:out.write(data)
                report('Validated and added • '+source.name)
            except (OSError,ValueError,UnicodeError) as exc:report('App error: '+str(exc))
        def tile(title,subtitle,color,callback):
            return ft.Container(width=235,height=120,bgcolor=color,padding=18,border_radius=0,
                content=ft.Column([ft.Text(title,size=27),ft.Text(subtitle,size=13)]),on_click=callback)
        page.add(ft.Text('bueOS',size=46),ft.Text('artifact + app hub',size=22,color='#bbbbcc'),status,
            ft.Row(wrap=True,controls=[tile('start','Serve selected artifacts','#0078d7',start),tile('stop','Release the listening port','#8040b0',stop),tile('add app','Validate a .bue package','#00856a',add_app)]))
        for key,label,value in specs:
            controls=[fields[key]]
            if key in ('image','flash_image','boot_app0','apps_dir','app','logo'):
                async def choose(e,k=key):await browse(e,k)
                controls.append(ft.Button('Browse',on_click=choose))
            page.add(ft.Row(controls))
        page.add(ft.Container(bgcolor='#262638',padding=18,content=ft.Column([
            ft.Text('delivery endpoints',size=23),
            ft.Text('/catalog • /apps/NAME.bue • /app.bue • /manifest • /firmware.bin\n/flash-image.bin • /boot_app0.bin • /usb-files.json • /boot.logo',selectable=True),
            ft.Text('Local HTTP: use an HTTPS tunnel for Internet access. Embedded tokens are extractable. SHA-256 is not a signature.\nAny nonempty binary may be served; the device checks OTA suitability. Merged images and boot_app0 are USB-only.',color='#ffc266') ])))
        async def disconnect(e):await stop(e)
        page.on_disconnect=disconnect
    ft.run(main)
