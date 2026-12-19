# XIAO nRF54L15 Sense + Round Display Demo

A Zephyr RTOS application demonstrating real-time sensor visualization on the **Seeed Studio XIAO nRF54L15 Sense** paired with the **Seeed Studio XIAO Round Display** (1.28-inch 240x240 circular GC9A01 LCD).

The application features:
- **Digital Bubble Inclinometer (Spirit Level)**: Driven by the onboard **LSM6DS3TR-C 6-axis IMU** accelerometer, rendering a responsive 2D bubble level with dynamic centering indicators and numeric \(X\) / \(Y\) gravitational acceleration readouts.
- **Real-Time Sound Level Meter**: Driven by the onboard **PDM Digital Microphone (DMIC)**, calculating real-time audio RMS volume on a dedicated background thread and displaying a responsive sound intensity bar and percentage.
- **LVGL 9 Circular UI**: Customized for 240x240 circular layout.

---

## Demo & Assembly Videos

| Video | Description | Watch |
| :--- | :--- | :---: |
| **1. Hardware Assembly** | Step-by-step assembly guide: Seeed XIAO Sense, LiPo battery, 1.28" Round Display, and custom 3D-printed enclosure. | [![Assembly Video](https://img.youtube.com/vi/qpNVRN6KP0g/hqdefault.jpg)](https://youtu.be/qpNVRN6KP0g)<br>[▶ YouTube (1080p)](https://youtu.be/qpNVRN6KP0g) |
| **2. Power-On & Spirit Level Demo** | Cold boot demo showing GC9A01 round display initialization, 6-axis IMU calibration, and real-time spirit level / sound meter UI in Zephyr RTOS. | [![Power-On Demo](https://img.youtube.com/vi/DOU7LL7HgWs/hqdefault.jpg)](https://youtu.be/DOU7LL7HgWs)<br>[▶ YouTube (1080p)](https://youtu.be/DOU7LL7HgWs) |
| **3. Dual Unit Comparison** | Side-by-side power-on test comparing XIAO nRF54L15 vs. XIAO nRF52840 running the digital spirit level application. | [![Dual Unit Demo](https://img.youtube.com/vi/GoTIrCovVl4/hqdefault.jpg)](https://youtu.be/GoTIrCovVl4)<br>[▶ YouTube (1080p)](https://youtu.be/GoTIrCovVl4) |
| **4. 30Hz Real-Time BLE Telemetry** | Low-latency BLE wireless data streaming (Roll, Pitch, Sound Level) from XIAO to PC Web Bluetooth dashboard and Arduino UNO Q LED Matrix. | [![BLE Telemetry Demo](https://img.youtube.com/vi/aFEwz0tFo0w/hqdefault.jpg)](https://youtu.be/aFEwz0tFo0w)<br>[▶ YouTube (1080p)](https://youtu.be/aFEwz0tFo0w) |
| **5. Arduino UNO Q BLE & LED Matrix Sync** | Real-time BLE sync between XIAO Round Display Spirit Level and Arduino UNO Q 13×8 LED Matrix (`NC` → `OK` → `NG` live tilt response). | [![Arduino UNO Q BLE Demo](https://img.youtube.com/vi/opL5BocoB-w/hqdefault.jpg)](https://youtu.be/opL5BocoB-w)<br>[▶ YouTube (1080p)](https://youtu.be/opL5BocoB-w) |

---

## Hardware Overview

| Component | Specification | Description |
| :--- | :--- | :--- |
| **MCU Board** | Seeed Studio XIAO nRF54L15 Sense | Nordic Semiconductor nRF54L15 (ARM Cortex-M33 @ 128 MHz, 1.5 MB RRAM, 256 KB RAM) |
| **Display** | Seeed Studio XIAO Round Display | 1.28" Round LCD (GC9A01 driver, 240×240 RGB565) |
| **Motion Sensor**| ST LSM6DS3TR-C | 6-axis IMU on internal I2C bus (`i2c30` @ `0x6a`), powered via `pdm-imu-pwr` (`P0.01`) |
| **Microphone** | Onboard PDM Microphone | Digital PDM microphone connected to `pdm20` (`CLK: P1.12`, `DIN: P1.13`) |
| **Backlight** | GPIO Control | Display backlight active-high control on pin D6 (`P2.08`) |

---

## Technical Highlights & Architecture

### 1. PDM Audio Capture (Dedicated Thread)
- **Zero-Latency Turnaround**: Audio blocks (50 ms, 16 kHz, 16-bit) are acquired in a dedicated Zephyr preemptive thread (`audio_thread`, priority 5). This prevents buffer starvation (`-ENOMEM` / `-12`) caused by SPI display rendering in the main thread.
- **Stereo Fallback**: Captures both left and right PDM clock edges (`PDM_CHAN_LEFT` and `PDM_CHAN_RIGHT`) and evaluates the dominant channel, ensuring compatibility regardless of hardware channel routing.
- **Noise-Floor Gating & Dynamic Gain**: Ambient room noise (\(\le 70\) RMS) is cleanly gated to 0%, while speech and applause scale smoothly up to 100%.

### 2. IMU Accelerometer Configuration
- Zephyr's `st,lsm6dsl` sensor driver starts with ODR in power-down mode (`0`) by default.
- Configured with `CONFIG_LSM6DSL_ACCEL_ODR=4` (104 Hz) and `CONFIG_LSM6DSL_ACCEL_FS=2` (\(\pm 2g\)) in `prj.conf` to guarantee continuous, autonomous accelerometer sampling from boot.

### 3. Port 2 GPIO Limitation Note
- On the nRF54L15 SoC, GPIO Port 2 (`P2.xx`) does **not** have hardware GPIOTE event generation.
- Because touch interrupt for the round display is wired to D7 (`P2.07`), edge-triggered interrupts are not supported on this pin by the `gpio_nrfx` driver. Touch input is explicitly disabled in [`app.overlay`](./app.overlay) (`status = "disabled"`).

---

## Project Structure

```text
xiao-round/
├── CMakeLists.txt        # CMake build configuration
├── prj.conf              # Project Kconfig (LVGL, Sensor, DMIC, Display, Stacks)
├── app.overlay           # Devicetree overlay (GC9A01, Backlight, Bus overrides)
├── README.md             # This documentation
└── src/
    └── main.c            # UI definition, audio thread, IMU polling loop
```

---

## Prerequisites

1. **Zephyr Development Environment**:
   - Zephyr RTOS (v4.4 or later) installed via `west`.
   - Zephyr SDK (v1.0.1 or compatible) with ARM GCC toolchain (`arm-zephyr-eabi`).
   - Python virtual environment with Zephyr dependencies activated.
2. **Debugger**:
   - CMSIS-DAP v2 debugger (e.g. Seeed Debug Probe or J-Link).

---

## Building and Flashing

### 1. Activate Environment
Open a terminal (PowerShell or Command Prompt) and activate your Zephyr virtual environment:

```cmd
cd %HOMEPATH%\zephyrproject
.venv\Scripts\activate.bat
```

### 2. Build Firmware
Run `west build` specifying the board `xiao_nrf54l15/nrf54l15/cpuapp` and the round display shield:

```bash
west build -b xiao_nrf54l15/nrf54l15/cpuapp --shield seeed_xiao_round_display <path_to_xiao-round> -d <path_to_xiao-round>/build -p always
```

*Example for local build:*
```bash
west build -b xiao_nrf54l15/nrf54l15/cpuapp --shield seeed_xiao_round_display "./src/xiao-round-unoq" -d "./src/xiao-round-unoq/build" -p always
```

### 3. Flash to Target
Connect your CMSIS-DAP debugger to the SWD pins on the XIAO nRF54L15 Sense and run:

```bash
west flash -d "./src/xiao-round-unoq/build"
```

### 4. Reset Target
If the board does not auto-restart after flashing via OpenOCD, issue a reset command:

```powershell
& "$env:USERPROFILE\zephyr-sdk-1.0.1\hosttools\openocd\bin\openocd.exe" `
  -s "$env:USERPROFILE\zephyr-sdk-1.0.1\hosttools\openocd\share\openocd\scripts" `
  -f "$env:USERPROFILE\zephyrproject\zephyr\boards\seeed\xiao_nrf54l15\support\openocd.cfg" `
  -c "init" -c "targets nrf54l.cpu" -c "reset run" -c "shutdown"
```

---

## Serial Console

Connect a serial terminal to the CMSIS-DAP Virtual COM Port at **115200 baud, 8N1**.

Example boot output:
```text
========================================
XIAO nRF54L15 Sense + Round Display Boot
========================================
Backlight enabled on D6 (P2.08)
Display device (gc9a01@0) is ready.
display_blanking_off returned 0
IMU device (lsm6ds3tr-c@6a) is ready.
UI initial render completed.
DMIC configured and started successfully.
Entering main UI loop...
DMIC audio thread started.
IMU: X=-0.21 Y=-0.53 Z=-9.19 | MIC: 0 % (RMS 39)
IMU: X=-3.03 Y=+6.72 Z=-5.85 | MIC: 42 % (RMS 364)
```

---

## Arduino UNO Q BLE & LED Matrix Integration

A complete end-to-end integration system connecting the **Seeed Studio XIAO** (Round Display Spirit Level) to the **Arduino UNO Q**'s onboard 13×8 Charlieplex LED Matrix.

### Demo Video (Live BLE Sync on Arduino UNO Q)

[![Arduino UNO Q + Seeed XIAO BLE LED Matrix Sync Demo](https://img.youtube.com/vi/opL5BocoB-w/hqdefault.jpg)](https://youtu.be/opL5BocoB-w)

**[▶ Watch on YouTube: Arduino UNO Q + Seeed XIAO Spirit Level Real-Time BLE Sync (1080p)](https://youtu.be/opL5BocoB-w)**

- **0:00 – 0:03 (`NC` → `OK`)**: Arduino UNO Q establishes a BLE connection with the XIAO Round Display spirit level; the 13×8 LED Matrix switches from **`NC`** to **`OK`** (RGB LED turns green).
- **0:03 – 0:07 (`OK` steady)**: While the spirit level rests horizontally, the LED Matrix holds **`OK`**.
- **0:07 – End (`OK` ⇄ `NG` live sync)**: As the spirit level is picked up and tilted, the LED Matrix updates in real time—showing **`OK`** when horizontal (within ±5.0°) and **`NG`** when tilted (over ±5.0°).

```
┌───────────────────────────┐         BLE GATT (30Hz)         ┌─────────────────────────────────┐
│ Seeed Studio XIAO Sense   │ ──────────────────────────────> │ PC / Chrome (Web Bluetooth)     │
│ (LSM6DS3TR-C Accel + DMIC)│                                 │ (web_bluetooth_demo.html)       │
└───────────────────────────┘                                 └────────────────┬────────────────┘
                                                                               │ HTTP GET /api/matrix?state=...
                                                                               v
┌───────────────────────────┐    MessagePack RPC via Router   ┌─────────────────────────────────┐
│ Arduino UNO Q (STM32U585) │ <────────────────────────────── │ Arduino UNO Q (Linux QRB2210)   │
│ Onboard 13x8 LED Matrix   │   (/var/run/arduino-router.sock)│ (send_cmd.py / router-cli)      │
│ [ NC ] -> [ NG ] -> [ OK ]│                                 │ (matrix_web_server.py)          │
└───────────────────────────┘                                 └─────────────────────────────────┘
```

### 1. Status Display Specifications

| State | Condition | LED Matrix Display (13×8) | Onboard RGB LED | Description |
| :---: | :--- | :---: | :---: | :--- |
| **`NC`** | BLE Disconnected / Scanning | `NC` (5×8 N + 5×8 C) | Red ON | Not connected to XIAO |
| **`NG`** | BLE Connected, but Tilted (\(> \pm 5.0^\circ\)) | `NG` (5×8 N + 5×8 G) | Red ON | Connected, but not horizontal |
| **`OK`** | BLE Connected and Level (\(\le \pm 5.0^\circ\)) | `OK` (5×8 O + 5×8 K) | Green ON | Level OK |

### 2. Technical Highlights & Troubleshooting

1. **MessagePack RPC Protocol (`arduino-router`)**:
   - The UNIX socket `/var/run/arduino-router.sock` on Arduino UNO Q's Linux environment communicates using the **MessagePack RPC protocol** (not raw ASCII bytes).
   - In the STM32 sketch ([`unoq_level_receiver.ino`](./unoq_level_receiver/unoq_level_receiver.ino)), the method is registered with `Bridge.provide("set_state", set_state)` using the `Arduino_RouterBridge` library.
   - On the Linux side, `/usr/bin/arduino-router-cli -n set_state <0|1|2>` sends native MessagePack RPC notification packets directly to the STM32.

2. **RTOS Thread-Safe LED Rendering**:
   - The Bridge RPC callback executes within Zephyr's internal Bridge thread (`upd_thread_data`), which has a limited stack (500 bytes).
   - Attempting complex matrix rendering directly inside the RPC handler can cause stack exhaustion. The sketch uses a volatile state variable (`target_state`) inside `set_state()`, safely delegating the actual matrix rendering (`matrix.draw()`) to the main `loop()` thread.

3. **Web Bluetooth GATT Connection Handling**:
   - On Windows, `gatt.connect()` can encounter race conditions during initial service discovery. The web dashboard ([`web_bluetooth_demo.html`](./web_bluetooth_demo.html)) implements a 500ms stabilization delay and a 3-attempt exponential retry loop when calling `server.getPrimaryService()`.

### 3. How to Run

#### Method A: Web Bluetooth Dashboard (Recommended)

1. Start the local bridge web server (if not already running):
   ```powershell
   python matrix_web_server.py
   ```
2. Open Google Chrome and navigate to:
   [http://localhost:8000/web_bluetooth_demo.html](http://localhost:8000/web_bluetooth_demo.html)
3. Confirm the initial state shows **`UNO Q MATRIX: [ NC ]`**.
4. Click **`CONNECT TO XIAO`** and select `XIAO-Level`.
5. Upon connection:
   - If tilted: The LED Matrix switches from **`NC`** to **`NG`**.
   - If placed horizontally (\(\pm 5.0^\circ\)): The LED Matrix displays **`OK`**!

#### Method B: Standalone Python Bridge CLI

Run the automated batch file directly without opening a web browser:
```bat
run_pc_to_unoq_bridge.bat
```
*(Executes [`pc_to_unoq_ble_bridge.py`](./pc_to_unoq_ble_bridge.py), connecting over BLE via Bleak and synchronizing live state to UNO Q via ADB).*

#### Method C: Arduino UNO Q Standalone Execution (No PC Required)

Run the full Web Bluetooth dashboard directly inside the **Arduino UNO Q (Linux QRB2210)** environment connected to a display:

1. **Enable Web Bluetooth in Chromium (Linux Requirement)**:
   - Open Chromium on UNO Q and enter `chrome://flags/#enable-web-bluetooth` in the address bar.
   - Change **Web Bluetooth** from `Default`/`Disabled` to **`Enabled`**.
   - Click the **Relaunch** button at the bottom-right to restart Chromium.

2. **Run the Dedicated UNO Q Bridge Server**:
   Open a terminal on UNO Q and execute:
   ```bash
   cd /home/arduino/Desktop/xiao-round
   # If port 8000 is occupied by a previous process:
   pkill -f "http.server"
   python3 unoq_web_server.py
   ```
   *(Uses [`unoq_web_server.py`](./unoq_web_server.py) with socket address reuse to handle both file serving and local `/api/matrix` RPC calls to `/usr/bin/arduino-router-cli`).*

3. **Connect in Chromium**:
   - Navigate to: `http://localhost:8000/web_bluetooth_demo.html`
     *(Note: Must be accessed via `http://localhost`, not `file://`, to satisfy Web Bluetooth Secure Context rules).*
   - Click **`CONNECT TO XIAO`** and select `XIAO-Level`.
   - The on-board 13×8 LED Matrix will seamlessly transition from **`NC`** to **`NG`** (tilted) and **`OK`** (level $\pm 5.0^\circ$)!

4. **Screen Capture & Recording Utility (Optional)**:
   To capture demo videos directly on the UNO Q desktop:
   ```bash
   sudo apt install -y simplescreenrecorder
   ```
   Launch via **Applications -> Multimedia -> SimpleScreenRecorder** to record the screen into an MP4 video.

---

## License

This project is released under the Apache-2.0 License.
