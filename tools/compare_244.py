# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare a trusted 244d/e handoff and an independently built directory."""
from pathlib import Path
import sys
import zipfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
from smx_sections import parse, normalized, digest, require

def verify(data):
    lines=data.pop('SHA256SUMS.txt').decode().splitlines()
    require(len(lines)==len(data) and {s[66:]:s[:64] for s in lines}==
            {k:digest(v) for k,v in data.items()},'bad inventory')

def load(root,key):
    p,=root.glob('TankRun-'+key+'-244?.zip')
    with zipfile.ZipFile(p) as z:
        files={k:z.read(k) for k in z.namelist()}
        require(len(files)==len(z.namelist()) and not z.testzip(),'invalid ZIP')
        verify(files)
    return files,digest(p.read_bytes())

def compare(original,rebuilt):
    for root in (original,rebuilt):
        verify({p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()})
    first,sha=load(original,'Source')
    require((first,sha)==load(rebuilt,'Source'),'source changed')
    print('源码包逐字节一致，SHA-256 为',sha)
    for key in ('Native','LAB'):
        a,old=load(original,key)
        b,new=load(rebuilt,key)
        require(a.keys()==b.keys(),'file list changed')
        print('\n##',key,'\n\n- 原包',old,'\n- 复编包',new)
        for name in sorted(a):
            x,y=a[name],b[name]
            if not name.endswith('.smx'):
                require(x==y,name+' changed')
                continue
            print('\n###',Path(name).name)
            print('\n- 原文件',digest(x),'\n- 复编件',digest(y))
            lhs,rhs=parse(x),parse(y)
            require(normalized(lhs)==normalized(rhs),'non-stamp change in '+name)
            diff=[k for k in lhs if lhs[k]!=rhs[k]]
            require(diff in ([],['.data']),'unexpected sections')
            def stamp(d):
                s=d['.data']
                return (s[24:34]+b' '+s[36:44]).decode('ascii')
            print('- 时间',stamp(lhs),'→',stamp(rhs))
            print('- 原始文件'+('相同' if x==y else '不同')+'，解压段差异',diff or '无')
            print('- .code SHA-256',digest(lhs['.code']))
            print('- 只将 __version 引用的日期和时间定宽归零后，全部',len(lhs),'段逐字节一致。')
    print('\n两个运行包中除 SMX 和对应的清单外，其他文件逐字节一致。')

if __name__=='__main__':
    compare(*map(Path,sys.argv[1:]))
