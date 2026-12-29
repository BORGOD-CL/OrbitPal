"""统一数据帧构造。schema 见设计文档 §5。"""
import datetime,threading,time

HOOK_TTL_S = 30

class HooksState:
    def __init__(self):
        self.state = "idle"
        self._last = None
        self._slots={}
        self._lock=threading.Lock()

    def event(self,state,slot):
        with self._lock:
            if state=='idle':self._slots.pop(slot,None)
            else:
                if len(self._slots)>=64 and slot not in self._slots:
                    self._slots.pop(min(self._slots,key=lambda k:self._slots[k][1]))
                self._slots[slot]=(state,time.monotonic()+(30 if state=='error' else 900))

    def snapshot(self):
        with self._lock:
            now=time.monotonic()
            self._slots={k:v for k,v in self._slots.items() if v[1]>now}
            states=[v[0] for v in self._slots.values()]
        states.append(self.current())
        return next((x for x in ('awaiting','error','running') if x in states),'idle'),min(8,states.count('running'))

    def update(self, state):
        if state in ("running", "awaiting", "idle", "error"):
            self.state = state
            self._last = datetime.datetime.now(datetime.timezone.utc)

    def current(self):
        if self._last is None:
            return "idle"
        age = (datetime.datetime.now(datetime.timezone.utc) - self._last).total_seconds()
        return self.state if age <= HOOK_TTL_S else "idle"

def build_frame(hooks, cron, seq, sessions=None, meta=None, today_done=0):
    state = hooks.current()
    cron = cron or {"today": {"ok": 0, "fail": 0}, "failed": [], "next": None, "stale": True}
    # 环只跟实时会话；cron 失败由固件徽章呈现（项目 2026-12-28 裁定）
    running = [s for s in (sessions or []) if s.get("state") == "running"]
    now = datetime.datetime.now().astimezone()
    meta = meta or {"owner": "BSI", "serial": "BSI-2027-000", "fw_version": "0.1.0", "team": ["BSI"]}
    return {
        "schema": 1,
        "frame_id": seq,
        "generated_at": now.isoformat(timespec="seconds"),
        "qoder": {"state": state, "active_sessions": running, "today_tasks": [],
                  "recent_summary": "", "today_done": today_done},
        "calendar": {"events": [], "stale": True},
        "weather": {"stale": True},
        "cron": cron,
        "meta": {k: meta[k] for k in ("owner", "serial", "fw_version", "team") if k in meta},
    }