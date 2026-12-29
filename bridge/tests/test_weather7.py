import pytest
from weather7 import pack
def daily():return dict(time=[f'2027-01-0{i}' for i in range(1,8)],weather_code=[2]*7,temperature_2m_min=[-3.1]*7,temperature_2m_max=[8.2]*7)
def test_week():
    assert pack('Demo',daily())=='Demo,20819'+',2,-3,8'*7
def test_incomplete():
    d=daily();d['time'].pop()
    with pytest.raises(ValueError):pack('Demo',d)
