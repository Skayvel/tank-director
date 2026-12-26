# SPDX-License-Identifier: GPL-3.0-only
"""Build the F12 observation extension and offline tests, no game access."""
import hashlib,json,sys,subprocess,os
from pathlib import Path
src=Path(__file__).resolve().parent
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from build_paths import cache,root,checked_inputs
base=root/'sdk'
sdk=cache/'hl2sdk-l4d2'
sm=base/'sm'
vc=cache/'VC/Tools/MSVC/14.44.35207'
win=cache/'sdk/c'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def check(ok,why):
    if not ok:raise RuntimeError(why)
def build(out):
    if (src/'inputs.json').exists():
        pins=checked_inputs(json.loads((src/'inputs.json').read_text('utf-8')))
        check(len(pins)==322,'pinned compiler and SDK inputs')
        for file,digest in pins.items():
            check(sha(Path(file))==digest,'input changed '+file)
    out.mkdir(parents=True,exist_ok=False)
    env=os.environ.copy()
    for name in ['CL','_CL_','LINK','_LINK_','LIBPATH']:env.pop(name,None)
    tool=vc/'bin/Hostx64/x86'
    env.update(TEMP=str(out),TMP=str(out),PATH=str(tool)+os.pathsep+env['PATH'],
        INCLUDE=os.pathsep.join(map(str,[vc/'include',*[win/'Include/10.0.26100.0'/n for n in ('ucrt','um','shared')]])),
        LIB=os.pathsep.join(map(str,[vc/'lib/x86',win/'um/x86',win/'ucrt/x86'])))
    paths=[sdk/'common',*[sdk/'public'/p for p in ('','engine','vstdlib','tier0','tier1','game/server')],
        sm/'public',sm/'public/amtl',sm/'public/amtl/amtl',sm/'sourcepawn/include',sm/'public/extensions']
    args=[str(tool/'cl.exe'),'/nologo','/MT','/std:c++20','/EHsc','/DWIN32','/utf-8','/Brepro']
    def run(cmd,data=None):
        p=subprocess.run(cmd,cwd=out,env=env,input=data,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        print(p.stdout.decode('utf-8',errors='replace').strip(),flush=True)
        p.check_returncode()
    mm=base/'mm-1231/core'
    args+=['/DNDEBUG','/we4717','/D_HAS_STD_BYTE=0','/W3','/WX','/D_CRT_SECURE_NO_WARNINGS','/I'+str(src),*['/I'+str(p) for p in [mm,mm/'sourcehook',*paths]]]
    for f in [src/'observer.cpp',sm/'public/smsdk_ext.cpp']:
        run(args+['/c','/O2','/Gy','/sourceDependencies',f.stem+'.json',str(f)])
    dll=out/'tr263_f12.ext.dll'
    run([str(tool/'link.exe'),'/nologo','/dll','/MACHINE:X86','/OPT:REF','/Brepro','/out:'+dll.name,'observer.obj','smsdk_ext.obj','shell32.lib'])
    data=subprocess.check_output([str(tool/'dumpbin.exe'),'/exports','/dependents',dll.name],cwd=out,env=env)
    (out/'exports.txt').write_bytes(data)
    check(b'GetSMExtAPI' in data and b'CreateInterface_MMS' in data,'entry points')
    print('x86 F12',sha(dll))
    for name,opts in [('model',['/O2']),('checked',['/Od','/RTC1'])]:
        run(args+opts+['/sourceDependencies','tests.json',str(src/'tests.cpp'),'/Fe:'+name+'.exe','/link','/MACHINE:X86','/Brepro'])
        run([str(out/(name+'.exe'))])
    deps={tool/n for n in ('cl.exe','link.exe','dumpbin.exe')}
    for n in ['observer','smsdk_ext','tests']:
        dep=json.loads((out/(n+'.json')).read_text('utf-8-sig'))['Data']
        for filename in [dep['Source'],*dep['Includes']]:
            p=Path(filename)
            check(p.name.lower() not in ('iclientnetworkable.h','icliententity.h','client_class.h'),'opaque boundary')
            if not p.is_relative_to(src):deps.add(p)
    pins={str(p):sha(p) for p in sorted(deps)}
    (out/'inputs.json').write_text(json.dumps(pins,indent=2),encoding='utf8')
    if (src/'inputs.json').exists():check(checked_inputs(pins)==checked_inputs(json.loads((src/'inputs.json').read_text('utf8'))),'input drift')
    print('PASS external inputs:',len(deps))
if __name__=='__main__':build(Path(sys.argv[1]).resolve())