# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import os,re
root=Path(__file__).resolve().parent
cache=Path(os.environ['TR263_SDK_CACHE']).resolve()
def actual(s):
    if isinstance(s,list):return [actual(i)for i in s]
    if isinstance(s,dict):return {actual(k):actual(v)for k,v in s.items()}
    if not isinstance(s,str):return s
    for tag,base in (('@src/',root),('@cache/',cache)):
        if s.startswith(tag):
            p=(base/s[len(tag):]).resolve()
            if not p.is_relative_to(base):raise ValueError('Source outside root')
            return str(p)
    return s
def checked_inputs(d):
    data=actual(d)
    folded={str(Path(f).resolve()).casefold():v for f,v in data.items()}
    if len(folded)!=len(d):raise ValueError('Duplicate path')
    return folded
