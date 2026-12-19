# XIAO Round Display Wireless Digital Spirit Level & Arduino UNO Q BLE System

[![Zephyr RTOS](https://img.shields.io/badge/RTOS-Zephyr%204.4+-7829DD?logo=zephyr&logoColor=white)](https://zephyrproject.org/)
[![LVGL](https://img.shields.io/badge/UI-LVGL%209-0EA5E9)](https://lvgl.io/)
[![MCU](https://img.shields.io/badge/Seeed%20XIAO-nRF54L15%20%7C%20nRF52840-10B981)](https://www.seeedstudio.com/)
[![Arduino UNO Q](https://img.shields.io/badge/Receiver-Arduino%20UNO%20Q%20LED%20Matrix-00979D?logo=arduino&logoColor=white)](https://www.arduino.cc/)
[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](#license)

A compact, battery-powered **Wireless Digital Spirit Level & Real-Time Sound Level Meter** built on **Seeed Studio XIAO nRF54L15 Sense / nRF52840 Sense** and the **1.28" XIAO Round Display (GC9A01 240×240)** running **Zephyr RTOS + LVGL 9**, housed in a custom 3D-printable transparent enclosure with carabiner mount.

It streams **30 Hz real-time BLE GATT telemetry** (Roll, Pitch, Sound Level, and Horizontal Lock status) to both a **Web Bluetooth PC Dashboard** and the **Arduino UNO Q onboard 13×8 Charlieplex LED Matrix** (`NC` / `OK` / `NG`).

<p align="center">
  <img src="img/unoq-BLE-matome_en_sub_640p_12s.gif" alt="Arduino UNO Q BLE & LED Matrix Live Sync Demo" width="760">
</p>

---

## Key Features

- **Fluid-Physics Digital Spirit Level**: Powered by the onboard **LSM6DS3TR-C 6-axis IMU**, featuring a smooth inertia-simulated bubble vial, calibration index lines, live `X` / `Y` angle readouts, and clear `[LEVEL OK]` / `TILTED` visual indicators.
- **360° Perimeter Audio VU Ring**: Captures live audio from the onboard **PDM Digital Microphone** on a dedicated Zephyr RTOS thread (`audio_thread`) with noise-floor gating and dynamic scaling.
- **30 Hz Real-Time BLE Telemetry**: Broadcasts compact 10-byte GATT notifications (`Roll`, `Pitch`, `Sound %`, `Level Flag`, `RMS`, `Seq`) for ultra-low-latency monitoring.
- **Arduino UNO Q 13×8 LED Matrix Integration**: Receives BLE telemetry and updates the UNO Q STM32U585 LED Matrix (`NC` → `OK` ⇄ `NG`) and onboard RGB LEDs in real time via **MessagePack RPC (`arduino-router`)**.
- **Dual-MCU Firmware Support**: Includes dedicated Zephyr projects for both **XIAO nRF54L15 Sense** and **XIAO nRF52840 Sense** (with automatic UF2 drag-and-drop flashing).
- **Custom 3D-Printable Enclosure**: Includes full parametric CAD sources (`.FCStd`, `.f3d`), `.STEP`, `.STL`, and a detailed 2D engineering drawing with snap-fit bezel, USB-C cutout, and carabiner mounting hole.

---

## Hardware Showcase & Photo Gallery

### 1. Compact Transparent Enclosure & Internal Layout

Printed in clear resin to showcase the XIAO Sense board, LiPo battery, charging indicator LED, and circular LCD while protecting all electronics.

| Front Isometric (`[LEVEL OK]`) | Rear Skeleton View (XIAO + LiPo) |
| :---: | :---: |
| <img src="img/IMG_20261114_164530.jpg" alt="Front view of clear resin case" width="420"> | <img src="img/IMG_20261114_164600.jpg" alt="Rear transparent view showing XIAO and LiPo" width="420"> |
| **Precision USB-C Port Cutout** | **USB-C Charging (Front & Back LED Glow)** |
| <img src="img/IMG_20261114_164703.jpg" alt="USB-C port cutout close-up" width="420"> | <img src="img/IMG_20261114_164733.jpg" alt="USB-C cable connected front view" width="420"> |

<p align="center">
  <img src="img/IMG_20261114_164807.jpg" alt="Rear view during USB-C charging" width="520"><br>
  <em>Rear view during USB-C charging — onboard red charging LED clearly visible through the transparent shell.</em>
</p>

---

### 2. Portable Carabiner Mount for Field Use

A built-in corner pass-through allows clipping the digital spirit level directly onto a backpack, tool bag, or lanyard.

| Carabiner Attached to Enclosure | Clipped to Backpack (Field-Ready) |
| :---: | :---: |
| <img src="img/IMG_20261114_164955.jpg" alt="Carabiner attached to clear case" width="420"> | <img src="img/IMG_20261114_165541.jpg" alt="Spirit level clipped on a backpack" width="420"> |

---

### 3. Dual-MCU Comparison & Full Ecosystem

Both **Seeed XIAO nRF52840 Sense** (white case) and **Seeed XIAO nRF54L15 Sense** (clear case) run the same LVGL 9 UI and BLE GATT protocol seamlessly alongside the **Arduino UNO Q**.

| XIAO nRF52840 (White) vs. XIAO nRF54L15 (Clear) | Complete System with Arduino UNO Q |
| :---: | :---: |
| <img src="img/IMG_20261114_173258.jpg" alt="Side by side nRF52840 and nRF54L15" width="420"> | <img src="img/IMG_20261114_174850.jpg" alt="Dual XIAO units with Arduino UNO Q" width="420"> |

---

### 4. Arduino UNO Q 13×8 LED Matrix Live Sync

| Horizontal (`OK` + Green RGB LED) | Tilted (`NG` + Red RGB LED) | Angled Overview (`OK` Synced) |
| :---: | :---: | :---: |
| <img src="img/IMG_20261115_092945.jpg" alt="Arduino UNO Q showing OK" width="280"> | <img src="img/IMG_20261115_093038.jpg" alt="Arduino UNO Q showing NG" width="280"> | <img src="img/IMG_20261115_093049.jpg" alt="Angled view of UNO Q OK state" width="280"> |

| Matrix Display | Onboard RGB LED | Condition | Meaning |
| :---: | :---: | :--- | :--- |
| **`NC`** | Red ON | BLE Disconnected / Scanning | Waiting for XIAO Spirit Level |
| **`OK`** | Green ON | BLE Connected & Horizontal (within ±5.0°) | Surface is level |
| **`NG`** | Red ON | BLE Connected & Tilted (over ±5.0°) | Surface is tilted |

---

## Animated Previews (GIFs)

| Hardware Assembly Time-Lapse | Handheld Tilt & Display Response |
| :---: | :---: |
| <img src="img/kumitate-matome_fast_720p_5fps.gif" alt="Hardware assembly GIF" width="430"> | <img src="img/power-on-matome_13-23s_5fps.gif" alt="Handheld tilt demo GIF" width="430"> |
| *Battery, XIAO Sense, Round Display & clear case assembly* | *Responsive 6-axis IMU bubble & angle tracking in hand* |

---

## Demo & Assembly Videos (YouTube 1080p)

| # | Video | Description | Watch |
| :-: | :--- | :--- | :---: |
| **1** | **Hardware Assembly** | Step-by-step assembly of the XIAO Sense, LiPo battery, 1.28" Round Display, and clear 3D-printed case. | [![Hardware Assembly](https://img.youtube.com/vi/qpNVRN6KP0g/hqdefault.jpg)](https://youtu.be/qpNVRN6KP0g)<br>[▶ Watch on YouTube](https://youtu.be/qpNVRN6KP0g) |
| **2** | **Power-On & Spirit Level Boot** | Cold boot sequence, GC9A01 display init, 6-axis IMU spirit level, and PDM sound meter on Zephyr RTOS. | [![Power-On Demo](https://img.youtube.com/vi/DOU7LL7HgWs/hqdefault.jpg)](https://youtu.be/DOU7LL7HgWs)<br>[▶ Watch on YouTube](https://youtu.be/DOU7LL7HgWs) |
| **3** | **Dual Unit Side-by-Side** | Side-by-side power-on comparison of **XIAO nRF54L15 Sense** vs. **XIAO nRF52840 Sense**. | [![Dual Power-On Demo](https://img.youtube.com/vi/GoTIrCovVl4/hqdefault.jpg)](https://youtu.be/GoTIrCovVl4)<br>[▶ Watch on YouTube](https://youtu.be/GoTIrCovVl4) |
| **4** | **30 Hz PC Web Bluetooth Dashboard** | Real-time wireless BLE telemetry streaming (Roll, Pitch, Sound Level) directly to Chrome Web Bluetooth. | [![PC BLE Dashboard](https://img.youtube.com/vi/aFEwz0tFo0w/hqdefault.jpg)](https://youtu.be/aFEwz0tFo0w)<br>[▶ Watch on YouTube](https://youtu.be/aFEwz0tFo0w) |
| **5** | **Arduino UNO Q BLE LED Matrix Sync** | End-to-end live sync between XIAO Spirit Level and Arduino UNO Q 13×8 LED Matrix (`NC` → `OK` ⇄ `NG`). | [![Arduino UNO Q Sync](https://img.youtube.com/vi/opL5BocoB-w/hqdefault.jpg)](https://youtu.be/opL5BocoB-w)<br>[▶ Watch on YouTube](https://youtu.be/opL5BocoB-w) |

---

## 3D CAD Enclosure Design & Mechanical Drawings

All printable STLs, neutral STEP assemblies, native CAD files, and 2D drawings are available in the [`model/`](./model/) directory.

| 3D Assembly & Exploded Hierarchy | Detailed 2D Mechanical Drawing |
| :---: | :---: |
| <img src="img/Square-Display-Assembly-Preview.png" alt="3D assembly and exploded preview" width="440"> | <img src="img/Square-Display-2D-Drawing.png" alt="2D mechanical drawing with dimensions" width="440"> |

### Included CAD & Print Files ([`model/`](./model/))

| File | Format | Purpose |
| :--- | :---: | :--- |
| [`Square-Display-shell-Top.stl`](./model/Square-Display-shell-Top.stl) | STL | 3D-printable top bezel / rear cover |
| [`Square-Display-shell-Bottom.stl`](./model/Square-Display-shell-Bottom.stl) | STL | 3D-printable main body housing |
| [`Square-Display-shell-Top.step`](./model/Square-Display-shell-Top.step) / [`Bottom.step`](./model/Square-Display-shell-Bottom.step) / [`Assembled.step`](./model/Square-Display-shell-Assembled.step) | STEP | Editable 3D CAD geometry |
| [`Square-Display-Case.FCStd`](./model/Square-Display-Case.FCStd) | FreeCAD | Parametric FreeCAD source |
| [`Square-Display-Case-Assembled.f3d`](./model/Square-Display-Case-Assembled.f3d) | Fusion 360 | Parametric Fusion 360 assembly |
| [`Square-Display-2D-Drawing.pdf`](./model/Square-Display-2D-Drawing.pdf) | PDF | Dimensioned 2D engineering drawing |
| [`Seeed-Round-Display.step`](./model/Seeed-Round-Display.step) & [`XIAO-nRF54L15-Sense.step`](./model/XIAO-nRF54L15-Sense.step) | STEP | Reference hardware component models |

---

## System Architecture

```text
┌─────────────────────────────────────┐         BLE GATT (30Hz Notify)        ┌─────────────────────────────────────┐
│ Seeed Studio XIAO Sense             │ ────────────────────────────────────> │ PC / Chrome Web Bluetooth Dashboard │
│ (nRF54L15 or nRF52840 + Zephyr)     │    UUID: ...-1234-56789abcdef1        │ (web_bluetooth_demo.html)           │
│  • LSM6DS3TR-C 6-Axis IMU           │    10B Struct: <hhBBhH                │  OR Standalone Python BLE Client    │
│  • PDM Digital Mic (DMIC Thread)    │                                       └──────────────────┬──────────────────┘
│  • 1.28" Round LCD (GC9A01 + LVGL9) │                                                          │ HTTP /api/matrix OR
└─────────────────────────────────────┘                                                          │ Direct Bleak on UNO Q
                                                                                                 v
┌─────────────────────────────────────┐       MessagePack RPC (Router)        ┌─────────────────────────────────────┐
│ Arduino UNO Q (STM32U585 MCU)       │ <──────────────────────────────────── │ Arduino UNO Q (Linux QRB2210)       │
│  • Onboard 13×8 Charlieplex Matrix  │      /var/run/arduino-router.sock     │  • unoq_ble_level_sync.py           │
│  • Onboard RGB LEDs (Red / Green)   │      set_state(0=NG, 1=OK, 2=NC)      │  • unoq_web_server.py               │
│  • unoq_level_receiver.ino          │                                       │  • arduino-router-cli               │
└─────────────────────────────────────┘                                       └─────────────────────────────────────┘
```

### BLE Telemetry Packet Specification (`10 bytes`, Little-Endian `<hhBBhH`)

| Offset | Type | Field | Description |
| :---: | :---: | :--- | :--- |
| `0..1` | `int16` | `roll_x10` | Roll angle in `0.1°` units (e.g., `-125` = `-12.5°`) |
| `2..3` | `int16` | `pitch_x10` | Pitch angle in `0.1°` units |
| `4` | `uint8` | `sound_lvl` | Normalized PDM microphone sound level (`0`–`100%`) |
| `5` | `uint8` | `is_level` | `1` when horizontal (`OK`), `0` when tilted (`NG`) |
| `6..7` | `int16` | `raw_rms` | Raw audio RMS value |
| `8..9` | `uint16` | `seq` | Incrementing telemetry packet sequence counter |

---

## Repository Structure

```text
.
├── README.md                          # Project overview (this document)
├── img/                               # Photos, CAD previews, 2D drawing & animated GIFs
├── model/                             # 3D printable STL, STEP, FreeCAD, Fusion 360 & PDF drawing
└── src/
    ├── xiao-round-nrf54l15/           # Zephyr RTOS firmware for Seeed XIAO nRF54L15 Sense
    │   ├── README.md                  # Detailed nRF54L15 build & architecture guide
    │   ├── CMakeLists.txt / prj.conf / app.overlay
    │   ├── src/main.c                 # LVGL 9 Spirit Level, PDM Audio thread & BLE GATT Server
    │   ├── web_bluetooth_demo.html    # Chrome Web Bluetooth real-time dashboard
    │   └── ble_receiver_demo.py       # Python Bleak CLI telemetry viewer
    ├── xiao-round-nrf52840/           # Zephyr RTOS firmware for Seeed XIAO nRF52840 Sense
    │   ├── CMakeLists.txt / prj.conf / app.overlay
    │   ├── src/main.c                 # LVGL 9 Spirit Level & BLE GATT Server (nRF52840)
    │   ├── auto_flash_uf2.py          # Automatic UF2 bootloader drag-and-drop flasher
    │   └── web_bluetooth_demo.html    # Chrome Web Bluetooth real-time dashboard
    └── xiao-round-unoq/               # Arduino UNO Q BLE & 13×8 LED Matrix integration
        ├── README.md                  # Detailed UNO Q integration & troubleshooting guide
        ├── unoq_level_receiver/
        │   └── unoq_level_receiver.ino# STM32U585 sketch (Arduino_RouterBridge + 13×8 Matrix)
        ├── unoq_ble_level_sync.py     # Standalone BLE receiver running on UNO Q Linux
        ├── unoq_web_server.py         # Local Web Bluetooth + /api/matrix RPC server on UNO Q
        ├── matrix_web_server.py       # PC-side Web Bluetooth + ADB bridge server
        ├── pc_to_unoq_ble_bridge.py   # PC-side Python Bleak + ADB bridge
        └── web_bluetooth_demo.html    # Unified Web Bluetooth dashboard with UNO Q matrix sync
```

---

## Quick Start

### 1. Build & Flash Seeed XIAO nRF54L15 Sense (Zephyr RTOS)

```bash
# Activate your Zephyr west virtual environment, then build:
west build -b xiao_nrf54l15/nrf54l15/cpuapp --shield seeed_xiao_round_display \
  ./src/xiao-round-nrf54l15 -d ./src/xiao-round-nrf54l15/build -p always

# Flash via CMSIS-DAP / SWD probe:
west flash -d ./src/xiao-round-nrf54l15/build
```
See [`src/xiao-round-nrf54l15/README.md`](./src/xiao-round-nrf54l15/README.md) for full details.

### 2. Build & Flash Seeed XIAO nRF52840 Sense (Zephyr + UF2)

```bash
west build -b xiao_ble/nrf52840/sense --shield seeed_xiao_round_display \
  ./src/xiao-round-nrf52840 -d ./src/xiao-round-nrf52840/build -p always
```
Copy `build/zephyr/zephyr.uf2` into `./src/xiao-round-nrf52840/`, double-tap the XIAO reset button, and run:
```bash
python ./src/xiao-round-nrf52840/auto_flash_uf2.py
```

### 3. Run the PC Web Bluetooth Dashboard

```bash
cd src/xiao-round-unoq
python matrix_web_server.py
```
Open Chrome and visit `http://localhost:8000/web_bluetooth_demo.html`, click **`CONNECT TO XIAO`**, and select **`XIAO-Level`**.

### 4. Run Arduino UNO Q LED Matrix Sync

1. Flash [`src/xiao-round-unoq/unoq_level_receiver/unoq_level_receiver.ino`](./src/xiao-round-unoq/unoq_level_receiver/unoq_level_receiver.ino) to the Arduino UNO Q STM32U585 core.
2. On the UNO Q Linux environment (QRB2210), run the standalone BLE receiver:
   ```bash
   python3 unoq_ble_level_sync.py
   ```
   Or launch the local Web Bluetooth server (`python3 unoq_web_server.py`) and connect via Chromium.  
   See [`src/xiao-round-unoq/README.md`](./src/xiao-round-unoq/README.md) for full setup instructions and troubleshooting.

---

## Hardware Bill of Materials (BOM)

| Component | Qty | Notes |
| :--- | :-: | :--- |
| Seeed Studio XIAO nRF54L15 Sense *(or XIAO nRF52840 Sense)* | 1 | Onboard LSM6DS3TR-C 6-axis IMU & PDM Microphone |
| Seeed Studio XIAO Round Display | 1 | 1.28" 240×240 GC9A01 circular IPS LCD + battery charger |
| 3.7V LiPo Battery (compact pouch cell) | 1 | Connects to Round Display JST / solder pads |
| Custom 3D-Printed Enclosure (`Top` + `Bottom`) | 1 set | Clear resin (SLA) or PLA/PETG (FDM) from [`model/`](./model/) |
| Mini Carabiner *(optional)* | 1 | Attaches to corner pass-through hole |
| Arduino UNO Q *(optional, for remote LED Matrix sync)* | 1 | QRB2210 Linux + STM32U585 + 13×8 Charlieplex LED Matrix |

---

## License

This project is released under the **Apache-2.0 License**.
