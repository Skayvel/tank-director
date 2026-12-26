# SPDX-License-Identifier: GPL-3.0-only
"""在新的输出目录内构建两个模式之一。上游目录只读。"""
import argparse, hashlib, json, os, shutil, subprocess, sys
from pathlib import Path
here=Path(__file__).resolve().parent
def sha(b): return hashlib.sha256(b).hexdigest()
def require(ok,msg):
    if not ok: raise ValueError(str(msg))
def patch(src,mode):
    changes=json.loads((here/'sm.patch.json').read_bytes())
    for k,(before,after,edits) in changes.items():
        path=src/k
        buf=path.read_bytes().replace(b'\r\n',b'\n') if path.exists() else b''
        require(sha(buf)==before,k)
        if mode=='standalone' and k=='core/TimerSys.cpp': continue
        lines=buf.decode().splitlines(True)
        for i,j,repl in reversed(edits): lines[i:j]=repl
        b=''.join(lines).encode()
        require(sha(b)==after,k)
        if mode=='standalone' and k=='core/CoreConfig.cpp':
            b=b.replace(b'exec tankrun_js/sourcemod.cfg',b'exec tankrun255/sourcemod.cfg')
        path.write_bytes(b)
    for file in (here/mode/'core').glob('*.h'): shutil.copyfile(file,src/'core'/file.name)
    shutil.copyfile(here/'tr263_containers.h',src/'extensions/sdkhooks/tr263_containers.h')
def env_for(out,tools):
    vc=tools/'VC/Tools/MSVC/14.44.35207'
    win=tools/'sdk/c'
    env=dict(os.environ,TEMP=str(out),TMP=str(out),TMPDIR=str(out),PYTHONDONTWRITEBYTECODE='1',CC='cl',CXX='cl')
    for k in ('CL','_CL_','LINK','_LINK_','LIBPATH','PYTHONPATH'): env.pop(k,None)
    env['PATH']=os.pathsep.join([str(vc/'bin/Hostx64/x86'),str(win/'bin/10.0.26100.0/x64'),env['PATH']])
    env['INCLUDE']=os.pathsep.join(map(str,[vc/'include']+[win/'Include/10.0.26100.0'/x for x in ('ucrt','um','shared','winrt')]))
    env['LIB']=os.pathsep.join(map(str,[vc/'lib/x86',win/'um/x86',win/'ucrt/x86']))
    env['_LINK_']='/PDBALTPATH:%_PDB%'
    return env
def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('mode',choices=['direct','standalone'])
    for arg in ['out','tools','sm','mm','ambuild']:ap.add_argument('--'+arg,required=True,type=lambda x:Path(x).resolve())
    a=ap.parse_args()
    out=a.out
    require(not any(out.is_relative_to(d) for d in (a.sm,a.mm,a.tools,a.ambuild,here)),'输出目录不得在源码或依赖内')
    out.mkdir(parents=True)
    src=out/'sm'
    obj=out/'obj'
    obj.mkdir()
    env=env_for(out,a.tools)
    env['PYTHONPATH']=str(a.ambuild)
    def run(*args):
        subprocess.run(args,cwd=obj,env=env,check=True)
    run(a.tools/'VC/Tools/MSVC/14.44.35207/bin/Hostx64/x86/cl.exe','/nologo','/O2','/EHsc','/MT','/utf-8','/std:c++17',here/a.mode/'core/test.cpp','/Fe:check.exe')
    run(obj/'check.exe')
    shutil.copytree(a.sm,src,ignore=shutil.ignore_patterns('.git','__pycache__'))
    patch(src,a.mode)
    run(sys.executable,'-B',src/'configure.py','--targets=x86','--enable-optimize','--no-mysql',
        '--disable-auto-versioning','--sdks=l4d2','--mms-path',a.mm,'--hl2sdk-root',a.tools)
    run(sys.executable,'-B','-c','from ambuild2 import run; run.cli_run()','-j','4')
    dll=obj/'package/addons/sourcemod/bin/sourcemod.2.l4d2.dll'
    name='tankrun_js' if a.mode=='direct' else 'tankrun255'
    require(('exec '+name+'/sourcemod.cfg').encode() in dll.read_bytes(),'核心配置目录不符')
    print(a.mode,sha(dll.read_bytes()))
if __name__=='__main__':main()
