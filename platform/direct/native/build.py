# SPDX-License-Identifier: GPL-3.0-or-later
"""Offline x86 build, using the cached toolchain on this workstation."""
from pathlib import Path
import os,subprocess,sys,json,hashlib
source=Path(__file__).resolve().parent
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from build_paths import cache,root,checked_inputs
sdk=cache/'hl2sdk-l4d2'
prev=root/'parts/link'
parent=root/'parts'
mm=root/'sdk/mm'
vc=cache/'VC/Tools/MSVC/14.44.35207'
win=cache/'sdk/c'
tool=vc/'bin/Hostx64/x86'
def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def need(ok,label):
    if not ok:raise ValueError(label)
def build(out):
    env=dict(os.environ)
    for name in ('CL','_CL_','LINK','_LINK_','LIBPATH'):env.pop(name,None)
    env.update(TEMP=str(out),TMP=str(out),PATH=str(tool)+os.pathsep+env['PATH'],
        INCLUDE=os.pathsep.join(map(str,[vc/'include',*[win/'Include/10.0.26100.0'/n for n in ('ucrt','um','shared')]])),
        LIB=os.pathsep.join(map(str,[vc/'lib/x86',win/'um/x86',win/'ucrt/x86'])))
    inc=[mm/'core',mm/'core/sourcehook',sdk/'common',*[sdk/'public'/n for n in ('','engine','tier0','tier1','vstdlib','game/server')]]
    inc.extend([source/'checked',prev,parent/'f3',parent/'tr251d-cache',source/'vendor',out])
    for p,expected in [(prev/'identity251.cpp','2ca0a63bedc91093ededacf465c074a4ca10376c24e394beab72b83e3641748f'),
                     (prev/'layout251.h','ee43eb46e38e5fd8b2d95003307b9d63e3e0e19d0d9a1bc7591c1f2cf6369b36'),
                     (parent/'tr251d-cache/validation251.inc','721b7f41709065fb01d24277ad5bb23350964bc8470624578e20a7b065d43c53'),
                     (prev/'cold_port.inc','786268cde394587987d57c066f4fda4d4060db42a346b45c13b0b95a93bdd1f3'),
                     (parent/'f3/cooperative.hpp','f6afb256aa20099fb7dc3747acde668ff8d781b0aed8f1a6c7b107e5783c779e'),
                     (parent/'f3/chain3.hpp','e639c0ab6ee5f5a07820531f20f24c0f94ef44825562faf2f119eaacc93a3719')]:
        need(sha(p)==expected,'fixed upstream module '+p.name)
    def run(args):
        x=subprocess.run(args,cwd=out,env=env,capture_output=True,timeout=75)
        s=(x.stdout+x.stderr).decode('utf8',errors='replace')
        if x.returncode!=0:
            print(s,flush=True)
            raise RuntimeError(Path(args[0]).name+' failed')
        return s
    pins=source/'inputs.json'
    if pins.exists():
        for name,h in checked_inputs(json.loads(pins.read_text('utf8'))).items():need(sha(Path(name))==h,'dependency changed '+name)
    out.mkdir(exist_ok=False,parents=True)
    import runpy
    native=runpy.run_path(str(source/'components.py'))['assemble'](source,out)
    cmd=[tool/'cl.exe','/nologo','/MT','/std:c++20','/EHsc','/DWIN32','/DNDEBUG','/utf-8','/Brepro','/W3','/WX','/D_CRT_SECURE_NO_WARNINGS',*['/I'+str(p) for p in inc]]
    logs=[]
    for name,opt in [('opt',['/O2']),('debug',['/Od','/RTC1'])]:
        logs.append(run(cmd+opt+['/sourceDependencies',name+'.json',source/'test.cpp','/Fe:'+name+'.exe','/link','/MACHINE:X86','/Brepro']))
        s=run([out/(name+'.exe')]);logs.append(s);print(s.strip())
    logs.append(run(cmd+['/c','/O2','/Gy','/sourceDependencies','trace.json',source/'trace.cpp']))
    logs.append(run(cmd+['/c','/O2','/Gy','/D_HAS_STD_BYTE=0','/DTR_TICK_METHOD=9','/DTR_HUMAN_METHOD=18','/sourceDependencies','identity.json',prev/'identity251.cpp']))
    logs.append(run(cmd+['/c','/O2','/Gy','/D_HAS_STD_BYTE=0','/DTR_TICK_METHOD=9','/DTR_HUMAN_METHOD=18','/sourceDependencies','native.json',out/'native_game.cpp']))
    dll=out/'tr263_trace.dll'
    logs.append(run([tool/'link.exe','/nologo','/DLL','/MACHINE:X86','/OPT:REF','/Brepro','/OUT:'+dll.name,'trace.obj','identity251.obj','native_game.obj','shell32.lib','bcrypt.lib','psapi.lib','version.lib','/LIBPATH:'+str(sdk/'lib/public'),'tier1.lib','tier0.lib','vstdlib.lib','mathlib.lib','legacy_stdio_definitions.lib']))
    pe=run([tool/'dumpbin.exe','/exports','/dependents','/headers',dll.name])
    (out/'exports.txt').write_text(pe,'utf8')
    (out/'compiler.log').write_text('\n'.join(logs),'utf8')
    buf=dll.read_bytes()
    offset=int.from_bytes(buf[60:64],'little')
    need(buf[offset:offset+6]==b'PE\0\0L\x01' and 'CreateInterface' in pe,'not x86 MM:S')
    paths={tool/n for n in ('cl.exe','link.exe','dumpbin.exe')}
    paths.add(prev/'identity251.cpp')
    paths.update({sdk/'lib/public'/n for n in ['tier1.lib','tier0.lib','vstdlib.lib','mathlib.lib']})
    paths.update(native)
    for name in ('trace','identity','opt','debug','native'):
        for i in json.loads((out/(name+'.json')).read_text('utf-8-sig'))['Data']['Includes']:
            x=Path(i)
            need(x.name.lower() not in ('iclientnetworkable.h','icliententity.h','client_class.h'),'no entity dereference')
            if not x.is_relative_to(source) and not x.is_relative_to(out):paths.add(x)
    deps={str(x):sha(x) for x in sorted(paths)}
    (out/'inputs.json').write_text(json.dumps(deps,indent=2),'utf8')
    if pins.exists():need(checked_inputs(deps)==checked_inputs(json.loads(pins.read_text('utf8'))),'dependency drift')
    print('F48 PASS offline build',len(paths),sha(dll))
if __name__=='__main__':build(Path(sys.argv[1]).resolve())
