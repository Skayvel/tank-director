# SPDX-License-Identifier: GPL-3.0-only
"""按 SHA256SUMS.txt 独立校验平台源码或本地装配结果。"""
import argparse, hashlib, re
from pathlib import Path
def check(folder):
    count=0
    names=set()
    for row in (folder/'SHA256SUMS.txt').read_text('utf8').splitlines():
        digest,name=row.split('  ',1)
        path=(folder/name).resolve()
        if (not re.fullmatch('[a-f0-9]{64}',digest) or not path.is_relative_to(folder)
            or path in names or hashlib.sha256(path.read_bytes()).hexdigest()!=digest):
            raise ValueError('校验失败 '+name)
        names.add(path)
        count+=1
    if not count:raise ValueError('空清单')
    print('通过',count)
if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('folder',nargs='?',type=Path,default=Path(__file__).parent)
    check(ap.parse_args().folder.resolve())
