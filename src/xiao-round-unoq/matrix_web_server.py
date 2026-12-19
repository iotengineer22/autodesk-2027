import os
import subprocess
import urllib.parse
from http.server import HTTPServer, SimpleHTTPRequestHandler

PORT = 8000
DIRECTORY = os.path.dirname(os.path.abspath(__file__))
ADB_PATH = os.environ.get("ADB_PATH") or os.path.expandvars(r"%LOCALAPPDATA%\Arduino15\packages\arduino\tools\adb\32.0.0\adb.exe")

last_sent_state = None

def send_to_unoq(state):
    global last_sent_state
    if state == last_sent_state:
        return
    last_sent_state = state

    cmd_char = '1' if state == '1' else ('0' if state == '0' else 'N')
    try:
        subprocess.run(
            [ADB_PATH, "shell", "python3", "/home/arduino/send_cmd.py", cmd_char],
            capture_output=True,
            timeout=1.5
        )
        print(f"[UNO Q MATRIX] Sent state: '{cmd_char}'", flush=True)
    except Exception as e:
        print(f"[ADB Error] {e}", flush=True)

class BridgeRequestHandler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=DIRECTORY, **kwargs)

    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path == "/api/matrix":
            qs = urllib.parse.parse_qs(parsed.query)
            state = qs.get("state", ["N"])[0]
            send_to_unoq(state)

            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Access-Control-Allow-Origin", "*")
            self.end_headers()
            self.wfile.write(b'{"status":"ok"}')
        else:
            super().do_GET()

def run():
    print(f"Starting Matrix Web Bridge on http://localhost:{PORT}/web_bluetooth_demo.html")
    server = HTTPServer(("0.0.0.0", PORT), BridgeRequestHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopping server...")
        send_to_unoq("N")

if __name__ == "__main__":
    run()
