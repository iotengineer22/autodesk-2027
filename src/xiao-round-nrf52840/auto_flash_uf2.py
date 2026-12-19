"""
Auto-flasher for XIAO nRF52840 Sense UF2 bootloader
Watches for new removable drive and copies zephyr.uf2 automatically.
"""
import os
import sys
import time
import shutil
import string

SRC_UF2 = os.path.join(os.path.dirname(os.path.abspath(__file__)), "zephyr.uf2")

def get_drives():
    drives = []
    for l in string.ascii_uppercase:
        d = f"{l}:\\"
        if os.path.exists(d):
            drives.append(d)
    return drives

initial_drives = set(get_drives())
print(f"Initial drives: {initial_drives}")
print("Waiting for XIAO nRF52840 UF2 drive to appear (press reset twice)...")

timeout = 60
start = time.time()

while time.time() - start < timeout:
    current_drives = set(get_drives())
    new_drives = current_drives - initial_drives
    if new_drives:
        drive = list(new_drives)[0]
        print(f"Detected new drive: {drive}")
        time.sleep(0.5)
        
        info_file = os.path.join(drive, "INFO_UF2.TXT")
        target_path = os.path.join(drive, "zephyr.uf2")
        print(f"Copying {SRC_UF2} -> {target_path} ...")
        try:
            shutil.copy2(SRC_UF2, target_path)
            print("SUCCESS: zephyr.uf2 copied successfully!")
            print("XIAO nRF52840 will now automatically reboot and run the firmware.")
            sys.exit(0)
        except Exception as e:
            print(f"Error copying: {e}")
            sys.exit(1)
            
    time.sleep(0.5)

print("Timeout waiting for UF2 drive.")
