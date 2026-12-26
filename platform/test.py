# SPDX-License-Identifier: GPL-3.0-only
"""只在新建合成目录内模拟 Direct 的文件切换，绝不运行游戏、管理器或 JSGME。"""
import argparse, hashlib, json, re, runpy, sys, zipfile
from pathlib import Path
here=Path(__file__).resolve().parent
pack=runpy.run_path(str(here/'pack.py'))
sha,need,put=map(pack.get,['sha','need','put'])
def inventory(root):
    return {p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
def verify(root,items):
    expect=''.join(f'{sha(b)}  {k}\n' for k,b in sorted(items.items()))
    need(expect==(root/'SHA256SUMS.txt').read_text('utf8'),'摘要或文件集合不符')
def reject(action):
    try:action()
    except (ValueError,FileExistsError):return
    raise AssertionError('应当拒绝')
def direct(root,work):
    sub='JS-MODS/'+pack['title']+'/'
    data=inventory(root/sub)
    need(len(data)==242,'Direct 文件数')
    verify(root,{sub+k:v for k,v in data.items()})
    for k in data:
        need(re.fullmatch(r'[a-zA-Z0-9_./-]+',k) and '..' not in k and not k.startswith('/'),k)
    pins=re.findall(r'\{LR"\(([^)]+)\)",(\d+)UL,"([a-f0-9]{64})"\}',(root/'checks.inc').read_text('ascii'))
    actual={k.replace('\\','/'):(int(n),h) for k,n,h in pins}
    refs=json.loads((here/'resources.json').read_bytes())
    want={k:tuple(v) for k,v in refs.items() if k.startswith(('bin/','left4dead2/')) or k=='left4dead2.exe'}
    for key,b in data.items():
        if key.startswith('documentation/') or key.endswith('.vdf-remove') or key=='bin/neko/plugins/TankRun255.dll':continue
        want[key]=(len(b),sha(b))
    need(actual==want and len(pins)==len(want)==245,'启动检查表与装配内容不一致')
    need(sorted(Path(k).name for k in data if k.endswith('.smx'))==['left4dhooks.smx','tankdirector_menu.smx'],'插件集合')
    for k,b in data.items():
        if k.endswith('.smx'):pack['inspect_smx'](b)
    need(sha(data[pack['gameinfo']])=='a3daaec9e4692e909cf3e7aff5a4fdebdcef8594de1384c6efe78a5bbcad0d07','GameBin')
    reject(lambda:pack['info'](data[pack['gameinfo']]))
    reject(lambda:pack['info'](b'unknown'))
    reject(lambda:pack['inspect_smx'](b'FFPS'))
    # 以下所有移动和撤销仅限本次创建的测试文件，不接受游戏路径。
    work.mkdir()
    game=work/'fixture'
    before={'left4dead2/cfg/config.cfg':b'user','left4dead2/addonlist.txt':b'addons',
        'left4dead2/addons/tankrun_js/sourcemod/data/tr251-listen-255.txt':b'TR251 255 37\n',
        'left4dead2/addons/tankrun_js/sourcemod/configs/tankrun_control_settings.cfg':b'saved',
        'left4dead2/gameinfo.txt':b'fixture'}
    for g in range(3):
        for suffix in ['settings.cfg','originals.cfg','preset8.cfg','preset8.cfg.deleted','preset8.cfg.bak']:
            before[f'left4dead2/addons/tankrun_js/sourcemod/configs/tankrun_g{g}_{suffix}']=f'keep {g} {suffix}'.encode()
    removed={'left4dead2/addons/'+x+'.vdf' for x in ('metamod','metamod_x64','l4dtoolz')}
    before.update({k:k.encode() for k in removed})
    for k,v in before.items():put(game/k,v)
    ids={k:(game/k).stat().st_ino for k in before}
    def switch(turn,cut):
        log=[]
        for k,b in sorted(data.items()):
            if k.startswith('documentation/'):continue
            key=k.removesuffix('-remove')
            target=game/key
            saved=work/turn/key
            if target.exists():
                need(key in removed or key==pack['gameinfo'],key)
                saved.parent.mkdir(parents=True,exist_ok=True)
                target.rename(saved)
            changed=k==key
            if changed:put(target,b)
            else:need(key in removed and b==b'',key)
            log.append((target,saved,b,changed))
            if len(log)==cut:break
        return log
    def recover(log):
        for target,saved,b,changed in log:
            need(target.read_bytes()==b if changed else not target.exists(),'运行时修改，停止撤销')
        for target,saved,b,changed in reversed(log):
            if changed:target.unlink()
            if saved.exists():saved.rename(target)
        need(inventory(game)==before and all((game/k).stat().st_ino==v for k,v in ids.items()),'原文件未复原')
    for cut in [1,70,180]:recover(switch('step'+str(cut),cut))
    log=switch('full',None)
    need(all(not (game/k).exists() for k in removed),'VDF')
    need(all((game/k).read_bytes()==v for k,v in before.items() if k not in removed and k!=pack['gameinfo']),'用户文件')
    changed=game/pack['gameinfo']
    changed.write_bytes(b'foreign')
    reject(lambda:recover(log))
    need(changed.read_bytes()==b'foreign','冲突保护')
    changed.write_bytes(data[pack['gameinfo']])
    recover(log)
    recover(switch('again',None))
    print('Direct 通过，242 个文件、245 项启动检查、三次中断和完整切换恢复。')
def manager(root):
    exe=(root/'TankRun255.exe').read_bytes()
    verify(root,{'TankRun255.exe':exe})
    raw=(root/'Payload.zip').read_bytes()
    need(raw in exe,'缺少内嵌包')
    with zipfile.ZipFile(root/'Payload.zip') as z:
        pins=z.read('index').decode().splitlines()
        need(len(pins)==247 and len(z.namelist())==239,'组件数')
        for row in pins:
            kind,n,h,k=row.split('\t')
            if kind=='G':continue
            b=z.read('data/'+k)
            need((str(len(b)),sha(b))==(n,h),k)
            if k.endswith('.smx'):pack['inspect_smx'](b)
    need('PASS 219 checks with synthetic data only' in (root/'tests.txt').read_text('utf8'),'安装回退测试')
    print('独立版通过，内嵌包一致，已核对 219 项合成测试的完成标记。')
def compare_menu(a):
    root=a.direct/'JS-MODS'/pack['title']/'left4dead2/addons/tankrun_js'
    with zipfile.ZipFile(a.standalone/'Payload.zip') as z:
        for mode in ('direct','standalone'):
            def installed(k):
                return (root/k).read_bytes() if mode=='direct' else z.read('data/'+k)
            menu=installed(pack['menu'])
            need(menu==(a.gameplay/'plugins'/mode/'tankdirector_menu.smx').read_bytes(),mode+' 菜单内容有差异')
            for k in ('tankrun_firstrock.txt','tankrun_rocktarget.txt','tankrun_wipe.txt'):
                need(installed('sourcemod/gamedata/'+k)==(a.gameplay/'gamedata'/k).read_bytes(),k)
            print(mode,'主件和三个 gamedata 文件逐字节相同，主件 SHA-256',sha(menu))
def main():
    sys.stdout.reconfigure(encoding='utf-8')
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ('direct','standalone','work'):ap.add_argument('--'+name,required=True,type=lambda x:Path(x).resolve())
    ap.add_argument('--gameplay',type=lambda x:Path(x).resolve(),help='比对两份主件及 gamedata 的原始目录')
    a=ap.parse_args()
    for d in [here,a.direct,a.standalone]:need(not a.work.is_relative_to(d),'需独立新测试目录')
    need(not any((d/'left4dead2.exe').exists() or (d/'srcds.exe').exists() for d in a.work.parents),'请在游戏外测试')
    direct(a.direct,a.work)
    manager(a.standalone)
    if a.gameplay:compare_menu(a)
if __name__=='__main__':main()
