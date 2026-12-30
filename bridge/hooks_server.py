"""接收 Qoder hooks 事件，仅绑定 127.0.0.1。"""
import json,re
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

def start_hooks_server(hooks, port=18788):
    class H(BaseHTTPRequestHandler):
        def do_POST(self):
            if self.path != "/event":
                self.send_error(404); return
            try:
                n = int(self.headers.get("Content-Length", 0))
                if not 0<n<=512:raise ValueError('length')
                data=json.loads(self.rfile.read(n))
                slot=data.get("slot")
                if slot is not None and (not isinstance(slot,str) or not re.fullmatch('[0-9a-f]{16}',slot)):raise ValueError('slot')
                turn=data.get('turn')
                if turn is not None and (not slot or not isinstance(turn,str) or not re.fullmatch('[0-9a-f]{16}',turn)):
                    raise ValueError('turn')
                state=data.get('state')
                if state=='cancelled' and not slot:raise ValueError('slot')
                completed=data.get('completed',False)
                if type(completed) is not bool or (completed and (not slot or state!='idle')):
                    raise ValueError('completed')
            except Exception:
                state = None
            if state not in ("running", "awaiting", "idle", "error", "cancelled"):
                self.send_error(400); return
            if slot is None:hooks.update(state)
            else:hooks.event(state,slot,completed,turn)
            self.send_response(200); self.end_headers(); self.wfile.write(b"ok")
        def log_message(self, *a): pass
    srv = ThreadingHTTPServer(("127.0.0.1", port), H)
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    return srv