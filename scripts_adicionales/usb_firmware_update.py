#!/usr/bin/env python3
"""ESP32-S3 ROM USB flasher for the bueOS 4 MiB board."""
import hashlib
import pathlib
import queue
import struct
import subprocess
import sys
import tempfile
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

FLASH_SIZE = 0x400000
TABLE = 0x8000


def partitions(raw):
    rows = []
    for pos in range(0, len(raw) - 31, 32):
        entry = raw[pos:pos + 32]
        if entry[:2] == b'\xeb\xeb':
            if entry[2:16] != b'\xff' * 14 or hashlib.md5(raw[:pos]).digest() != entry[16:]:
                raise ValueError('Partition table checksum mismatch')
            break
        if entry == b'\xff' * 32:
            break
        magic, kind, sub, start, size, name, flags = struct.unpack('<HBBII16sI', entry)
        if (magic != 0x50AA or not size or start < 0x9000 or start + size > FLASH_SIZE
                or start % (0x10000 if kind == 0 else 4096) or size % 4096
                or any(start < a+s and a < start+size for _, _, a, s, _, _ in rows)):
            raise ValueError('Invalid or overlapping partition entry')
        rows.append((kind, sub, start, size, name.rstrip(b'\0').decode('ascii'), flags))
    if not rows:
        raise ValueError('No partition table at 0x8000')
    return rows


class Updater:
    def __init__(self, root):
        self.root = root
        self.events = queue.Queue()
        self.busy = False
        root.title('bueOS USB updater — ESP32-S3 (4 MiB)')
        root.protocol('WM_DELETE_WINDOW', self.close)
        ttk.Label(root, text='Close the serial monitor. Select the USB port, not a network address.').pack(padx=12, pady=6)
        self.port = ttk.Combobox(root, width=46)
        self.port.pack()
        self.buttons = []
        for label, fn in [('Refresh ports', self.refresh), ('Inspect partitions', self.inspect),
                          ('Back up full flash', self.backup), ('Write application to OTA slot 2', self.update),
                          ('Install merged image / replace layout', self.install), ('Erase all internal flash now', self.erase)]:
            button = ttk.Button(root, text=label, command=fn)
            button.pack(fill='x', padx=12, pady=2)
            self.buttons.append(button)
        self.log = tk.Text(root, width=85, height=18, state='disabled')
        self.log.pack(fill='both', expand=True, padx=12, pady=8)
        self.refresh()
        self.poll()

    def refresh(self):
        try:
            from serial.tools import list_ports
            ports = [p.device for p in list_ports.comports()]
            self.port['values'] = ports
            if not self.port.get() and ports:
                self.port.set(ports[0])
        except ImportError:
            self.events.put('Install the USB updater requirements first.\n')

    def close(self):
        if not self.busy:
            self.root.destroy()

    def poll(self):
        while not self.events.empty():
            text = self.events.get()
            if text is None:
                self.busy = False
                self.port.configure(state='normal')
                for button in self.buttons:
                    button.state(['!disabled'])
                continue
            self.log.configure(state='normal')
            self.log.insert('end', text)
            self.log.see('end')
            self.log.configure(state='disabled')
        self.root.after(100, self.poll)

    def start(self, operation):
        port = self.port.get().strip()
        if not port.startswith('/dev/'):
            messagebox.showerror('USB port', 'Select or enter a Linux /dev/ USB serial port.')
            return
        self.busy = True
        self.port.configure(state='disabled')
        for button in self.buttons:
            button.state(['disabled'])

        def run(*args, offline=False, reset=False):
            cmd = [sys.executable, '-u', '-m', 'esptool', '--chip', 'esp32s3']
            if not offline:
                cmd += ['--port', port, '--after', 'hard_reset' if reset else 'no_reset']
            with subprocess.Popen(cmd + list(args), stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, text=True, errors='replace') as proc:
                for line in proc.stdout:
                    self.events.put(line)
                if proc.wait():
                    raise RuntimeError(f'esptool {args[0]} exited with code {proc.returncode}')

        def worker():
            try:
                operation(run)
                self.events.put('Operation completed. Check the device before relying on the new firmware.\n')
            except Exception as exc:
                self.events.put(f'FAILED: {exc}. If writing or erasing started, flash may be incomplete.\n')
            finally:
                self.events.put(None)
        threading.Thread(target=worker, daemon=True).start()

    @staticmethod
    def read_layout(run, folder):
        table = pathlib.Path(folder) / 'table.bin'
        run('read_flash', hex(TABLE), '0x1000', str(table))
        return partitions(table.read_bytes())

    def inspect(self):
        def work(run):
            with tempfile.TemporaryDirectory() as folder:
                for kind, sub, offset, size, name, flags in self.read_layout(run, folder):
                    self.events.put(f'{name!r}: type {kind:#04x}/{sub:#04x}, offset {offset:#08x}, '
                                    f'{size:,} bytes, flags {flags:#x}\n')
        self.start(work)

    def backup(self):
        path = filedialog.asksaveasfilename(defaultextension='.bin')
        if path:
            def work(run):
                with tempfile.TemporaryDirectory() as folder:
                    raw = pathlib.Path(folder) / 'backup.bin'
                    run('read_flash', '0', hex(FLASH_SIZE), str(raw), reset=True)
                    data = raw.read_bytes()
                    if len(data) != FLASH_SIZE:
                        raise ValueError('Incomplete flash read')
                    pathlib.Path(path).write_bytes(data)
            self.start(work)

    def update(self):
        path = filedialog.askopenfilename(filetypes=[('Application binary', '*.bin')])
        if not path or not messagebox.askyesno('Overwrite OTA slot 2?',
                'This backs up and erases slot 2, even if it was selected to boot. Slot 1, Wi-Fi, touch calibration and files are not intentionally changed. Continue?'):
            return

        backup_path = filedialog.asksaveasfilename(title='Save previous slot 2 before erasing',
                                                   defaultextension='.bin', initialfile='app1-backup.bin')
        if not backup_path:
            return
        if pathlib.Path(path).resolve() == pathlib.Path(backup_path).resolve():
            messagebox.showerror('Backup path', 'Choose a different file from the new application.')
            return

        def work(run):
            with tempfile.TemporaryDirectory() as folder:
                data = pathlib.Path(path).read_bytes()
                if len(data) < 288 or data[0] != 0xe9 or data[24:32] == b'\xff' * 8 or data[32:36] != b'\x32\x54\xcd\xab':
                    raise ValueError('Choose an ESP-IDF/Arduino application binary, not a merged image or bootloader')
                app = pathlib.Path(folder) / 'app.bin'
                app.write_bytes(data)
                run('image_info', str(app), offline=True)
                rows = self.read_layout(run, folder)
                slots = [r for r in rows if r[:2] == (0, 0x11)]
                if len(slots) != 1 or slots[0][5] or (len(data)+4095)//4096*4096 > slots[0][3]:
                    raise ValueError('OTA slot 2 missing, ambiguous, flagged, or too small')
                offset, size = map(hex, slots[0][2:4])
                raw = pathlib.Path(folder) / 'old-slot.bin'
                run('read_flash', offset, size, str(raw))
                previous = raw.read_bytes()
                if len(previous) != slots[0][3]:
                    raise ValueError('Incomplete slot backup; nothing erased')
                with pathlib.Path(backup_path).open('xb') as backup:
                    backup.write(previous)
                    backup.flush()
                    import os
                    os.fsync(backup.fileno())
                run('erase_region', offset, size)
                run('write_flash', offset, str(app), reset=True)
        self.start(work)

    def install(self):
        path = filedialog.askopenfilename(filetypes=[('Merged flash binary', '*.bin')])
        if not path or not messagebox.askyesno('Replace firmware and layout?',
                'Use only a trusted ESP32-S3 4 MiB release image merged from address 0. '
                'This overwrites firmware and partitions and can destroy internal files. Back up first. Continue?'):
            return

        def work(run):
            data = pathlib.Path(path).read_bytes()
            if not TABLE+4096 < len(data) <= FLASH_SIZE or data[:1] != b'\xe9':
                raise ValueError('Expected a raw address-zero ESP32-S3 merged image with bootloader')
            rows = partitions(data[TABLE:TABLE+4096])
            if not any(k == 0 and sub in (0, 0x10) and data[a:a+1] == b'\xe9' for k, sub, a, *_ in rows):
                raise ValueError('Merged image has no factory or first OTA application')
            with tempfile.TemporaryDirectory() as folder:
                image = pathlib.Path(folder) / 'merged.bin'
                image.write_bytes(data)
                run('write_flash', '0x0', str(image), reset=True)
        self.start(work)

    def erase(self):
        from tkinter.simpledialog import askstring
        if askstring('Immediate full erase', 'This deletes ALL internal firmware, partitions and files now. '
                     'The device will not boot until reinstalled. Type ERASE to confirm.') == 'ERASE':
            self.start(lambda run: run('erase_flash'))


if __name__ == '__main__':
    window = tk.Tk()
    Updater(window)
    window.mainloop()
