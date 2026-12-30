"""Install or remove only OrbitPal command handlers. Never print Qoder settings."""
import json, os, shlex, sys, tempfile
from pathlib import Path
from qoder_hook import EVENTS

def atomic(path,data):
    fd,tmp=tempfile.mkstemp(dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as stream:
            stream.write(data)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(tmp,path)
    finally:
        Path(tmp).unlink(missing_ok=True)

def manage(home,install):
    settings=home/'.qoder/settings.json'
    store=home/'Library/Application Support/OrbitPal/Qoder'
    helper=store/'qoder_hook.py'
    backup=store/'settings.before-orbitpal.json'
    if settings.is_symlink() or not settings.is_file():
        raise ValueError('Expected an existing regular Qoder settings file')
    raw=settings.read_bytes()
    data=json.loads(raw)
    hooks=data.setdefault('hooks',{})
    if not isinstance(hooks,dict) or not all(isinstance(hooks.get(e,[]),list) for e in EVENTS):
        raise ValueError('Unknown hook layout')
    command=shlex.join(['/usr/bin/python3','-I',str(helper)])
    entry={'hooks':[{'type':'command','command':command,'timeout':3}]}
    store.mkdir(mode=0o700,parents=True,exist_ok=True)
    if install:
        if not backup.exists():
            atomic(backup,raw)
        atomic(helper,Path(__file__).with_name('qoder_hook.py').read_bytes())
        for e in EVENTS:
            handlers=hooks.setdefault(e,[])
            if entry not in handlers:
                handlers.append(entry)
    else:
        if not backup.is_file():raise ValueError('No backup')
        before=json.loads(backup.read_bytes())
        for e in EVENTS:
            if entry in hooks.get(e,[]):
                hooks[e].remove(entry)
                if not hooks[e] and e not in before.get('hooks',{}):
                    del hooks[e]
        if not hooks and 'hooks' not in before:
            del data['hooks']
    if settings.read_bytes()!=raw:raise RuntimeError('Settings changed during update')
    output=(json.dumps(data,ensure_ascii=False,indent=2)+'\n').encode()
    if not install and data==before:output=backup.read_bytes()
    if data!=json.loads(raw):atomic(settings,output)
    assert json.loads(settings.read_bytes())==data

if __name__=='__main__':
    if sys.argv[1:] not in (['install'],['remove']):
        raise SystemExit('Usage: manage_qoder_hooks.py install|remove')
    manage(Path.home(),sys.argv[1]=='install')
    print('OrbitPal hooks',sys.argv[1],'verified')
