# HyLighter V3

Firmware for the HyLighter, a 10-channel LED light built on an ESP32. Control it from a phone over Wi-Fi (Art-Net) or with a wired DMX controller.

- 10 LED color channels from Royal Blue to Infrared, with 16-bit PWM at 1.2 kHz
- Art-Net over Wi-Fi (universe 0) and wired DMX input
- Joins your Wi-Fi by itself and picks its own fixed IP address
- Safety limit on the total LED power
- OLED screen showing the unit's IP address and number
- Web pages for settings and firmware updates over Wi-Fi

## Hardware

| Function | ESP32 GPIO |
|---|---|
| LED channels 1–10 | 32, 22, 33, 21, 25, 19, 26, 17, 27, 16 |
| OLED SDA / SCL (SSD1306 128×64, I²C 0x3C) | 4 / 15 |
| DMX data in | 14 |
| DMX direction (RS-485) | 12 |

Power the OLED from 3V3, not 5V.

## Channels

Each HyLighter uses 11 channels on Art-Net universe 0 (or wired DMX):

| Channel | Function | GPIO |
|---|---|---|
| CH 1 | Overall brightness | — |
| CH 2 | Royal Blue | 32 |
| CH 3 | Blue | 22 |
| CH 4 | Cyan | 33 |
| CH 5 | Green | 21 |
| CH 6 | Lime Green | 25 |
| CH 7 | Amber | 19 |
| CH 8 | Red Orange | 26 |
| CH 9 | Red | 17 |
| CH 10 | Photo Red | 27 |
| CH 11 | Infrared (invisible) | 16 |

The colors depend on how the driver board is wired, so check each channel on the bench.

## Build and upload

### 1. Arduino IDE and ESP32 core

1. Install Arduino IDE 2.x.
2. In **Settings → Additional boards manager URLs**, add:
   `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
3. In **Boards Manager**, install **esp32 by Espressif Systems version 2.0.17**. Version 3.x does not work: the code uses `ledcSetup()` and `ledcAttachPin()`, which 3.x removed.

### 2. Get the code

The Arduino IDE needs the folder name to match `hylighter.ino`, so clone it into a folder named `hylighter`:

```bash
git clone https://github.com/nng-thienphu/hylighter-v3.git hylighter
```

### 3. Libraries

Everything needed is in `library/`. Install each zip with **Sketch → Include Library → Add .ZIP Library…**:

| Zip | Used for |
|---|---|
| `PageBuilder-master.zip` | Needed by AutoConnect |
| `ArduinoJson-7.x.zip` | AutoConnect pages |
| `esp8266-oled-ssd1306-master.zip` | OLED screen |
| `LXESP32DMX-main.zip` | Wired DMX input |
| `ArtnetnodeWifi-master.zip` | Art-Net over Wi-Fi |

AutoConnect 1.4.2 is already unzipped in `library/AutoConnect-master/`. Copy that folder into your Arduino libraries folder (`~/Documents/Arduino/libraries/` on macOS, `Documents\Arduino\libraries\` on Windows), rename it to `AutoConnect`, and restart the IDE.

You don't need `esp-idf-2.0-master.zip`.

### 4. Wi-Fi name and password

Copy `src/config/secrets.example.h` to `src/config/secrets.h` and fill in your network:

```cpp
#define WIFI_SSID     "YourNetwork"
#define WIFI_PASSWORD "YourPassword"
```

`secrets.h` is in `.gitignore`, so your password stays out of git. Without `secrets.h`, or with `WIFI_SSID` left empty, the unit uses the phone setup page instead (see [Wi-Fi](#wi-fi)).

### 5. Upload

| Tools setting | Value |
|---|---|
| Board | ESP32 Dev Module |
| Partition Scheme | Default 4MB with spiffs |
| Erase All Flash Before Sketch Upload | **Disabled**: keeps the unit's number and saved Wi-Fi |

- Unplug any wired DMX hardware before uploading. It drives GPIO12, which can stop the ESP32 from booting.
- If the upload hangs at `Connecting...`, hold the **BOOT** button until the percentage starts.
- Every unit gets the same code. You don't change anything per unit.

To build from the command line with `arduino-cli` instead, use the `Makefile`:

```bash
make upload PORT=/dev/cu.usbserial-XXXX
make monitor PORT=/dev/cu.usbserial-XXXX
```

## Wi-Fi

### Network requirements

- 2.4 GHz (the ESP32 can't see 5 GHz networks)
- WPA2 password login (enterprise or "click to accept" networks don't work)
- Client / AP isolation turned off, so the phone can reach the units
- DHCP on, with a subnet mask of 255.255.255.0

### How a unit connects

- **With `WIFI_SSID` set:** the unit joins that network by itself at power-on. If the network isn't found within 30 seconds, the screen shows `No Wi-Fi`, and the unit restarts and tries again until it connects.
- **With `WIFI_SSID` empty:** if no saved network is found, the unit starts its own setup network, `HyLighter_new` (or `HyLighter_<number>` once it has a number), password `12345678`. Join it from a phone, open `http://172.217.28.1/_ac`, choose **Configure new AP**, pick your network and enter its password.

## IP addresses and unit numbers

Each unit picks its own fixed IP address, so every unit runs the same firmware:

1. On its first start, the unit joins the Wi-Fi and asks the network which addresses from `.201` to `.250` are in use.
2. It takes the first free one, saves it, and restarts.
3. From then on, it always uses that address.

The unit number is the last part of the IP minus 200:

| Unit | IP address | Art-Net name |
|---|---|---|
| #1 | 192.168.0.201 | ESP32 Art-Net 1 |
| #2 | 192.168.0.202 | ESP32 Art-Net 2 |
| #3 | 192.168.0.203 | ESP32 Art-Net 3 |

The first three parts come from your network. On a 192.168.1.x network, unit #1 is 192.168.1.201.

**Rules when adding units:**

- Power on new units **one at a time**. Wait until the screen shows `HyLighter #…` before powering the next one.
- Keep the units that already have a number **switched on** while a new unit starts for the first time. A unit can't see an address that belongs to a unit that's switched off.
- Make sure the router's DHCP range doesn't include `.201`–`.250` (for example, use `.100`–`.199`).

**When the number changes:**

- The number stays through power-off and firmware uploads.
- If the unit joins a network with a **different name**, it picks a new number on that network.
- Uploading with **Erase All Flash** enabled clears the number (and the saved Wi-Fi).

Settings in `src/config/config.cpp`:

| Setting | Default | Meaning |
|---|---|---|
| `useStaticIP` | `true` | `false` = use addresses from the router (DHCP) instead |
| `staticIpFirst` / `staticIpLast` | `201` / `250` | Range of addresses the units pick from |

## Controlling it from a phone

Any Art-Net app that can send to an IP address works. With the **OSRAM DMX Wi-Fi Controller** app (iOS):

1. Connect the phone to the same Wi-Fi as the units.
2. In **Settings**, tap **Poll DMX Nodes**.
3. Under **IP Address of DMX**, pick a unit, for example `192.168.0.201 ESP32 Art-Net 1`. You can also type the IP directly.
4. Set **# Channels** to `11` and tap **Set # CH**. Leave Sub-Net and Universe at `0`.
5. In **Channels**, raise **CH 1** (brightness) first, then the colors.

To control another unit, pick its IP in step 3. To control all units at once, send to the broadcast address, for example `192.168.0.255`.

On iPhone, the app needs **Settings → Privacy & Security → Local Network** turned on.

## Brightness and power limit

For each color, the output is **CH 1 × color**:

| Dimming mode | Formula | |
|---|---|---|
| 1 (default) | linear | 100 / 255 on both sliders ≈ 15% |
| 2 | squared | finer control at low levels |

Change the mode at `http://<IP>/param`. It resets to 1 on reboot.

**Total power limit:** all 10 channels together may use at most `maxTotalPower` (10% by default) of their combined full power at any moment. One color alone can reach 100%. When several colors are on, all of them are scaled down evenly:

| Colors at full (CH 1 = 255) | Each color gets |
|---|---|
| 1 | 100% |
| 2 | 50% |
| 10 | 10% |

There is also a current limiter that scales everything down above an estimated 1.5 A. The estimate uses 0.033 A per LED string (`hylighter.ino`). Check that value against your hardware before raising `maxTotalPower`.

## OLED screen

| When | Screen |
|---|---|
| Power-on | `HyLighter V3 1.0.4` |
| First start | `Finding free IP...` → `Got #1 192.168.0.201`, then a restart |
| Connected | `Wi-Fi: 192.168.0.201` and `HyLighter #1` |
| Network not found | `No Wi-Fi: <name>` / `Retry in 10 s` |
| Running | max lag, lag, limiter %, and the 10 output values |

## Web pages

Open these in a browser on the same network:

| Address | What it is |
|---|---|
| `http://<IP>/_ac` | Wi-Fi status and settings |
| `http://<IP>/param` | Dimming mode |
| `http://<IP>/update` | Firmware update over Wi-Fi (upload a `.bin` from **Sketch → Export Compiled Binary**) |

## Project layout

```
hylighter.ino              setup(), loop(), PWM output, dimming, power limit
src/config/                pins, settings, Wi-Fi name/password (secrets.h)
src/wifi_service/          Wi-Fi, IP address and unit number, web pages
src/dmx_app/               Art-Net receive
test/                      test stubs (enable with #define RUN_TESTS)
library/                   third-party libraries
Makefile                   arduino-cli build
```

## Known limitations

- Wired DMX only works after the unit has connected to Wi-Fi.
- The mDNS name `esp-webupdate.local` is the same on every unit. Use IP addresses when you have more than one.
- Two new units that start at the same moment can pick the same address.

## Third-party libraries

The libraries in `library/` keep their own licenses: AutoConnect, PageBuilder, ArduinoJson, ArtnetnodeWifi, LXESP32DMX and esp8266-oled-ssd1306.
