"""Compact labels only. Never use messages, folder paths or session IDs as names."""
import json
import unicodedata


def compact(value, budget=12):
    if not isinstance(value,str):
        return ''
    result=''
    for c in unicodedata.normalize('NFKC',value):
        if c.isascii() and (c.isalnum() or c in '_-'):
            cost=1
        elif '一'<=c<='龥' and c.encode('gb2312','ignore'):
            cost=2
        else:
            if not result or result.endswith(' '):continue
            cost=1
            c=' '
        if cost>budget:break
        result+=c
        budget-=cost
    return result.strip()


def index_titles(path, ids):
    result={}
    if not ids:return result
    try:
        with path.open('rb') as stream:
            for line in stream:
                try:
                    row=json.loads(line)
                except (ValueError,UnicodeError):continue
                if isinstance(row,dict) and isinstance(row.get('id'),str) and row['id'] in ids:
                    result[row['id']]=compact(row.get('thread_name'))
    except OSError:pass
    return result
