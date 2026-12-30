from codex_local import Counter,dt,TZ,json
import pytest

@pytest.fixture
def session(tmp_path):
    now=dt.datetime.now(TZ)
    folder=tmp_path/now.strftime('%Y/%m/%d')
    folder.mkdir(parents=True)
    def emit(kind,key="call_1",slot=1):
        payload=dict(type=kind)
        category="response_item"
        if kind=="ask":
            payload.update(type="function_call",name="request_user_input_async",call_id=key,arguments="{}")
        elif kind in ("accepted","failed"):
            payload.update(type="function_call_output",call_id=key,output=json.dumps({"accepted":kind=="accepted"}))
        elif kind=="answer":
            body=[{"questionItemId":json.dumps(["request_user_input_async",key,0]),"answer":"ok"}]
            payload.update(type="message",role="user",content=[dict(type="input_text",text="<send_user_message_question_reply>\n"+json.dumps(body)+"\n</send_user_message_question_reply>")])
        else:category="event_msg"
        with (folder/f'rollout-{slot}.jsonl').open("a") as f:
            print(json.dumps(dict(timestamp=now.isoformat(),type=category,payload=payload),separators=(',',':')),file=f)
    emit("task_started")
    return Counter(tmp_path),emit

def test_review_flow(session):
    c,e=session
    assert c.snapshot()["state"]=="running"
    e("ask");e("accepted");e("task_started",slot=2)
    assert [r[1] for r in c.snapshot()["tasks"]]==["W","R"]
    assert Counter(c.root).snapshot()["state"]=="awaiting"
    e("answer","call_old");e("answer",slot=2)
    assert c.snapshot()["state"]=="awaiting"
    e("answer");e("answer");e("ask")
    assert c.snapshot()["state"]=="running"

@pytest.mark.parametrize("end",["turn_aborted","task_complete","task_failed","failed"])
def test_close(session,end):
    c,e=session
    e("ask");e("accepted")
    assert c.snapshot()["state"]=="awaiting"
    e(end)
    assert c.snapshot()["state"]!="awaiting"
