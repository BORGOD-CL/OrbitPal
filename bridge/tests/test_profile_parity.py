"""Equivalent desktop events must have equivalent on-device representations."""
from watch_usb import frame


def test_desktop_profile_parity():
    for state in ('idle', 'running', 'awaiting', 'error'):
        for code in 'RWDFC':
            snapshot = dict(state=state, active=1, done=7, failed=2,
                            tasks=[(1, code, 11, 'Demo'), (2, 'R', 20, 'Demo')])
            codex = frame('codex', snapshot, 12)
            qoder = frame('qoder', dict(snapshot, task_source='qoder'), 12)
            assert codex.pop('codex') == qoder.pop('qoder')
            for data in (codex, qoder):
                del data['generated_at']
                assert data['tasks'].startswith(f'1,{code},11,Demo;')
            assert codex == qoder
