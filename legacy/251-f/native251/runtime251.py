# SPDX-License-Identifier: GPL-3.0-or-later
"""Prepare an isolated, exact SourceMod 7260 source checkout, build with official AMBuild."""
from pathlib import Path
import json, argparse, hashlib, shutil, subprocess, sys

HERE=Path(__file__).resolve().parent
REV='3f7460671f7adc4a3c6791a47d21ba3e7b5fba91'
PINS={'hl2sdk-manifests':'931f7aa57823c3bcf34f1867e28d8d12769a8ba7',
      'public/amtl':'2d3b1a3378a3728637f26660c9ffc2df3189cf62',
      'public/safetyhook':'8c6692c85a6c41f5d89f744da57b5ba43515b4ec',
      'sourcepawn':'11b22edb634b9764d19fd28699e03289cfd18520',
      'sourcepawn/third_party/amtl':'2d3b1a3378a3728637f26660c9ffc2df3189cf62'}
HASHES={'public/IPlayerHelpers.h':'55fa0f2ed6e632b59639d900c9edda4a0242d2ec42360bc7fcd87bb4d37979ab',
 'plugins/include/clients.inc':'536ca886e475e8bad39dabfda16183c29474e30c53ce1863969e60bd1468a70b',
 'core/PlayerManager.cpp':'f05ae0eb3660d175328ee68027fc177508c0e79c8283314ce31803ed83759283',
 'core/logic/smn_players.cpp':'9c9042f2ecb9b272cbf78ca75bf4b900f2b8ae3af868468fe909e77880d3a547',
 'core/logic/GameConfigs.cpp':'9525c56996b01a377b539de96a5d5d519b4cbb64a1c37b95803df92fd9b7d016',
 'extensions/sdktools/vcaller.cpp':'c5476a082c78cf5f174cfe8fad606c507112300a8c40bd7927784bc46099eb0f',
 'extensions/sdktools/voice.cpp':'446c9d70f21f1eef35054c7d66bef19fb5aa14c6f184d2688385007059e99b9b'}

def require(ok,msg):
    if not ok: raise RuntimeError(msg)

def overlay(rel, raw):
    """仅向固定版本的本地副本应用本项目差异，核对输入与输出。"""
    before, after, edits = json.loads((HERE/'overlay.json').read_text('utf8'))[rel]
    raw = raw.replace(b'\r\n', b'\n')
    require(hashlib.sha256(raw).hexdigest() == before, '基础源不匹配 '+rel)
    lines = raw.decode('utf8').splitlines(keepends=True)
    for start, end, replacement in reversed(edits):
        lines[start:end] = [replacement]
    result = ''.join(lines).encode()
    require(hashlib.sha256(result).hexdigest() == after, '修改后摘要不匹配 '+rel)
    return result

def prepare(src,dest):
    for rel in HASHES:
        data=(src/rel).read_bytes()
        require(hashlib.sha256(data.replace(b'\r\n',b'\n')).hexdigest()==HASHES[rel],rel+' unexpected source')
    if (src/'.git').exists():
        for d,h in {'.':REV,**PINS}.items():
            require(subprocess.check_output(['git','rev-parse','HEAD'],cwd=src/d,text=True).strip()==h,'wrong revision '+d)
    for d in PINS: require(any((src/d).glob('*')),'missing '+d)
    shutil.copytree(src,dest,ignore=shutil.ignore_patterns('.git','__pycache__'))
    for rel in HASHES:
        path=dest/rel
        path.write_bytes(overlay(rel,path.read_bytes()))
    shutil.copytree(HERE/'sm-overlay',dest,dirs_exist_ok=True)

def build(out,sdk,mms):
    src=out/'sm'
    obj=out/'sm-obj'
    obj.mkdir()
    cfg=subprocess.run([sys.executable,'-B',src/'configure.py','--targets=x86','--enable-optimize',
       '--no-mysql','--disable-auto-versioning','--sdks=l4d2','--mms-path',mms,'--hl2sdk-root',sdk.parent],cwd=obj,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
    sys.stdout.buffer.write(cfg.stdout)
    require(cfg.returncode==0 and b'Configure failed' not in cfg.stdout,'SourceMod configure failed')
    subprocess.run([sys.executable,'-B','-c','from ambuild2 import run; run.cli_run()'],cwd=obj,check=True)
    module(out,sdk,mms)

def capacity(out):
    upstream=HERE/'Left255Dead/l255d_patch.cpp'
    data=upstream.read_bytes().replace(b'\r\n',b'\n')
    require(hashlib.sha256(data).hexdigest()=='6df4ed8fe6ffc95ae99c664dbbe74d6450f5195f99ddd924f308890c8d87a66f','unexpected engine provider')
    lines=data.splitlines(keepends=True)
    # Whole declarations/functions from the pinned GPLv3 server implementation.
    # Exclude optional CPU, AI, tick, management commands, model and bot features.
    groups=[(1,79),(101,133),(176,207),(281,470),(493,541)]
    selected=b'\n'.join(b''.join(lines[lo-1:hi]) for lo,hi in groups)
    # Bind all six lookups in the selected upstream functions to the same
    # immutable engine/game pair. The upstream file is preserved byte for byte.
    require(selected.count(b'GetModuleHandleA(')==6,'review new upstream module dependencies')
    selected=selected.replace(b'GetModuleHandleA(',b'TR251_Selected(')
    require(b'GetModuleHandle' not in selected,'unbound capacity dependency')
    (out/'capacity251.inc').write_bytes(selected)
    # Mirror the existing read predicates before any mutation. Reuse the same
    # checks in a separate reader of inert PE section data (no image loading).
    def section(a,b):return b''.join(lines[a-1:b]).decode('ascii','strict')
    def native_address(a,b):
        return section(a,b).replace('(uint32_t)(uintptr_t)(base +','(uint32_t)(logical +')
    test=section(12,55).replace('g_patches','requiredPatches').replace('xpm_patch','TR251_Required')
    test+='struct TR251_Call {const char *module; uint32_t at,target;};\n'
    test+='static const TR251_Call requiredCall='+section(186,186).split('(void *)')[0].rstrip().rstrip(',')+'};\n'
    test+=r'''
static const char *TR251_Validate(const uint8_t *engine,unsigned es,const uint8_t *base,unsigned ss,uint32_t logical) {
    if(!base || !engine || ss!=0x982000 || es!=0x73f000) return "image.size";
    for(const auto &p:requiredPatches) {
        bool game=!strcmp(p.module,"server.dll");
        if(!game && strcmp(p.module,"engine.dll")) return "patch.unknown-image";
        if(!p.nbytes || p.nbytes>sizeof(p.expect) || p.rva>(game?ss:es)-p.nbytes) return "patch.range";
        if(memcmp((game?base:engine)+p.rva,p.expect,p.nbytes)) return p.desc;
    }
    if(strcmp(requiredCall.module,"server.dll") || requiredCall.at>ss-5 || requiredCall.target>=ss) return "call.range";
    auto siteCall=base+requiredCall.at;
    int32_t delta;
    memcpy(&delta,siteCall+1,sizeof(delta));
    if(*siteCall!=0xe8 || int64_t(requiredCall.at)+5+delta!=requiredCall.target) return "call.original-target";
    {
'''
    test+=section(289,290)+section(292,292).split('{')[0]+'return "server.damage-guard";\n}\n{\n'
    test+=section(330,332)+section(334,334).split('{')[0]+'return "server.movement-cache";\n}\n{\n'
    test+=section(381,381)+native_address(382,382)+section(383,387)+'if(!ok) return "server.query-cache";\n'
    test+=section(399,400)+'const uint8_t *heads=nullptr;\n'+native_address(410,410)+section(411,419)
    test+='for(const auto &s: sites) if(s.rva>ss-4 || *(const uint32_t*)(base+s.rva)!=s.expect) return "server.query-chain";\n'
    test+=section(434,434)+'if(memcmp(hs,hx,5)) return "server.query-hash";\n}\n{\n'
    test+=section(521,524)+section(525,525).split('{')[0]+'return "server.bone-lock";\n}\nreturn nullptr;\n}\n'
    test=test.replace('uint8_t *site =','const uint8_t *site =').replace('uint8_t *inv =','const uint8_t *inv =').replace('uint8_t *fn =','const uint8_t *fn =').replace('uint8_t *hs =','const uint8_t *hs =')
    (out/'validation251.inc').write_text(test,encoding='utf-8')

def module(out,sdk,mms):
    require(sdk.name=='hl2sdk-l4d2','use the full hl2sdk-l4d2 checkout')
    capacity(out)
    import re
    header=(sdk/'public/eiface.h').read_bytes()
    require(hashlib.sha256(header.replace(b'\r\n',b'\n')).hexdigest()=='ae3e69aa421b82f93abd9c967db6bb6f4e867f71248c07af57a7ed697499390c','header format')
    for name,index,method in [(b'IServerGameClients',0,b'GetPlayerLimits'),(b'IServerGameClients',18,b'GetMaxHumanPlayers'),(b'IServerGameDLL',9,b'GetTickInterval')]:
        block=header.split(b'abstract_class '+name,1)[1].split(b'};',1)[0]
        funcs=re.findall(rb'^\s*virtual\s+[^;(]*?\b(\w+)\s*\(',block,re.M)
        require(funcs[index]==method,'SDK interface order')
    inc=[out,mms/'core',mms/'core/sourcehook',HERE,HERE/'Left255Dead',sdk/'common']+[sdk/'public'/p for p in ('','engine','vstdlib','tier0','tier1','game/server')]
    subprocess.run(['cl.exe','/nologo','/LD','/MT','/std:c++17','/O2','/Gy','/EHsc','/DWIN32','/DNDEBUG','/DTR251_ENGINE',
       '/DTR_TICK_METHOD=9','/DTR_HUMAN_METHOD=18',*['/I'+str(p) for p in inc],
       HERE/'slots.cpp',HERE/'identity251.cpp',HERE/'engine251.cpp','/link','/MACHINE:X86','/OPT:REF','/OUT:tr_slots251.dll',
       '/LIBPATH:'+str(sdk/'lib/public'),'psapi.lib','bcrypt.lib','shell32.lib','tier0.lib','tier1.lib','vstdlib.lib','mathlib.lib',
       'kernel32.lib','user32.lib','legacy_stdio_definitions.lib'],cwd=out,check=True)
    subprocess.run(['cl.exe','/nologo','/MT','/std:c++17','/EHsc',HERE/'test.cpp','/Fe:slot_test.exe','/link','/MACHINE:X86'],cwd=out,check=True)
    subprocess.run([out/'slot_test.exe'],cwd=out,check=True)
    print('PASS linked capacity provider, x86 native slot contracts and serial rollover',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser()
    for key in ['sm','sdk','mms','out']:p.add_argument('--'+key,type=Path,required=True)
    a=p.parse_args()
    out=a.out.resolve()
    require(not out.is_relative_to(a.sm.resolve()),'output inside source')
    out.mkdir(parents=True)
    prepare(a.sm.resolve(),out/'sm')
    build(out,a.sdk.resolve(),a.mms.resolve())
