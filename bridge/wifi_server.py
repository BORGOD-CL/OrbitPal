"""WiFi 端点：HTTP :18787 GET /api/state + X-Token；mDNS qoder-watch.local。"""
import json
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

class StateHolder:
    def __init__(self):
        self.frame = None
        self.token = ""
        self.lock = threading.Lock()
    def set(self, frame, token):
        with self.lock:
            self.frame = frame
            self.token = token
    def get(self):
        with self.lock:
            return self.frame, self.token

def start_wifi_server(holder, port=18787):
    class H(BaseHTTPRequestHandler):
        def do_GET(self):
            if self.path != "/api/state":
                self.send_error(404); return
            frame, token = holder.get()
            if token and self.headers.get("X-Token") != token:
                self.send_error(401); return
            if frame is None:
                self.send_error(503); return
            body = json.dumps(frame, ensure_ascii=False).encode()
            self.send_response(200)
            self.send_header("Content-Type", "application/json")
            self.send_header("Content-Length", str(len(body)))
            self.end_headers()
            self.wfile.write(body)
        def log_message(self, *a): pass
    srv = ThreadingHTTPServer(("0.0.0.0", port), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    try:
        from zeroconf import Zeroconf, ServiceInfo
        import socket
        ip = socket.gethostbyname(socket.gethostname())
        zc = Zeroconf()
        zc.register_service(ServiceInfo(
            "_http._tcp.local.", "qoder-watch._http._tcp.local.",
            addresses=[socket.inet_aton(ip)], port=port, properties={"path": "/api/state"}))
    except Exception as e:
        print("mDNS register failed:", e)
    return srv
