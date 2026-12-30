import datetime as dt
import hashlib
import json
import os
import time
from codex_local import Counter,TZ
from watch_usb import frame
from serial_push import encode_usb

def event(root,sid,kind,seconds=0):
    now=dt.datetime.now(TZ)
    folder=root/now.strftime('%Y/%m/%d')
    folder.mkdir(parents=True,exist_ok=True)
    path=folder/f'rollout-{sid}.jsonl'
    stamp=now-dt.timedelta(seconds=seconds)
    with path.open('a') as f:
        f.write(json.dumps(dict(timestamp=stamp.isoformat(),type="event_msg",
                                payload=dict(type=kind,message="PRIVATE")),separators=(',',':'))+'\n')
    return path

def test_concurrent_and_waiting(tmp_path):
    a='a'*36
    b='b'*36
    event(tmp_path,a,'task_started',32)
    event(tmp_path,b,'task_started',10)
    root=tmp_path/'sessions'
    root.mkdir()
    for folder in list(tmp_path.glob('20*')):folder.rename(root/folder.name)
    (tmp_path/'session_index.jsonl').write_text(json.dumps(dict(id=a,thread_name='App'))+'\n')
    tmp_path=root
    c=Counter(root)
    assert all(not row[3] for row in Counter(root,anonymous=True).snapshot()['tasks'])
    rows=c.snapshot()['tasks']
    assert len(rows)==2 and rows[0][2] in (10,11)
    c.waiting=lambda:{hashlib.sha256(a.encode()).hexdigest()[:16]}
    s=c.snapshot()
    assert s['tasks'][0][0]==rows[1][0] and s['tasks'][0][1]=='W'
    data=encode_usb(frame('codex',s,1)).decode()
    assert 'App' in data and not any(x in data for x in ['unsafe',a,b,'PRIVATE',str(tmp_path)])
    event(tmp_path,b,'task_complete',3)
    s=c.snapshot()
    assert s['active']==1 and s['tasks'][1][1]=='D' and 6<=s['tasks'][1][2]<=8

def test_gap_replay_and_cancel(tmp_path):
    p=event(tmp_path,'test','task_started')
    c=Counter(tmp_path)
    assert c.snapshot()['active']==1
    os.utime(p,(time.time()-999,)*2)
    assert c.snapshot()['tasks']==[]
    event(tmp_path,'test','turn_aborted')
    assert c.snapshot()['tasks'][0][1]=='C'
    event(tmp_path,'test','task_complete')
    assert c.snapshot()['done']==1
    p.write_bytes(b'')
    assert c.snapshot()['done']==0
    assert c.snapshot()['tasks']==[]

def test_bounded_rows(tmp_path):
    for i in range(12):
        event(tmp_path,str(i),'task_started',i)
    s=Counter(tmp_path).snapshot()
    assert len(s['tasks'])==s['active']==8
    assert len(frame('codex',s,1)['tasks'].split(';'))==8
    assert 'tasks' not in frame('qoder',s,1)
    assert 'tasks' not in frame('codex',dict(state='idle'),1)

def test_split_line_and_invalid_date(tmp_path):
    p=event(tmp_path,'test','task_started')
    buf=p.read_bytes()
    p.write_bytes(buf[:-1])
    c=Counter(tmp_path)
    assert not c.snapshot()['tasks']
    with p.open('ab') as f:
        f.write(b'\n{"timestamp":"oops","type":"event_msg","payload":{"type":"task_failed"}}\n')
    assert c.snapshot()['tasks'][0][1]=='R'

def test_review_only_for_live_session(tmp_path):
    from codex_hook import normalize
    from frame import HooksState
    from talk import with_review
    a,b='a'*36,'b'*36
    h=HooksState()
    c=Counter(tmp_path)
    c.waiting=h.waiting_slots
    read=with_review(c.snapshot,h)
    def emit(sid,name):
        h.event(**normalize(dict(session_id=sid,hook_event_name=name)))
    event(tmp_path,a,'task_started',7)
    emit(b,'PermissionRequest')
    assert read()['state']=='running'
    emit(a,'PermissionRequest')
    assert read()['state']=='awaiting'
    emit(a,'Interrupt')
    assert read()['state']=='running'
    emit(a,'PermissionRequest')
    event(tmp_path,a,'task_failed')
    assert read()['state']=='error'
    assert read()['tasks'][0][1]=='F'

def test_review_fast_refresh(monkeypatch):
    import talk
    from types import SimpleNamespace
    import pytest
    now=[1.]
    monkeypatch.setattr(talk.time,'monotonic',lambda:now[0])
    slots=set()
    sent=[]
    class Usb:
        in_waiting=0
        def write(self,data):
            sent.append(now[0])
            return len(data)
        def read(self,n):
            now[0]=round(now[0]+.1,1)
            if now[0]==1.1:slots.add('a')
            if now[0]==1.3:slots.clear()
            if now[0]>1.4:raise StopIteration
            return b''
    with pytest.raises(StopIteration):
        talk.listen(Usb(),'codex',None,lambda:dict(state='running'),SimpleNamespace(payload=None),
                    review_slots=slots.copy)
    assert sent==[1.,1.1,1.3]
