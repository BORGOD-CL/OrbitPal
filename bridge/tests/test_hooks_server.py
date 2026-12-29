import json
import threading
import urllib.request
from frame import HooksState
from hooks_server import start_hooks_server

def test_post_event_updates_state():
    hooks = HooksState()
    srv = start_hooks_server(hooks, port=18799)  # 测试用端口
    try:
        req = urllib.request.Request(
            "http://127.0.0.1:18799/event",
            data=json.dumps({"state": "awaiting"}).encode(),
            headers={"Content-Type": "application/json"})
        assert urllib.request.urlopen(req, timeout=2).status == 200
        assert hooks.current() == "awaiting"
    finally:
        srv.shutdown()

def test_bad_state_rejected():
    hooks = HooksState()
    srv = start_hooks_server(hooks, port=18799)
    try:
        req = urllib.request.Request(
            "http://127.0.0.1:18799/event",
            data=json.dumps({"state": "bogus"}).encode(),
            headers={"Content-Type": "application/json"})
        try:
            urllib.request.urlopen(req, timeout=2)
            assert False, "should 400"
        except urllib.error.HTTPError as e:
            assert e.code == 400
        assert hooks.current() == "idle"
    finally:
        srv.shutdown()