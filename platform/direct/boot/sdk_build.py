# SPDX-License-Identifier: MIT
from pathlib import Path
import os, subprocess, sys, hashlib
def build(src, out, api, name="TR305", more=(), debug=False):
    home=Path(__file__).resolve().parent
    out=Path(out).resolve()
    out.mkdir(parents=True,exist_ok=False)
    cache=Path(os.environ['TR263_SDK_CACHE']).resolve()
    vc=cache/'VC/Tools/MSVC/14.44.35207'
    win=cache/'sdk/c'
    sdk=cache/'hl2sdk-l4d2'
    tool=vc/'bin/Hostx64/x86'
    env=dict(os.environ)
    for opt in ('CL','_CL_','LINK','_LINK_','LIBPATH'):env.pop(opt,None)
    env.update(TEMP=str(out),TMP=str(out),PATH=str(tool)+os.pathsep+env['PATH'],
        INCLUDE=os.pathsep.join(map(str,[vc/'include',*[win/'Include/10.0.26100.0'/n for n in ('ucrt','um','shared')]])),
        LIB=os.pathsep.join(map(str,[vc/'lib/x86',win/'um/x86',win/'ucrt/x86'])))
    assert hashlib.sha256((Path(api)/'l4n_plugin.h').read_bytes()).hexdigest()=='ed3af89eae33463e8248ee0b4c78340729bd2541ccd6410f2636a83bd7af0f86'
    inc=[home,api,sdk/'common',*[sdk/'public'/n for n in ('','engine','tier0','tier1','vstdlib','game/server')]]
    cl=[tool/'cl.exe','/nologo','/MT','/std:c++20','/EHsc','/DWIN32','/DNDEBUG','/utf-8','/Brepro','/W3','/O2','/WX',*['/I'+str(p) for p in inc]]
    cmd=cl+list(more)+[Path(src).resolve(),'/LD','/Fe'+name+'.dll','/link','/MACHINE:X86','/OPT:REF','/Brepro',sdk/'lib/public/tier0.lib','kernel32.lib','shell32.lib']
    p=subprocess.run(cmd,cwd=out,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,creationflags=0x08000000)
    (out/'build.log').write_bytes(p.stdout)
    if p.returncode:
        print(p.stdout.decode('gbk','replace')[-1400:])
        raise RuntimeError('C++ compiler exit '+str(p.returncode))
    f=out/(name+'.dll')
    print(f.name,f.stat().st_size,hashlib.sha256(f.read_bytes()).hexdigest())
    return f
