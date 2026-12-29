from codex_local import Counter,dt,TZ,json
def test_metadata(tmp_path):
    now=dt.datetime.now(TZ)
    folder=tmp_path/now.strftime('%Y/%m/%d')
    folder.mkdir(parents=True)
    log=folder/'rollout-test.jsonl'
    def msg(kind):
        return json.dumps(dict(timestamp=now.isoformat(),ordinal=2,type='event_msg',payload=dict(type=kind,ignore="private"*1024)),separators=(',',':'))+'\n'
    log.write_text(msg('task_started')+msg('item_completed'))
    c=Counter(tmp_path)
    assert c.scan()['active']==1
    with log.open('a') as f:f.write(msg('task_complete'))
    assert c.scan()==dict(state='idle',active=0,done=1)
    assert c.scan()['done']==1
