# Opens the setup page on the computer, without the device: python3 web/preview.py, then http://localhost:8000
# The settings are the ones of example.json and go back to them at the next start.
import json
import sys
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path

from embed import read_page

FOLDER = Path(__file__).parent
device = json.loads((FOLDER / "example.json").read_text("utf-8"))


class Handler(BaseHTTPRequestHandler):
    def reply(self, code, kind, text):
        data = text.encode("utf-8")
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(data)))
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        if self.path == "/api/settings":
            self.reply(200, "application/json", json.dumps(device))
        elif self.path == "/":
            self.reply(200, "text/html; charset=utf-8", read_page(FOLDER))
        else:
            self.reply(404, "text/plain", "Not found")

    def do_POST(self):
        body = self.rfile.read(int(self.headers["Content-Length"]))
        if self.path.startswith("/api/settings"):
            device["settings"] = json.loads(body)
        self.reply(200, "text/plain", "OK")


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8000
    print(f"http://localhost:{port}")
    HTTPServer(("localhost", port), Handler).serve_forever()
