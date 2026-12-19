"""
XIAO-Level BLE Telemetry Receiver Demo (Python / Bleak)
Connects to XIAO nRF54L15 / nRF52840 Sense over BLE and prints real-time telemetry.
Emulates the Arduino UNO Q LED Matrix LEVEL_OK display behavior.
"""
import asyncio
import struct
from bleak import BleakScanner, BleakClient

CHAR_UUID = "12345678-1234-5678-1234-56789abcdef1"

MATRIX_OK_ART = """
[UNO Q LED MATRIX: OK]
 .■■■. .■...■.
 ■...■ .■..■..
 ■...■ .■.■...
 ■...■ .■■....
 ■...■ .■■....
 ■...■ .■.■...
 ■...■ .■..■..
 .■■■. .■...■.
"""

last_level_state = None

def on_notification(sender, data):
    global last_level_state
    roll_x10, pitch_x10, sound_lvl, is_lvl, raw_rms, seq = struct.unpack("<hhBBhH", data)
    roll = roll_x10 / 10.0
    pitch = pitch_x10 / 10.0
    is_ok = (is_lvl == 1)

    status_str = "★ LEVEL OK ★" if is_ok else "  TILTED   "
    matrix_str = "LED: [ OK ]" if is_ok else "LED: [ OFF ]"

    print(f"[#{seq:05d}] Roll: {roll:+5.1f}° | Pitch: {pitch:+5.1f}° | Sound: {sound_lvl:3d}% (RMS: {raw_rms:5d}) | {status_str} | {matrix_str}")

    if is_lvl != last_level_state:
        last_level_state = is_lvl
        if is_ok:
            print(MATRIX_OK_ART)

async def main():
    print("Searching for 'XIAO-Level'...")
    device = await BleakScanner.find_device_by_filter(
        lambda d, ad: (ad.local_name == "XIAO-Level" or d.name == "XIAO-Level"),
        timeout=10.0
    )
    if not device:
        print("Device 'XIAO-Level' not found.")
        return

    print(f"Connecting to {device.name} [{device.address}]...")
    async with BleakClient(device) as client:
        print("Connected! Subscribing to telemetry notifications (Press Ctrl+C to stop)...")
        await client.start_notify(CHAR_UUID, on_notification)
        try:
            while True:
                await asyncio.sleep(1)
        except (asyncio.CancelledError, KeyboardInterrupt):
            pass
        await client.stop_notify(CHAR_UUID)
        print("\nDisconnected.")

if __name__ == "__main__":
    try:
        asyncio.run(main())
    except KeyboardInterrupt:
        print("\nExit.")
