"""Local visual test of the portal with fake networks; never configures a device."""
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
import json
from urllib.parse import parse_qs

PAGE = Path(__file__).resolve().parents[1] / "firmware/components/habbit_portal/portal.html"

class Preview(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def reply(self, body, kind="text/html; charset=utf-8", status=200):
        self.send_response(status)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/config.json":
            data = {"aps": [{}, {"ssid": "Casa · 2.4 GHz", "rssi": -42, "lock": 1},
                            {"ssid": "Estudio", "rssi": -65, "lock": 1},
                            {"ssid": "Red <invitados>", "rssi": -76, "lock": 0}]}
            self.reply(json.dumps(data).encode(), "application/json")
        elif self.path == "/mobile":
            self.reply(b'<!doctype html><title>Vista movil de prueba</title><body style="margin:0;background:#283039;display:grid;place-items:center;min-height:100vh"><iframe title="Portal movil" src="/" style="width:390px;height:844px;border:0;border-radius:20px"></iframe>')
        else:
            self.reply(PAGE.read_bytes())

    def do_POST(self):
        if self.path != "/wifisave":
            self.reply(b"Not found", "text/plain", 404)
            return
        body = self.rfile.read(int(self.headers.get("Content-Length", 0))).decode()
        values = parse_qs(body, keep_blank_values=True)
        valid = bool(values.get("ssid", [""])[0]) and "psk" in values
        print("POST de prueba recibido: campos validos=" + str(valid), flush=True)
        self.reply(b"Saved. Connecting..." if valid else b"Invalid", "text/plain", 200 if valid else 400)

if __name__ == "__main__":
    print("Vista local de prueba: http://127.0.0.1:8876/mobile", flush=True)
    HTTPServer(("127.0.0.1", 8876), Preview).serve_forever()
