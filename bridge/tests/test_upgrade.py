"""No hardware, writes, or esptool installation required."""
import importlib.util
from pathlib import Path
import sys
from types import SimpleNamespace
from unittest.mock import Mock
import pytest


@pytest.fixture
def upgrade(monkeypatch):
    tool = SimpleNamespace(FatalError=RuntimeError, detect_chip=Mock(), write_flash=Mock())
    monkeypatch.setitem(sys.modules, 'esptool', tool)
    path = Path(__file__).resolve().parents[2]/'scripts'/'flash.py'
    spec = importlib.util.spec_from_file_location('upgrade', path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    module.time = SimpleNamespace(sleep=lambda _: None)
    return module


def test_enumeration_changes_port(upgrade):
    rom = lambda port: (SimpleNamespace(description='JTAG', device=port), 'TEST')
    upgrade.devices = Mock(side_effect=[[rom('first')], [rom('second')]])
    upgrade.esptool.detect_chip.side_effect = [RuntimeError(), 'connected']
    assert upgrade.connect('TEST') == 'connected'
    assert [c.args[0] for c in upgrade.esptool.detect_chip.call_args_list] == ['first','second']
    upgrade.esptool.write_flash.assert_not_called()


def test_wrong_identity_never_opens_port(upgrade):
    upgrade.devices = lambda: [(SimpleNamespace(description='JTAG', device='other'), 'OTHER')]
    with pytest.raises(SystemExit, match='unavailable'):
        upgrade.connect('TEST')
    upgrade.esptool.detect_chip.assert_not_called()


def test_no_write_retry(upgrade):
    upgrade.devices = lambda: [(SimpleNamespace(description='JTAG', device='rom'), 'TEST')]
    upgrade.esptool.detect_chip.side_effect = OSError()
    with pytest.raises(SystemExit, match='before writing'):
        upgrade.connect('TEST')
    assert upgrade.esptool.detect_chip.call_count == 2
    upgrade.esptool.write_flash.assert_not_called()


def test_reappearing_application(upgrade):
    app = SimpleNamespace(description='CDC', device='app')
    upgrade.devices = Mock(side_effect=[[], [(app, 'TEST')]])
    upgrade.wait_for_app('TEST')
    assert upgrade.devices.call_count == 2
