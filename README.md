# bueOS 0.60.2-alpha “Azapa”

**Draft prerelease · Tag: `v0.60.2-alpha`**

bueOS (Bold Ultimate Elegant Operating System) is a lightweight touchscreen environment for ESP32-S3. bueOS includes first-boot setup, a Froyo/Honeycomb-inspired interface, App Hub, installable `.bue` apps and `.bueosux` themes, radio, and in-firmware recovery. This is an alpha: Spanish coverage is partial, and touch alignment, setup persistence, recovery, and update behavior still need hardware verification before publication.

## What changed since Lluta

- **Safer USB slot replacement.** The Tkinter updater uses Espressif esptool to inspect the partition table and back up the existing second app slot (`app1`, subtype `ota_1`) before erasing and replacing it. Slot-only updates leave the first slot, Wi-Fi settings, touch calibration and user files in place. Those settings live outside the application image; they are not restored from the raw slot backup. Keep backups private.
- **Standalone Gingerbread theme.** Azapa combines AOSP 2.3 framework icons and Droid Sans with bueOS-drawn raised buttons and a green-and-charcoal palette. It does not run Android widgets or APKs. In UX Studio, choose **Export Azapa Gingerbread preset**, or run `python3 src/host/ux_pack.py Azapa-Gingerbread.bueosux` from the repository root.
- **New and legacy theme packs.** Firmware accepts `.bueosux` v1–v4. It validates the staged pack before replacing the active one. Install from microSD or use **Settings → Wallpaper / UI / USB files → Start Wi-Fi package upload**. This is a local wireless upload, not remote OTA theme delivery.
- **Less work per animation frame.** Turnstile transitions reuse a pixel sampling map and an internal SRAM row buffer; the animation speed setting also applies to these transitions. Smoothness still needs a device check.

**Unchanged:** Firmware OTA keeps Lluta’s second-slot protections. The partition layout and slot sizes are unchanged, and no broad app overhaul is included. See the [Azapa notes](docs/RELEASE_AZAPA.md) and [Lluta release notes](docs/RELEASE_NOTES_LLUTA.md).

**Test status:** USB deployment succeeded on the reference board, with no crash or boot loop observed in the first eight seconds. That does not validate the Tkinter updater, OTA, theme installation, or settings retention. Keep binaries in draft until those checks pass.

## ESP32 compatibility

| Board or memory variant | Status |
| --- | --- |
| ESP32-S3 Super Mini **N4R2**: **4 MB flash, 2 MB QSPI PSRAM** | Reference hardware and the target of this project. |
| Other ESP32-S3 with 4 MB flash and 2 MB QSPI PSRAM | Untested port. Verify the pinout, exposed GPIOs, onboard peripherals and native USB before rebuilding. |
| ESP32-S3 with 8 or 16 MB flash, or a different PSRAM size/type | Untested port, not a drop-in release binary. Rebuild with the exact flash size and PSRAM interface (QSPI vs. OPI) and validate the partition layout. More flash alone does not enlarge an existing OTA slot. |
| ESP32-S3 without PSRAM, or with less than 4 MB flash | Not supported by this release configuration. |
| Original ESP32, ESP32-S2, ESP32-C3, ESP32-C6 and other non-S3 chips | Not supported by the Azapa binary. A separate port and hardware validation are required. |

Flash holds the firmware and partitions; PSRAM is working memory. They are not interchangeable. The reference project selects `min_spiffs.csv`, with nominal app slots of 1,966,080 bytes each. **The installed second slot's actual capacity is authoritative**, not the compiler's maximum-size message. Changing the partition layout requires full USB Deploy.

## Wiring the reference board

Unplug USB before wiring. GPIO numbers are chip pin labels, not header positions. Use a 3.3 V logic-compatible 240×320 ILI9341V SPI module with FT6336U touch and an integrated microSD socket.

| Part | Pin → ESP32-S3 connection (job) |
| --- | --- |
| ILI9341V display | VCC → 3V3, GND → GND, MOSI/SDI → GPIO11 (pixel data), SCK → GPIO12 (clock), CS → GPIO10 (display select), DC → GPIO9 (command/data), RST → GPIO6 (reset), LED → 3V3 (module backlight) |
| FT6336U touch | VCC → 3V3, GND → GND, SDA → GPIO4 (data), SCL → GPIO2 (clock), RST → GPIO1 (reset) |
| Integrated microSD | 3V → 3V3, GND → GND, MOSI → GPIO11 and CLK → GPIO12 (shared display bus), MISO/SDO → GPIO13 (card data back), SD_CS → GPIO5 (card select) |
| MAX98357A amplifier | VIN → 5V, GND → GND, BCLK → GPIO16 (audio clock), LRC → GPIO17 (sample timing), DIN → GPIO15 (audio data) |
| 8 Ω, 3 W speaker | Positive → amplifier SPK+, negative → amplifier SPK−. **Neither output goes to GND.** |

Check the exact module's supply rating and backlight circuit: LED → 3V3 applies to the module with onboard current control, not a bare LED. Do not feed 5 V signals into ESP32 GPIOs. Do not leave either reset tied to 3V3 when connecting its GPIO. Use a FAT32 card if available; file storage falls back to LittleFS when the card cannot mount. Use a USB supply and cable adequate for the display and audio load.

## First boot, recovery and updates

1. Back up user files before a full deployment. Open the project in Schematik, connect the reference board with a USB data cable and press **Deploy**.
2. Choose a language, calibrate touch if prompted, and finish setup. If touches miss icons, run **Settings → Developer options → Touch calibration** and check all four corners and Home icons. A Home touch offset has been reported; this release document does not claim it is fixed.
3. For recovery, use the Settings recovery entry or touch the upper-right corner during the post-initialization boot window. This recovery runs inside bueOS; it cannot repair every broken image or replace the chip's bootloader. Use full USB Deploy if neither the firmware nor recovery starts.

**Firmware updates:** Use only a matching application-only binary for OTA or the USB update helper. Updates target the second slot (`ota_1`) and preserve the first (`ota_0`). If the second slot is occupied, Continue replaces it; Cancel or the two-minute confirmation timeout leaves it unchanged. If already running from the second slot, use **Settings → Developer options → Return to first OTA slot** before retrying. Merged images, partition tables and `boot_app0.bin` are for full USB deployment only. Normal updates preserve files; the explicit Recovery **Erase ALL** option is destructive and is designed to wait for 60 seconds of successful replacement runtime. SHA-256 checks transfer integrity, not publisher authenticity.

## Python tools on Linux

Use Python 3.10 or newer. From the repository root, on Debian/Ubuntu:

```sh
sudo apt install python3-venv python3-tk
python3 -m venv .venv
. .venv/bin/activate
python -m pip install pyserial
```

| Tool | Run from the repository root | What to do next |
| --- | --- | --- |
| App Builder | `python src/host/app_builder.py` | Export a `.bue` package. Put it in the server's apps directory for App Hub, or copy it to `/apps` on microSD and use the SD app installer. `.bue` packages are interpreted data, not Python programs. |
| UX Studio | `python src/host/ui_builder.py` | Export `.bueosux` and use the device's wallpaper/UI controls to import it. See [UX packs](docs/UX_PACKS.md). |
| USB file transfer | `python src/host/usb_transfer.py` | Enable **USB file transfer** in Settings, close other serial monitors, connect in the tool and pick a file. It saves to `/files`; it does not flash firmware or install apps. |
| USB firmware updater | `python src/host/usb_firmware_update.py` | First Deploy firmware with the USB receiver. Close other serial monitors, select the board port and a matching app-only binary. No SD card is required. |
| Source export | `python src/host/export_sources.py main --out exports` | Review the result for private files and credentials before sharing. |
| Desktop/game viewer | `python src/host/remote_viewer_server.py --bind 192.168.1.10 --port 8081` | Replace the IP with your PC's LAN address. Install `mss`, `Pillow`, and `pyautogui` in the virtual environment. Keep desktop input and viewing on a trusted private LAN. See [remote viewer](docs/MJPEG_REMOTE.md) and [Luanti](docs/PC_LUANTI.md). |
| Emulator bridge | `python src/host/emulator_server.py --disk /path/to/guest.qcow2 --bind 192.168.1.10` | Follow the [QEMU setup](docs/EMULATOR.md), then connect from `Emulator.bue`. Do not expose the unauthenticated bridge or run two VMs on one writable disk. |

`app_format.py` and `honeycomb_theme.py` are shared modules. `embed_update_gif.py` is a development utility that expects the original workspace upload path, not a normal installation step.

### App Hub and OTA server

The server runs over **HTTP locally**. Use it only on a trusted private LAN. HTTP sends the token in clear text. Use an HTTPS frontend for remote access, keep the backend private, and keep `--test-pairing` disabled; the test endpoint hands out the token without authentication. Never publish a real `artifact_token.txt` or a build containing a private token. A token embedded in firmware can be extracted; this is not secure boot or signed OTA.

Generate a private token with `python -c 'import secrets; print(secrets.token_urlsafe(32))'`. Set the same 32–128-character URL-safe token privately in `include/artifact_security.h` before building and in the server's local `src/host/artifact_token.txt` (or pass `--token`). Do not commit either secret. Start the catalog first:

```sh
python src/host/artifact_server.py --apps-dir src/host/apps --port 8443
```

Set the device's server address to `http://192.168.1.10:8443` (replace the IP with your Linux PC's LAN address), then open App Hub to browse and install packages. `app_hub_server.py` is an alias for this server. To serve firmware too, stop the server and restart with a verified app-only image:

```sh
python src/host/artifact_server.py /path/to/firmware.bin \
  --version 0.60.2-alpha --apps-dir src/host/apps --port 8443
```

For a PC-side check, set `BUE_TOKEN` privately in your shell, then run:

```sh
python src/host/artifact_test_client.py http://192.168.1.10:8443 app-hub --token "$BUE_TOKEN"
```

Replace `app-hub` with `manifest` to check the firmware manifest. The client authenticates to `/handshake` before requesting the catalog or manifest. The handshake echoes the supplied token **after** authentication; it does not issue a new credential. GUI alternatives are `--compat-gui`, `--legacy-gui`, and `--gui` (the last uses `src/host/requirements-server.txt`). See [server security](docs/NGROK_SECURITY.md) before configuring any remote access.
