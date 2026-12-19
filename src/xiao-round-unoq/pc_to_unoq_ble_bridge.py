"""
PC-to-Arduino UNO Q BLE & LED Matrix Bridge
Connects to Seeed XIAO nRF54L15 / nRF52840 Sense from PC via BLE,
and forwards the state to the Arduino UNO Q on-board LED MATRIX:
- Not Connected / Scanning : Shows "NC" on LED MATRIX
- Connected & LEVEL_OK     : Shows "OK" on LED MATRIX
- Connected & TILTED       : Clears LED MATRIX (OFF)
"""

import asyncio
import os
import struct
import subprocess
import time
from bleak import BleakScanner, BleakClient

CHAR_UUID = "12345678-1234-5678-1234-56789abcdef1"
ADB_PATH = os.environ.get("ADB_PATH") or os.path.expandvars(r"%LOCALAPPDATA%\Arduino15\packages\arduino\tools\adb\32.0.0\adb.exe")
TARGET_MACS = []  # Optional: add your XIAO BLE MAC address(es), e.g. ["AA:BB:CC:DD:EE:FF"]

last_state = None

def send_to_unoq_matrix(cmd_char):
    global last_state
    if cmd_char == last_state:
        return
    last_state = cmd_char

    try:
        subprocess.run(
            [ADB_PATH, "shell", "python3", "/home/arduino/send_cmd.py", cmd_char],
            capture_output=True,
            timeout=2.0
        )
    except Exception as e:
        print(f"[ADB Error] {e}")

def on_telemetry(sender, data):
    if len(data) < 10:
        return
    roll_x10, pitch_x10, sound_lvl, is_lvl, raw_rms, seq = struct.unpack("<hhBBhH", data[:10])
    roll = roll_x10 / 10.0
    pitch = pitch_x10 / 10.0
    is_ok = (is_lvl == 1)

    # Update UNO Q LED Matrix: '1' -> OK, '0' -> OFF
    send_to_unoq_matrix('1' if is_ok else '0')

    status = "★ LEVEL OK ★" if is_ok else "  TILTED   "
    matrix_str = "LED MATRIX: [ ★ OK ★ ]" if is_ok else "LED MATRIX: [ OFF ]"

    print(f"[#{seq:05d}] Roll: {roll:+5.1f}° | Pitch: {pitch:+5.1f}° | Sound: {sound_lvl:3d}% (RMS: {raw_rms:5d}) | {status} ==> {matrix_str}")

async def main():
    print("=================================================================")
    print(" PC -> XIAO BLE Receiver & Arduino UNO Q LED Matrix Controller   ")
    print("=================================================================")

    # Initial state: Not connected -> Show "NC" on UNO Q LED Matrix
    print("[1/2] Setting UNO Q LED Matrix to 'NC' (Not Connected)...")
    send_to_unoq_matrix('N')
    print("      -> LED MATRIX should now show 'NC'!")

    print("\n[2/2] Scanning for XIAO-Level over Bluetooth...")
    def match_device(d, ad):
        name = ad.local_name or d.name or ""
        addr = (d.address or "").upper()
        return ("XIAO" in name) or any(mac.upper() in addr for mac in TARGET_MACS)

    device = await BleakScanner.find_device_by_filter(match_device, timeout=12.0)

    if not device:
        print("\n[INFO] 'XIAO-Level' not found yet. Keeping 'NC' on LED MATRIX.")
        print("Note: If Chrome/Web Bluetooth is currently connected to XIAO, please disconnect it first!")
        send_to_unoq_matrix('N')
        return

    print(f"\n[FOUND] Discovered target '{device.name}' [{device.address}]!")
    print("        Connecting to GATT telemetry service...")

    async with BleakClient(device, timeout=15.0) as client:
        print("[CONNECTED] Subscribed to telemetry notifications (30Hz)!")
        print("            - Connected:          LED MATRIX shows [ NG ]")
        print("            - Horizontal (±5.0°): LED MATRIX shows [ OK ]")
        print("            - Tilted:             LED MATRIX shows [ NG ]")
        print("Press Ctrl+C to stop.\n")
        
        # Switch NC -> NG immediately upon connection
        send_to_unoq_matrix('0')
        await client.start_notify(CHAR_UUID, on_telemetry)
        try:
            while client.is_connected:
                await asyncio.sleep(1)
        except (asyncio.CancelledError, KeyboardInterrupt):
            pass
        await client.stop_notify(CHAR_UUID)

    print("\n[DISCONNECTED] Reverting LED MATRIX to 'NC'...")
    send_to_unoq_matrix('N')
    print("Exit.")

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        send_to_unoq_matrix('N')
        print("\nExit.")
