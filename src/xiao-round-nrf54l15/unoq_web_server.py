#!/usr/bin/env python3
"""
Dedicated Web Server for Arduino UNO Q (Runs on UNO Q Linux QRB2210)
Serves web_bluetooth_demo.html and handles /api/matrix by directly
invoking /usr/bin/arduino-router-cli to update the 13x8 LED Matrix.
"""

import os
import subprocess
import urllib.parse
from http.server import HTTPServer, SimpleHTTPRequestHandler

PORT = 8000
DIRECTORY = os.path.dirname(os.path.abspath(__file__))

last_sent_state = None

def send_to_unoq(state):
    global last_sent_state
    if state == last_sent_state:
        return
    last_sent_state = state

    # 1: OK, 0: NG, 2: NC
    val = '1' if state == '1' else ('0' if state == '0' else '2')
    try:
        subprocess.run(["/usr/bin/arduino-router-cli", "-n", "set_state", val], capture_output=True, timeout=2.0)
        status_name = "OK" if val == '1' else ("NG" if val == '0' else "NC")
        print(f"[UNO Q MATRIX] -> [ {status_name} ]", flush=True)
    except Exception as e:
        print(f"[Router Error] {e}", flush=True)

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

class ReusableHTTPServer(HTTPServer):
    allow_reuse_address = True

def run():
    print("=" * 60)
    print(f" UNO Q Dedicated Web & LED Matrix Server on port {PORT}")
    print(f" Open in Chromium: http://localhost:{PORT}/web_bluetooth_demo.html")
    print("=" * 60, flush=True)
    
    # Set initial state to NC
    send_to_unoq("N")

    server = ReusableHTTPServer(("0.0.0.0", PORT), BridgeRequestHandler)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nStopping server...")
        send_to_unoq("N")

if __name__ == "__main__":
    run()
