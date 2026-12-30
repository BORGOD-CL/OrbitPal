from talk import incomplete

def test_partial():
    assert incomplete("嗯。",2)
    assert incomplete("你好！",4)
    assert incomplete("这句话",7)
    assert not incomplete("继续",1)
    assert not incomplete("请帮我检查今天的工作任务",3)

def test_both_return_fragment(monkeypatch,tmp_path):
    from types import SimpleNamespace
    from talk import Speech
    import numpy as np
    speech=Speech()
    speech.native=tmp_path/'native'
    speech.native.touch()
    monkeypatch.setattr('talk.subprocess.run',lambda *a,**kw:SimpleNamespace(returncode=0,stdout='今天'.encode()))
    speech.model=SimpleNamespace(transcribe=lambda *a,**kw:([SimpleNamespace(text='今天',no_speech_prob=.01)],None))
    speech.cc=SimpleNamespace(convert=lambda t:t)
    assert not speech.transcribe(np.arange(48000,dtype='<i2').tobytes())
    assert speech.reason=='short'

def test_menu_app_missing_resource_and_short_input(monkeypatch,tmp_path):
    from types import SimpleNamespace
    import talk
    import numpy as np
    monkeypatch.setattr(talk,'BUNDLED',True)
    speech=talk.Speech()
    speech.native=tmp_path/'LocalSpeech'
    speech.native.touch()
    pcm=np.arange(48000,dtype='<i2').tobytes()
    for code,text,reason in [(2,'','engine'),(0,'今天','short'),(0,'','empty')]:
        monkeypatch.setattr(talk.subprocess,'run',lambda *a,**kw:SimpleNamespace(returncode=code,stdout=text.encode()))
        assert not speech.transcribe(pcm)
        assert speech.reason==reason
