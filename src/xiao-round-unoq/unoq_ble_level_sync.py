#!/usr/bin/env python3
"""
Arduino UNO Q BLE & LED Matrix Bridge for XIAO-Level
Target: Arduino UNO Q (Linux QRB2210 + STM32U585)

Connects to Seeed XIAO nRF54L15 / nRF52840 Sense over BLE.
- Not Connected / Scanning: Shows "NC" on LED MATRIX
- Connected & LEVEL_OK:     Shows "OK" on LED MATRIX
- Connected & TILTED:       Shows "NG" on LED MATRIX
"""

import asyncio
import struct
import subprocess
import sys
import time
from bleak import BleakScanner, BleakClient

CHAR_UUID = "12345678-1234-5678-1234-56789abcdef1"
TARGET_MACS = []  # Optional: add your XIAO BLE MAC address(es), e.g. ["AA:BB:CC:DD:EE:FF"]

last_state = None

def send_matrix_cmd(cmd_char):
    global last_state
    if cmd_char == last_state:
        return
    last_state = cmd_char

    val = '1' if cmd_char == '1' else ('0' if cmd_char == '0' else '2')
    try:
        subprocess.run(["/usr/bin/arduino-router-cli", "-n", "set_state", val], capture_output=True)
    except Exception as e:
        print(f"[Matrix Bridge] CLI error: {e}", flush=True)

def on_telemetry(sender, data):
    if len(data) < 10:
        return
    roll_x10, pitch_x10, sound_lvl, is_lvl, raw_rms, seq = struct.unpack("<hhBBhH", data[:10])
    roll = roll_x10 / 10.0
    pitch = pitch_x10 / 10.0
    is_ok = (is_lvl == 1)

    # Send command to STM32: '1' = OK, '0' = NG
    send_matrix_cmd('1' if is_ok else '0')

    status = "★ LEVEL OK ★" if is_ok else "  TILTED   "
    matrix_str = "LED MATRIX: [ ★ OK ★ ]" if is_ok else "LED MATRIX: [ NG ]"

    print(f"[#{seq:05d}] Roll: {roll:+5.1f}° | Pitch: {pitch:+5.1f}° | Sound: {sound_lvl:3d}% (RMS: {raw_rms:5d}) | {status} ==> {matrix_str}", flush=True)

async def run_client():
    # Initial state: Not connected -> Show "NC"
    send_matrix_cmd('N')

    while True:
        try:
            print("\n[BLE] Scanning for 'XIAO-Level' (LED MATRIX shows 'NC')...", flush=True)
            send_matrix_cmd('N')

            def match_device(d, ad):
                name = ad.local_name or d.name or ""
                addr = (d.address or "").upper()
                return ("XIAO" in name) or any(mac.upper() in addr for mac in TARGET_MACS)

            device = await BleakScanner.find_device_by_filter(match_device, timeout=8.0)

            if not device:
                print("[BLE] 'XIAO-Level' not found in scan. Retrying in 1s...", flush=True)
                await asyncio.sleep(1)
                continue

            print(f"[BLE] Discovered target '{device.name}' [{device.address}]! Connecting...", flush=True)
            async with BleakClient(device, timeout=15.0) as client:
                print("[BLE] Connected! Subscribing to telemetry notifications...", flush=True)
                send_matrix_cmd('0') # Initially set to NG until first packet
                await client.start_notify(CHAR_UUID, on_telemetry)

                while client.is_connected:
                    await asyncio.sleep(1)

                print("[BLE] Disconnected from XIAO.", flush=True)

        except Exception as e:
            print(f"[BLE] Error: {e}", flush=True)

        send_matrix_cmd('N')
        await asyncio.sleep(2)

if __name__ == "__main__":
    print("=======================================================", flush=True)
    print(" Arduino UNO Q: XIAO-Level BLE & LED MATRIX Receiver   ", flush=True)
    print("=======================================================", flush=True)
    try:
        asyncio.run(run_client())
    except KeyboardInterrupt:
        print("\nExiting...", flush=True)
        send_matrix_cmd('N')
