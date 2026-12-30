"""Open-Meteo daily highs/lows. No network access without a user-configured city."""
import datetime as dt
import sys
import json, re, threading, time, urllib.parse, urllib.request
from pathlib import Path
TZ=dt.timezone(dt.timedelta(hours=8))
def pack(city, daily):
    if not re.fullmatch(r'[A-Za-z0-9 .-]{1,14}',city): raise ValueError("Use a short Latin city name")
    dates=[dt.date.fromisoformat(x) for x in daily["time"]]
    if len(dates)!=7 or any((d-dates[0]).days!=i for i,d in enumerate(dates)): raise ValueError("Missing date")
    parts=[city,str((dates[0]-dt.date(1970,1,1)).days)]
    for i in range(7):
        w=daily["weather_code"][i]
        lo=round(daily['temperature_2m_min'][i])
        hi=round(daily['temperature_2m_max'][i])
        if type(w)!=int or not (0<=w<=99 and -100<=lo<=hi<=80): raise ValueError("Invalid weather data")
        parts.extend(map(str,[w,lo,hi]))
    return ','.join(parts)

def fetch(cfg):
    query=urllib.parse.urlencode(dict(latitude=round(float(cfg['latitude']),2),longitude=round(float(cfg['longitude']),2),
        timezone='Asia/Shanghai',forecast_days=7,daily='weather_code,temperature_2m_min,temperature_2m_max'))
    with urllib.request.urlopen('https://api.open-meteo.com/v1/forecast?'+query,timeout=12) as r:
        return pack(cfg['city'],json.load(r)['daily'])

DEFAULT_CITY={"city":"Hangzhou","latitude":30.27,"longitude":120.16}

class Weather:
    def __init__(self):
        self.payload=None
        path=(Path.home()/"Library/Application Support/OrbitPal/weather.json" if getattr(sys,"frozen",False) else Path(__file__).with_name("weather.json"))
        self.cfg=json.loads(path.read_text()) if path.exists() else DEFAULT_CITY.copy()
        if self.cfg.get("enabled",True):
            threading.Thread(target=self.worker,daemon=True).start()
    def worker(self):
        while True:
            try:
                self.payload=fetch(self.cfg)
                now=dt.datetime.now(TZ)
                midnight=dt.datetime.combine(now.date()+dt.timedelta(days=1),dt.time(),TZ)
                time.sleep(min(21600,(midnight-now).total_seconds()+5))
            except Exception as e:
                print("Weather unavailable:",type(e).__name__)
                time.sleep(600)
    def attach(self,frame):
        if self.payload: frame['wx7']=self.payload
