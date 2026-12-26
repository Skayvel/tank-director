# SPDX-License-Identifier: Zlib
"""Build the F48 game loader and run dispatcher simulations. No game launch."""
from pathlib import Path
import runpy
prepare=runpy.run_path(str(Path(__file__).resolve().with_name("prepare.py")))["prepare"]
import os,subprocess,sys,json,hashlib
source=Path(__file__).resolve().parent
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from build_paths import cache,root,checked_inputs
sdk=cache/'hl2sdk-l4d2'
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
    inc=[source,mm/'loader',mm/'public',mm/'versionlib',mm/'core/sourcehook']
    def run(args):
        x=subprocess.run(args,cwd=out,env=env,capture_output=True,timeout=75)
        s=(x.stdout+x.stderr).decode('utf8',errors='replace')
        if x.returncode!=0:
            print(s,flush=True)
            raise RuntimeError(Path(args[0]).name+' failed')
        return s
    pins=source/'inputs.json'
    need(pins.is_file() and len(checked_inputs(json.loads(pins.read_text("utf8"))))==233,"missing inputs")
    if pins.is_file():
        for name,h in checked_inputs(json.loads(pins.read_text('utf8'))).items():need(sha(Path(name))==h,'dependency changed '+name)
    out.mkdir(exist_ok=False,parents=True)
    cmd=[tool/'cl.exe','/nologo','/MT','/std:c++17','/EHsc','/DWIN32','/DNDEBUG','/utf-8','/Brepro','/W3',*['/I'+str(p) for p in inc]]
    cmd+=['/D_CRT_SECURE_NO_DEPRECATE','/D_CRT_SECURE_NO_WARNINGS','/D_CRT_NONSTDC_NO_DEPRECATE','/D_WINDOWS','/DMMS_USE_VERSIONLIB','/DMMS_GENERATED_BUILD']
    original,adjusted=prepare(mm)
    (out/'gamedll.cpp').write_text(adjusted,'utf8',newline='\n')
    logs=[]
    for index,t in enumerate((original,adjusted)):
        part=t[t.index('void *\nmm_GameDllRequest('):]
        if not part.rstrip().endswith('}'):raise ValueError('dispatcher')
        (out/'requests.inc').write_text(part,'utf8',newline='\n')
        for mode,options in [('checked',['/Od','/RTC1']),('fast',['/O2'])]:
            name='fixture'+str(index)+mode
            logs.append(run(cmd+options+['/DFIXED='+str(index),'/I'+str(out),'/sourceDependencies',name+'.json',source/'sim.cpp','/Fe:'+name+'.exe','/link','/MACHINE:X86','/Brepro']))
            result=run([out/(name+'.exe')])
            print(result.strip())
            logs.append(result)
            if index==1:
                stock=run([out/(name+'.exe'),'stock'])
                print(stock.strip())
                logs.append(stock)
    for mode,options in [('checked',['/Od','/RTC1']),('fast',['/O2'])]:
        name='profile_'+mode
        logs.append(run(cmd+options+['/sourceDependencies',name+'.json',source/'test_profile.cpp','/Fe:'+name+'.exe','/link','/MACHINE:X86','/Brepro']))
        status=run([out/(name+'.exe')])
        print(status.strip());logs.append(status)
    runpy.run_path(str(source/'plain_sdk.py'))['make'](sdk,out)
    api=[sdk/'common',*[sdk/'public'/n for n in ('','engine','tier0','tier1','vstdlib','game/server')]]
    logs.append(run(cmd+['/I'+str(k) for k in api]+['/D_HAS_STD_BYTE=0','/c','/O2','/Gy','/sourceDependencies','stock305.dep',out/'stock305.cpp']))
    sdkpins=checked_inputs(json.loads((source.parent/'inputs.json').read_text('utf8')))
    for item in json.loads((out/'stock305.dep').read_text('utf-8-sig'))['Data']['Includes']:
        x=Path(item).resolve()
        if x.is_relative_to(sdk):
            need(sha(x)==sdkpins.get(str(x).casefold()),'SDK input mismatch '+str(x))
    objects=['stock305.obj']
    for p in [out/'gamedll.cpp',mm/'loader/loader.cpp',mm/'loader/serverplugin.cpp',mm/'loader/utility.cpp',mm/'versionlib/versionlib.cpp']:
        name=p.stem
        opts=[o for o in cmd if name!='versionlib' or o!='/DMMS_USE_VERSIONLIB']
        logs.append(run(opts+['/c','/O2','/Gy','/sourceDependencies',name+'.json',p]))
        objects.append(name+'.obj')
    liblist=['kernel32.lib','user32.lib','shell32.lib','advapi32.lib']
    logs.append(run([tool/'link.exe','/nologo','/DLL','/SUBSYSTEM:WINDOWS','/MACHINE:X86','/OPT:REF','/OPT:ICF','/Brepro','/OUT:server.dll',*objects,*liblist]))
    dll=out/'server.dll'
    pe=run([tool/'dumpbin.exe','/exports','/dependents','/headers',dll.name])
    (out/'exports.txt').write_text(pe,'utf8')
    (out/'compiler.log').write_text('\n'.join(logs),'utf8')
    buf=dll.read_bytes()
    offset=int.from_bytes(buf[60:64],'little')
    need(buf[offset:offset+6]==b'PE\0\0L\x01' and 'CreateInterface' in pe,'not x86 MM:S')
    paths={tool/n for n in ('cl.exe','link.exe','dumpbin.exe')}|{mm/n for n in json.loads((source/'upstream.json').read_bytes())}
    for d in out.glob('*.json'):
        for i in json.loads(d.read_text('utf-8-sig'))['Data']['Includes']:
            x=Path(i)
            if not x.is_relative_to(source) and not x.is_relative_to(out):paths.add(x)
    deps={str(x):sha(x) for x in sorted(paths)}
    (out/'inputs.json').write_text(json.dumps(deps,indent=2),'utf8')
    if pins.exists():need(checked_inputs(deps)==checked_inputs(json.loads(pins.read_text('utf8'))),'dependency set changed')
    print('PASS x86 MM F48',len(paths),'external inputs, loader',sha(dll))
if __name__=='__main__':
    need(len(sys.argv)==2,'use python -B build.py NEW_OUTPUT_DIR')
    build(Path(sys.argv[1]).resolve())
