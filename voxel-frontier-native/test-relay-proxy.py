"""Local-only game transport fixture. No external destinations or logged tokens."""
from http.server import ThreadingHTTPServer, BaseHTTPRequestHandler
import http.client
import json
import os
import threading
from time import sleep, monotonic

lock = threading.Lock()
ticks = 0
saved_profile = None
last_active = None
tick_delay = float(os.environ.get("VF_PROXY_TICK_DELAY", ".20"))
input_delay = float(os.environ.get("VF_PROXY_INPUT_DELAY", ".12"))

class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *_):
        pass

    def do_GET(self):
        self.access()

    def do_POST(self):
        self.access()

    def access(self):
        global ticks, saved_profile, last_active
        raw = self.rfile.read(int(self.headers.get("Content-Length", 0)))
        auth = self.headers.get("Authorization")
        body = json.loads(raw) if raw else {}
        inject = False
        with lock:
            if self.path == "/api/tick":
                ticks += 1
                inject = ticks == 5
        if inject:
            self.end(401, b'{"error":"local fixture: temporary profile rejection"}')
            return
        if self.path in {"/api/tick", "/api/input"}:
            sleep(input_delay if self.path == "/api/input" else tick_delay)
        if self.path == "/api/input":
            controls = body.get("input", {})
            active = bool(controls.get("forward") or controls.get("strafe") or body.get("tools",{}).get("attack"))
            with lock:
                if active:
                    current = monotonic()
                    if last_active is not None:
                        print("active input gap %.0f ms" % ((current-last_active)*1000), flush=True)
                    last_active = current
                else:
                    last_active = None
        host = http.client.HTTPConnection("127.0.0.1", 38293, timeout=5)
        try:
            heads = {}
            if raw:
                heads["Content-Type"] = "application/json"
            if auth:
                heads["Authorization"] = auth
            host.request(self.command, self.path, raw or None, heads)
            response = host.getresponse()
            data = response.read()
            if self.path == "/api/join" and response.status == 200:
                profile = json.loads(data)["token"]
                with lock:
                    if body.get("resume"):
                        assert body["token"] == profile == saved_profile
                        print("Fixture observed resume for original profile.", flush=True)
                    else:
                        assert saved_profile is None, "resume created a duplicate profile"
                        saved_profile = profile
            self.end(response.status, data)
        finally:
            host.close()

    def end(self, code, data):
        self.send_response(code)
        self.send_header("Content-Type", "application/json")
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Connection", "close")
        self.end_headers()
        try:
            self.wfile.write(data)
        except (BrokenPipeError, ConnectionResetError):
            pass

ThreadingHTTPServer(("127.0.0.1", 38294), Handler).serve_forever()
