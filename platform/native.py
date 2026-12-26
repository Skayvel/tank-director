# SPDX-License-Identifier: GPL-3.0-only
"""按原输入清单准备 SDK 头文件，构建并测试加载器、trace 与 F12。"""
import argparse, hashlib, json, os, shutil, subprocess, sys
from pathlib import Path
here=Path(__file__).resolve().parent
def sha(data): return hashlib.sha256(data).hexdigest()
def main():
    if not __debug__: raise RuntimeError('不要使用 -O')
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('mode',choices=['direct','standalone'])
    for arg in ['out','tools','runtime','mm','vendor']:ap.add_argument('--'+arg,required=True,type=lambda x:Path(x).resolve())
    a=ap.parse_args()
    out=a.out
    if any(out.is_relative_to(d) for d in [here,a.runtime,a.mm,a.vendor,a.tools]):raise ValueError('请使用独立新目录')
    out.mkdir(parents=True)
    src=out/'src'
    for folder in ('native','parts'):
        shutil.copytree(here/a.mode/folder,src/folder)
    shutil.copyfile(here/'build_paths.py',src/'build_paths.py')
    n=src/'native'
    (n/'vendor').mkdir()
    for name in ('LICENSE','client_patches.inc','l255d_patch.h','xpm64_client.cpp'):
        sub='' if name=='LICENSE' else ('patcher/src' if name=='l255d_patch.h' else 'client')
        data=(a.vendor/sub/name).read_bytes().replace(b'\r\n',b'\n')
        (n/'vendor'/name).write_bytes(data)
    base=(a.vendor/'patcher/src/l255d_patch.cpp').read_bytes().replace(b'\r\n',b'\n')
    if sha(base)!='6df4ed8fe6ffc95ae99c664dbbe74d6450f5195f99ddd924f308890c8d87a66f':
        raise ValueError('Left255Dead 版本不符')
    old=base.decode().splitlines(True)
    dest=src/'parts/tr251d-cache'
    dest.mkdir(exist_ok=True)
    for name,ops in json.loads((here/'provider.patch.json').read_bytes()).items():
        lines=[line for op in ops for line in (old[op[0]:op[1]] if isinstance(op[0],int) else op)]
        b=''.join(lines).encode()
        if name=='validation251.inc':b=b.replace(b'\n',b'\r\n')
        (dest/name).write_bytes(b)
    pins={}
    for file in n.rglob('inputs.json'):
        pins.update(json.loads(file.read_bytes()))
    for k,h in pins.items():
        if not k.startswith('@src/sdk/'): continue
        _,_,kind,key=k.split('/',3)
        f=(a.runtime/'sm' if kind=='sm' else a.mm)/key
        b=f.read_bytes().replace(b'\r\n',b'\n')
        if sha(b)!=h:b=b.replace(b'\n',b'\r\n')
        if sha(b)!=h:raise ValueError('SDK 输入不符 '+k)
        dest=src/k[5:]
        dest.parent.mkdir(exist_ok=True,parents=True)
        dest.write_bytes(b)
    env=dict(os.environ,TR263_SDK_CACHE=str(a.tools),PYTHONUTF8='1')
    for sub,folder in [('mm','mm'),('extension','extension'),('','trace')]:
        subprocess.run([sys.executable,'-I','-B',n/sub/'build.py',out/folder],cwd=out,env=env,check=True)
if __name__=='__main__': main()
