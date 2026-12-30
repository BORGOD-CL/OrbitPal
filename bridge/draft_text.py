"""Conservative post-processing for dictated prose. No network or text logging."""
import re

# Preserve paths, code and tokens such as repository names.
_KEEP = re.compile(r'`[^`]*`|(?:https?://|[~/]|[A-Za-z0-9._-]+[/@])[^\s，。！？；：、]+')
_TERMS = (
    (r'Qoder[ \t]*(?:Desktop|Destop)|Coder[ \t]+(?:Desktop|Destop)', 'Qoder Desktop'),
    (r'Qoder','Qoder'), (r'Codex','Codex'), (r'Git[ \t]*Hub','GitHub'),
    (r'Orbit[ \t]*Pal','OrbitPal'), (r'ESP[ \t]*32[ -]*S3','ESP32-S3'),
)
def _prose(text):
    for pattern,name in _TERMS:
        text=re.sub(r'(?<![a-zA-Z0-9_.@/-])(?:'+pattern+r')(?![a-zA-Z0-9_@/-]|\.[a-zA-Z0-9])',
                    name,text,flags=re.I|re.ASCII)
    return text


def clean_draft(text):
    if not text:return text
    chunks=[]
    pos=0
    for token in _KEEP.finditer(text):
        chunks.extend((_prose(text[pos:token.start()]),token.group()))
        pos=token.end()
    chunks.append(_prose(text[pos:]))
    return re.sub(r'[ \t]+(?=[，。！？；：、])','',''.join(chunks)).strip()
