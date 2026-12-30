"""统一数据帧构造。schema 见设计文档 §5。"""
import datetime,threading,time

HOOK_TTL_S = 30

class HooksState:
    def __init__(self):
        self.state = "idle"
        self._last = None
        self._slots={}
        self._done=set()
        self._turns={}
        self._ended={}
        self._day=None
        self._lock=threading.Lock()

    def _roll_day(self):
        today=datetime.date.today()
        if self._day != today:
            self._day=today
            self._done.clear()

    def event(self,state,slot,completed=False,turn=None):
        with self._lock:
            self._roll_day()
            terminal=state in ('idle','error','cancelled')
            if turn:
                key=(slot,turn)
                if key in self._ended:return
                if terminal:
                    if self._turns.get(slot,turn)!=turn:return
                    self._ended[key]=True
                    if len(self._ended)>1024:self._ended.pop(next(iter(self._ended)))
                    self._turns.pop(slot,None)
                else:
                    self._turns[slot]=turn
            if completed and len(self._done)<65535:
                self._done.add(slot)
            # Keep short-lived stop markers while the local database catches up.
            if len(self._slots)>=64 and slot not in self._slots:
                oldest=min(self._slots,key=lambda k:self._slots[k][1])
                self._slots.pop(oldest)
                self._turns.pop(oldest,None)
            ttl=30 if terminal else 900
            self._slots[slot]=(state,time.monotonic()+ttl,completed)

    def summary(self,db_slots=()):
        with self._lock:
            self._roll_day()
            now=time.monotonic()
            self._slots={k:v for k,v in self._slots.items() if v[1]>now}
            self._turns={k:v for k,v in self._turns.items() if k in self._slots}
            merged=dict.fromkeys(db_slots,'running')
            merged.update({k:v[0] for k,v in self._slots.items()})
            states=list(merged.values())
            done=len(self._done)
        legacy=self.current()
        states.append(legacy)
        state=next((x for x in ('awaiting','error','running') if x in states),'idle')
        count=max(legacy=='running',sum(v=='running' for v in merged.values()))
        return state,min(8,int(count)),done

    def task_states(self):
        with self._lock:
            now=time.monotonic()
            return {key:(state,completed) for key,(state,end,completed) in self._slots.items() if end>now}

    def waiting_slots(self):
        with self._lock:
            now=time.monotonic()
            return {k for k,(state,end,_) in self._slots.items() if state=='awaiting' and end>now}

    def snapshot(self):
        return self.summary()[:2]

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