# SPDX-License-Identifier: GPL-3.0-only
"""个人版本地装配。只读指定输入，只写新输出，不安装或启动游戏。"""
import zlib, struct, argparse, hashlib, json, os, re, runpy, shutil, subprocess, sys, zipfile
from pathlib import Path
here=Path(__file__).resolve().parent
gameinfo='left4dead2/gameinfo.txt'
menu='sourcemod/plugins/tankdirector_menu.smx'
title='Tank Run 255 Direct'
archives={'mmsource-1.12.0-git1231-windows.zip':'9ea0df1022e49af680a0abfd037f91ffc331f6bda113e161d2c460e3a76fce32',
          'sourcemod-1.12.0-git7260-windows.zip':'884231d09b855b32ca38844bc689cb3ad146409853c16833bcce260ec7bfb616'}
def sha(b):return hashlib.sha256(b).hexdigest()
def need(ok,key):
    if not ok:raise ValueError(str(key))
def put(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    with path.open('xb') as fh:fh.write(data)
def load(path):
    need(path.is_file() and not path.is_symlink() and path.stat().st_nlink==1,path)
    return path.read_bytes()
def inspect_smx(b):
    need(len(b)>=24 and b[:4]==b'FFPS' and b[6] in [0,1],'无效 SMX')
    size,expanded=struct.unpack_from('<II',b,7)
    start=int.from_bytes(b[20:24],'little')
    need(size==len(b) and 24<=start<=size and expanded<=32*1024*1024,'SMX 长度异常')
    image=b
    if b[6]:
        decoder=zlib.decompressobj()
        image=b[:start]+decoder.decompress(b[start:],expanded+1)
        need(decoder.eof and not decoder.unused_data,'SMX 压缩数据不完整')
    need(len(image)==expanded and b'.code\0' in image and b'.data\0' in image,'SMX 数据段异常')
    need(not re.search(rb'(?:^|\x00)[A-Za-z]:[\\/][^\x00]{1,500}\.(?:inc|sp)\x00',image,re.I),'请用相对路径重编 SMX')
    return image
def module(path):
    b=load(path)
    off=int.from_bytes(b[60:64],'little')
    need(b[:2]==b'MZ' and b[off:off+6]==b'PE\0\0L\x01',path)
    need(not re.search(rb'[a-z]:[\\/]users[\\/]',b.lower().replace(b'\0',b'')),'模块含用户路径 '+str(path))
    return b
def basefiles(a):
    paths=[]
    for name,digest in archives.items():
        f=a.archives/name
        need(sha(load(f))==digest,f)
        paths.append(f)
    refs=json.loads((here/'resources.json').read_bytes())
    game={}
    files={}
    with zipfile.ZipFile(paths[0]) as mm,zipfile.ZipFile(paths[1]) as sm:
        for k,(size,h) in refs.items():
            need(re.fullmatch('[a-zA-Z0-9_./-]+',k) and '..' not in k and not k.startswith('/'),k)
            if k.startswith(('left4dead2/','bin/')) or k=='left4dead2.exe':
                game[k]=(size,h)
                continue
            if (here/'templates'/k).is_file():
                b=load(here/'templates'/k)
            elif 'left4dhooks.' in k or 'lux_library.' in k:
                b=load(a.left/k.removeprefix('sourcemod/'))
            elif k.startswith('metamod/'):b=mm.read('addons/'+k)
            else:
                b=sm.read('cfg/sourcemod/sourcemod.cfg' if k=='gamecfg/sourcemod.cfg' else 'addons/'+k)
                if k.endswith('/core.cfg'):b=b.replace(b'"DisableAutoUpdate"\t\t\t"no"',b'"DisableAutoUpdate"\t\t\t"yes"')
                if k.endswith('/maplists.cfg'):b=b.replace(b'addons/sourcemod/configs/',b'addons/tankrun255/sourcemod/configs/')
            if sha(b)!=h:b=b.replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
            need((len(b),sha(b))==(size,h),k)
            files[k]=b
        # 编译器邻接的 include 会影响自动选头。独立目录里只放编译器本身。
        cc=a.out/'sp'
        put(cc/'spcomp.exe',sm.read('addons/sourcemod/scripting/spcomp.exe'))
        header=a.runtime/'sm/plugins/include'
        for name,h in json.loads((here/'sm255.json').read_bytes()).items():
            data=load(header/name)
            if sha(data)!=h:data=data.replace(b'\r\n',b'\n')
            if sha(data)!=h:data=data.replace(b'\n',b'\r\n')
            need(sha(data)==h,'255 头不匹配 '+name)
            put(a.out/'sm255'/name,data)
        need(not (cc/'include').exists() and not (a.out/'sm255/version_auto.inc').exists(),'编译器头目录冲突')
    dest=a.out/'dependency'
    # 仅向补丁脚本提供清单列出的源码。任何额外文件均不进入编译路径。
    pins=json.loads((here/'listen.json').read_bytes())
    for k in pins:put(a.out/'original'/k,load(a.left/'scripting'/k))
    runpy.run_path(str(here/'listen_dependency.py'))['project'](a.out/'original',dest)
    for k,h in pins.items():need(sha(load(dest/k).replace(b'\r\n',b'\n'))==h,k)
    l4d=a.out/'left4dhooks.smx'
    subprocess.run([cc/'spcomp.exe','left4dhooks.sp','-iinclude','-i../sm255','-E','-o../left4dhooks.smx'],cwd=dest,check=True)
    files['sourcemod/plugins/left4dhooks.smx']=load(l4d)
    for name in ('tankrun_firstrock','tankrun_rocktarget','tankrun_wipe'):
        k=name+'.txt'
        files['sourcemod/gamedata/'+k]=load(a.gamedata/k)
    inspect_smx(files['sourcemod/plugins/left4dhooks.smx'])
    files[menu]=a.plugin
    for key,path in {'metamod/bin/server.dll':'mm/server.dll','tr263_trace/bin/tr263_trace.dll':'trace/tr263_trace.dll',
                     'sourcemod/extensions/tr263_f12.ext.dll':'extension/tr263_f12.ext.dll'}.items():
        b=module(a.native/path)
        need(('tankrun_js' if a.mode=='direct' else 'tankrun255').encode('utf-16le') in b,key)
        files[key]=b
    for kind,names in [('bin','sourcemod.2.l4d2 sourcemod.logic sourcemod_mm sourcepawn.jit.x86'),
                       ('extensions','bintools.ext dhooks.ext regex.ext sdkhooks.ext.2.l4d2 sdktools.ext.2.l4d2 topmenus.ext')]:
        for name in names.split():
            k=f'sourcemod/{kind}/{name}.dll'
            files[k]=module(a.runtime/'obj/package/addons'/k)
    cfg=b'tankrun_js' if a.mode=='direct' else b'tankrun255'
    need(b'exec '+cfg+b'/sourcemod.cfg' in files['sourcemod/bin/sourcemod.2.l4d2.dll'],'SM 模式不匹配')
    need(len(files)==237 and len(game)==10,'组件集合不符')
    return game,files
def info(b):
    anchor=b'\t\tSearchPaths\r\n\t\t{\r\n'
    add=b'\t\t\tGameBin\t\t\t\t|gameinfo_path|addons/tankrun_js/metamod/bin\r\n'
    need(b.count(anchor)==1 and b'tankrun_js' not in b,'gameinfo')
    return b.replace(anchor,anchor+add)
def direct(a,game,files):
    raw=load(a.gameinfo)
    need((len(raw),sha(raw))==game[gameinfo],'只接受匹配的原始 gameinfo.txt')
    data={gameinfo:info(raw)}
    data['left4dead2/addons/tankrun_js.vdf']=files.pop('entry.template').replace(b'tankrun255',b'tankrun_js')
    data['left4dead2/cfg/tankrun_js/sourcemod.cfg']=files.pop('gamecfg/sourcemod.cfg')
    files.pop('sourcemod/data/tr251-listen-255.txt')
    files.pop('gamecfg/start.cfg')
    for key,b in files.items():
        if key in ('metamod/metaplugins.ini','sourcemod/configs/maplists.cfg'):
            need(b.count(b'tankrun255')==2,key)
            b=b.replace(b'tankrun255',b'tankrun_js')
        data['left4dead2/addons/tankrun_js/'+key]=b
    game.update({k:(len(v),sha(v)) for k,v in data.items()})
    rows=['    {LR"('+k.replace('/','\\')+')",'+str(n)+'UL,"'+h+'"},' for k,(n,h) in sorted(game.items())]
    put(a.out/'checks.inc',('static constexpr Pin pins[]={\n'+'\n'.join(rows)+'\n};\n').encode())
    put(a.out/'optional.inc',b'\n')
    boot=here/'direct/boot'
    os.environ['TR263_SDK_CACHE']=str(a.tools)
    build=runpy.run_path(str(boot/'sdk_build.py'))['build']
    dll=module(build(boot/'steam.cpp',a.out/'boot',a.api,'TankRun255',more=['/I'+str(a.out)]))
    need(b'0.52.8' in dll and b'TR305_LocalClock' not in dll and b'-insecure' in dll,'启动接口')
    data['bin/neko/plugins/TankRun255.dll']=dll
    for name in ['metamod','metamod_x64','l4dtoolz']:data['left4dead2/addons/'+name+'.vdf-remove']=b''
    data['documentation/TankRun.jsgme']='本机离线，单次 -insecure，仅单独启用，退出后停用。用户本地装配，请勿分发。'.encode('gbk')
    data['documentation/maps.txt']=load(boot/'maps.txt')
    for key,b in data.items():put(a.out/'JS-MODS'/title/key,b)
    return {'JS-MODS/'+title+'/'+k:v for k,v in data.items()}
def manager(a,game,files):
    cat=''.join(f'G\t{n}\t{h}\t{k}\n' for k,(n,h) in sorted(game.items()))
    cat+=''.join(f'P\t{len(v)}\t{sha(v)}\t{k}\n' for k,v in sorted(files.items()))
    payload=a.out/'Payload.zip'
    src=here/'manager'
    with zipfile.ZipFile(payload,'x') as z:
        def add(k,v):z.writestr(zipfile.ZipInfo(k,(2026,12,26,1,0,0)),v,zipfile.ZIP_DEFLATED)
        for k,v in sorted(files.items()):add('data/'+k,v)
        add('args',load(src/'args.txt'))
        add('index',cat.encode())
    digest=sha(load(payload))
    put(a.out/'Kit.cs',('namespace TankRun { internal static class KitId {public const string Value="'+digest+'";} }\n').encode())
    compile_cs=runpy.run_path(str(src/'compile.py'))['compile']
    for trial in (True,False):compile_cs(a.out,src,tests=trial)
    with (a.out/'tests.txt').open('xb') as log:
        subprocess.run([a.out/'Trials.exe'],cwd=a.out,check=True,stdout=log,stderr=subprocess.STDOUT)
    print(load(a.out/'tests.txt').decode('utf8').splitlines()[-1])
    exe=a.out/'TankRun255.exe'
    need(digest.encode() in subprocess.check_output([exe,'--kit-check'],cwd=a.out),'嵌入验证失败')
    return {exe.name:load(exe)}
def main():
    need(__debug__,'请勿用 -O')
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('mode',choices=['direct','standalone'])
    for k in ['out','smx','gamedata','archives','left','native','runtime','tools','api','gameinfo']:
        ap.add_argument('--'+k,type=lambda x:Path(x).resolve(),required=k not in ['tools','api','gameinfo'])
    ap.add_argument('--sha256',required=True)
    a=ap.parse_args()
    if a.mode=='direct' and not all([a.tools,a.api,a.gameinfo]):ap.error('Direct 需要 --tools --api --gameinfo')
    sys.stdout.reconfigure(encoding='utf-8')
    need(not any(a.out.is_relative_to(d) for d in [here,a.left,a.native,a.runtime,a.archives,a.gamedata]),'请使用独立新输出')
    for d in [a.archives,a.left,a.native,a.runtime,a.gamedata,a.smx.parent,a.out,a.api,a.tools,
              a.gameinfo.parent if a.gameinfo else None]:
        if d is None:continue
        need(not any((f/'left4dead2.exe').is_file() or (f/'srcds.exe').is_file() for f in [d,*d.parents]),'请在游戏外装配')
    if a.smx.parent.name.lower() in ('direct','standalone','standard'):
        need(a.smx.parent.name.lower()==a.mode,'目录与版本不符')
    a.plugin=load(a.smx)
    need(sha(a.plugin)==a.sha256.lower(),'菜单摘要不符')
    image=inspect_smx(a.plugin)
    need(b'2.6.0\0' in image and b'TR263_CurrentCapacity\0' in image,'需要 2.6.0 个人房主主件')
    need((b'tr305Table\0' in image)==(a.mode=='direct'),'主件与平台模式不匹配')
    a.out.mkdir(parents=True)
    game,files=basefiles(a)
    data=(direct if a.mode=='direct' else manager)(a,game,files)
    for key,b in data.items():need(load(a.out/key)==b,key)
    put(a.out/'SHA256SUMS.txt',''.join(f'{sha(v)}  {k}\n' for k,v in sorted(data.items())).encode())
    print(a.mode,'SMX',sha(a.plugin),'输出',len(data))
if __name__=='__main__':main()
