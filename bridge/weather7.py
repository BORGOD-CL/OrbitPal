"""Open-Meteo daily highs/lows. Hangzhou by default, or use a board override."""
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

BEIJING={"city":"Beijing","latitude":39.90,"longitude":116.41}

class Weather:
    def __init__(self):
        self.payload=None
        path=(Path.home()/"Library/Application Support/OrbitPal/weather.json" if getattr(sys,"frozen",False) else Path(__file__).with_name("weather.json"))
        try:
            cfg=json.loads(path.read_text()) if path.exists() else DEFAULT_CITY.copy()
            if not isinstance(cfg,dict):raise ValueError
        except (OSError,ValueError):
            print("Invalid weather configuration; weather disabled",flush=True)
            cfg={"enabled":False}
        self.default=self.cfg=cfg
        self.selection=0
        self.changed=threading.Event()
        self.lock=threading.Lock()
        if cfg.get("enabled",True):
            threading.Thread(target=self.worker,daemon=True).start()

    def refresh(self):
        with self.lock:
            if not self.default.get("enabled",True):return False
            self.cfg=self.cfg.copy()
            self.payload=None
            self.changed.set()
            return True

    def select(self,choice,custom=None):
        with self.lock:
            if choice not in (0,1,2,3) or (choice==3 and not custom):return False
            if choice==self.selection and (choice!=3 or self.cfg==custom):return False
            self.selection=choice
            self.cfg=(self.default,DEFAULT_CITY,BEIJING,custom)[choice]
            self.payload=None
            self.changed.set()
            return True

    def worker(self):
        while True:
            with self.lock:
                self.changed.clear()
                cfg=self.cfg
            try:
                packet=fetch(cfg)
                with self.lock:
                    if self.cfg is not cfg:continue
                    self.payload=packet
                now=dt.datetime.now(TZ)
                midnight=dt.datetime.combine(now.date()+dt.timedelta(days=1),dt.time(),TZ)
                delay=min(21600,(midnight-now).total_seconds()+5)
            except Exception as e:
                print("Weather unavailable:",type(e).__name__,flush=True)
                delay=600
            self.changed.wait(delay)

    def attach(self,frame):
        payload=self.payload
        if payload:frame['wx7']=payload
