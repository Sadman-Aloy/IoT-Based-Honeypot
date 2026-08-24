# ESP32 TFT Honeypot

A self-contained network honeypot built on a single ESP32 board with an integrated 3.5" TFT display. It emulates five commonly targeted network services, logs every connection and credential attempt to a microSD card, and shows the captured activity live on both the onboard screen and a web dashboard.

Built as a university project (IUB, CSE) to demonstrate low-cost, standalone intrusion detection without a server, cloud account, or ongoing subscription.

**Defensive / research use only.** Run this only on a network you own or have explicit permission to test on. The decoy HTTP login page must never be placed anywhere a real user could mistake it for a genuine login.

---

## What it does

A honeypot is a device with no legitimate reason to be touched. Nothing on a real network should ever try to log into it, so any connection it receives is inherently suspicious. This project exposes five decoy surfaces that mimic a vulnerable IoT device (like a cheap DVR or router), records everything an attacker does, and gives you two ways to watch it happen in real time.

**Emulated services:**

| Service | Port | Behavior |
|---|---|---|
| Telnet | 23 | Fake login prompt. After 2 failed logins, drops the client into a scripted fake BusyBox shell that logs every command typed, including malware download attempts. |
| SSH | 22 | Sends a realistic OpenSSH banner, captures the connecting client's identification string, then closes. |
| FTP | 21 | Accepts `USER`/`PASS` and logs every credential pair attempted. |
| HTTP | 80 | Serves a fake router/device login page and logs the requested path plus any submitted credentials. |
| ICMP | — | Hooks the network stack directly to detect ping sweeps, which carry no data a normal TCP server could see. |

**Detection:** every connecting IP is tracked by which services it has touched. An IP that hits 3 or more distinct services is automatically flagged as a port scan.

**Storage:** all logs go to a microSD card only — internal flash is never written to, so the device's limited write-cycle flash isn't worn down and the card can be pulled and read on any computer. If no card is inserted, the device still detects and displays activity, it just doesn't persist anything, and says so clearly on screen.

**Two live dashboards, one source of truth:** the onboard TFT shows real-time counters and a scrolling color-coded event log; a web dashboard served by the device itself on a separate admin port mirrors the same data in any browser on the network, with filtering, search, and log download/clear.

---

## Hardware

**Board:** ESP32-3248S035R — an all-in-one 3.5" 480×320 resistive touch TFT with an ESP32 dual-core microcontroller and a microSD slot on a dedicated SPI bus, all on one PCB. No external wiring required.

| Function | Pins | Bus | Notes |
|---|---|---|---|
| TFT Display | CS=15, DC=2, RST=–1, SCK=14, MOSI=13, MISO=12 | HSPI | Driver is **ST7796**, not the more common ILI9341 |
| microSD Card | CS=5, SCK=18, MOSI=23, MISO=19 | VSPI | Separate bus from the display, so writes and redraws never contend |
| TFT Backlight | GPIO 27 | — | Different pin than the smaller 2.8" CYD reference board |

**Power:** 5V/2A USB-C adapter. A weaker supply or charge-only cable can brown out the board during WiFi association, which looks identical to a credential/connection failure.

**Storage:** microSD card, FAT32 formatted. Cards ≤32GB (SDHC) ship FAT32 by default; 64GB+ cards (SDXC) ship exFAT and must be reformatted, since the ESP32's SD library doesn't read exFAT.

---

## Repository contents

```
esp32_honeypot/
  esp32_honeypot.ino       Main firmware (Arduino sketch)
wifi_diag/
  wifi_diag.ino            Standalone WiFi diagnostic (scan + connect + disconnect-reason reporting)
Setup_User_Setup_3248S035.h  TFT_eSPI User_Setup.h contents for this exact board
ESP32_Honeypot_Build_Guide.md  Full wiring/setup/troubleshooting guide
```

---

## Getting started

### 1. Install the Arduino environment
- Arduino IDE 2.x
- Board support: **esp32 by Espressif Systems** via Boards Manager (`https://espressif.github.io/arduino-esp32/package_esp32_index.json` as an additional board URL)
- Library: **TFT_eSPI by Bodmer**
- Board settings: ESP32 Dev Module, Partition Scheme **Default 4MB with spiffs**, Upload Speed 921600

### 2. Configure the display driver
This board uses ST7796 with the backlight on GPIO 27 — a config for the more common ILI9341-based boards will produce a black screen. Copy the contents of `Setup_User_Setup_3248S035.h` over the **entire contents** of `TFT_eSPI/User_Setup.h` in your Arduino libraries folder, leave `User_Setup_Select.h` untouched, then fully close and reopen the IDE before building (it caches library compiles).

Full details, including how to verify the config actually took effect, are in `ESP32_Honeypot_Build_Guide.md`.

### 3. Configure the sketch
Open `esp32_honeypot/esp32_honeypot.ino` and edit the settings block near the top:

```cpp
static const char *WIFI_SSID = "YOUR_WIFI_NAME";
static const char *WIFI_PASS = "YOUR_WIFI_PASSWORD";
static const char *FAKE_HOST = "DVR-CAM-04";       // identity the honeypot presents
static const char *ADMIN_KEY = "change-this-key";  // change this before using
static const long GMT_OFFSET_SEC = 6 * 3600;       // adjust for your timezone
```

### 4. Format and insert a microSD card
FAT32, inserted before power-on. The device will boot and detect activity without a card, but nothing will be saved and both dashboards will show a clear warning until one is present.

### 5. Flash and run
Upload the sketch, open Serial Monitor at 115200 to confirm boot status, then find the device's IP address on the onboard status bar.

---

## Using it

**Onboard dashboard:** just look at the screen. Five service tiles, aggregate stats (hits, unique IPs, credentials, payloads, scans), and a scrolling log underneath.

**Web dashboard:** from any device on the same network,

```
http://<esp-ip>:8080/?key=<your-admin-key>
```

Never port-forward port 8080 — it exposes captured credentials and the log-clear function. Port 80 (the decoy) is the only port meant to be exposed to untrusted traffic, and only on a network you're authorized to expose it on.

**Admin endpoints** (all require `?key=<ADMIN_KEY>`):

| Path | Purpose |
|---|---|
| `/` | Dashboard page |
| `/api` | JSON counters and per-IP table, polled every 3s by the page |
| `/tail` | Recent log as raw TSV text |
| `/raw` | Full log, for download |
| `/clear` | Wipes the log and resets all counters |

---

## Log format

Tab-separated, one line per event, written to `/honeypot.log` on the SD card:

```
2026-08-09 10:37:28    HTTP    192.168.0.227    CREDS admin / 123456
2026-08-09 10:26:40    PING    192.168.0.227    icmp echo request
0000-00-00 00:00:00    SYS     192.168.0.121    armed boot #3
```

Drops straight into a spreadsheet or `pandas.read_csv(..., sep='\t')` for analysis. Counters and the tracked-IP table are separately serialized to `/state.bin` and restored automatically on boot, so a power cycle doesn't reset the dashboard to zero.

---

## Known limitations

- Single active session per service (Telnet/FTP) — not built for high concurrency
- The admin dashboard key is a URL parameter, adequate for a trusted LAN but not real authentication
- FAT32's 4GB-per-file limit is a non-issue at this logging rate but worth knowing
- Test data referenced in the accompanying paper reflects controlled team testing on a LAN, not live internet-facing attack traffic
- It is a sensor, not a defense — it does not block or restrict any connection; enforcement would require a capable router/firewall acting on its output

---

## Documentation

- `ESP32_Honeypot_Build_Guide.md` — wiring, TFT_eSPI setup, WiFi troubleshooting, testing commands
- `honeypot_paper.tex` — full project writeup (IEEE conference format)

## License / disclaimer

Educational and defensive-research project. No warranty. The authors are not responsible for misuse. Do not expose this device to networks you do not own or have explicit authorization to test.
