import json
import urllib.request
import urllib.error
from wifi_server import StateHolder, start_wifi_server

def test_token_and_state():
    holder = StateHolder()
    srv = start_wifi_server(holder, port=18797)
    try:
        holder.set({"frame_id": 1}, "sekrit")
        req = urllib.request.Request("http://127.0.0.1:18797/api/state",
                                     headers={"X-Token": "sekrit"})
        body = json.loads(urllib.request.urlopen(req, timeout=2).read())
        assert body["frame_id"] == 1
        try:
            urllib.request.urlopen("http://127.0.0.1:18797/api/state", timeout=2)
            assert False, "should 401"
        except urllib.error.HTTPError as e:
            assert e.code == 401
    finally:
        srv.shutdown()
