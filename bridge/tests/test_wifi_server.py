import json
import urllib.request
import urllib.error
from wifi_server import StateHolder, start_wifi_server

def test_token_and_state():
    holder = StateHolder()
    srv = start_wifi_server(holder, port=0)
    try:
        holder.set({"frame_id": 1}, "sekrit")
        req = urllib.request.Request(f"http://127.0.0.1:{srv.server_port}/api/state",
                                     headers={"X-Token": "sekrit"})
        body = json.loads(urllib.request.urlopen(req, timeout=2).read())
        assert body["frame_id"] == 1
        try:
            urllib.request.urlopen(f"http://127.0.0.1:{srv.server_port}/api/state", timeout=2)
            assert False, "should 401"
        except urllib.error.HTTPError as e:
            assert e.code == 401
    finally:
        srv.shutdown()
        srv.server_close()
