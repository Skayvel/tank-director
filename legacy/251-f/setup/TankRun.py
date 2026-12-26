# SPDX-License-Identifier: GPL-3.0-or-later
"""TR251-d Win32 isolated deployment. Dry run by default."""
import argparse
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parent
ADDONS=ROOT/'left4dead2/addons'
SAVED=ADDONS/'sourcemod/data/tr251-slots.txt'


def settings(path=SAVED):
    if not path.exists():
        if path.with_suffix('.bak').exists(): raise ValueError('发现未恢复的 tr251-slots.bak，请先核对')
        return 255,0
    text=path.read_text(encoding='ascii')
    match=re.fullmatch(r'TR251 ([1-9][0-9]{1,2}) (0|[1-9][0-9]{0,2})\n?',text)
    if not match: raise ValueError('tr251-slots.txt 格式错误')
    total,goal=map(int,match.groups())
    if not 33<=total<=255 or not 0<=goal<total: raise ValueError('保存的总槽或目标超界')
    return total,goal

def plan(slots,tick,solo,goal,lab):
    if not 33<=slots<=255 or tick not in (30,100,128) or not 0<=goal<slots:
        raise ValueError('要求 33–255 总槽，目标须小于总槽，tick 仅 30/100/128')
    cfg='tr_native'+('_lab' if lab else '')+('_solo' if solo else '')+'.cfg'
    return ['-console','-tr251_managed','-game','left4dead2','-ip','127.0.0.1','-port','27035','+sv_lan','1',
            '-tr_native_slots',str(slots),'-tr_tick',str(tick),
            *(['-tr_solo_full'] if solo else []),*(['-tr244_lab'] if lab else []),
            '+mp_gamemode','tankrun','+servercfgfile',cfg,'+tr251_allocate','+map','c2m2_fairgrounds']

# The bundle stays outside the dedicated copy. Never replace game DLLs.
import hashlib,json,os,subprocess,shutil,contextlib
BASE={
 'bin/dedicated.dll':'cae991b4ccf7aa94df2b057dbc252fdb5fbe6abde90fce051744aa1f2175f6b4',
 'srcds.exe':'acf716595c71b47913e86e5e33f07deeb9ec6c8e08265cc6f18e9ae371230cd7',
 'bin/engine.dll':'d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3',
 'bin/tier0.dll':'63d4bc489dfd43045d8b2cc8feada92736736cdcae20c3de0ce1e491c1358d9c',
 'bin/vstdlib.dll':'37d0c98ddfe7fa199d741dfc24526eb435f71f66d2d0e3d0500c4c1be33cb6c5',
 'left4dead2/bin/server.dll':'6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950',
 'left4dead2/gameinfo.txt':'e1d1bae00e7de0d3ec6fd2b335ec5377be0ef1b94a17f6a2df6d2496403ee887'}
GAME='left4dead2/gameinfo.txt'
def digest(p):
    with p.open('rb') as fp:return hashlib.file_digest(fp,'sha256').hexdigest()

def require(test,message):
    if not test: raise ValueError(message)

def bundle(home=ROOT):
    index=json.loads((home/'runtime.json').read_text(encoding='utf8'))
    files=index['files']
    for k,v in files.items():
        require(k.startswith('left4dead2/') and '..' not in k and '\\' not in k,'非法路径')
        require(digest(home/'payload'/k)==v,'包内文件不匹配 '+k)
    return files,index['lab']

def check_base(root):
    for k in [".","bin","left4dead2","left4dead2/bin",*BASE]:
        q=root/k
        require(not (getattr(q.lstat(),'st_file_attributes',0)&1024),'拒绝重定向文件或目录 '+k)
    for k,h in BASE.items():
        p=root/k
        require(p.is_file() and digest(p)==h,'缺件或专服版本不符 '+k)
    for k in ['left4dead2/cfg/autoexec.cfg','left4dead2/cfg/server.cfg']:
        p=root/k
        require(not p.exists() or not p.read_bytes().strip(),'需要空白隔离配置 '+k)
    return root/'left4dead2/addons'

# Included into TankRun.py at build time, no external imports needed.
import stat,math
SCHEMA={'tankrun_auto_spawn': [1, 1, 0.0, 1.0], 'tankrun_auto_interval': [1, 0, 0.5, 600.0], 'tankrun_auto_limit': [1, 1, 0.0, 254.0], 'tankrun_rotate_oldest': [1, 1, 0.0, 1.0], 'tankrun_fast_slot_reclaim': [1, 1, 0.0, 2.0], 'tankrun_auto_double': [1, 1, 0.0, 1.0], 'tankrun_auto_count': [1, 1, 1.0, 2147483520.0], 'tankrun_spawn_mode': [1, 1, 0.0, 4.0], 'tankrun_tank_health': [1, 1, 0.0, 20000.0], 'tankrun_tank_maxhealth': [1, 1, 0.0, 20000.0], 'tankrun_mode_health_sync': [1, 1, 0.0, 1.0], 'tankrun_tank_damage_scale': [1, 0, 0.1, 10.0], 'tankrun_fire_damage_scale': [1, 0, 0.0, 10.0], 'tankrun_speed_scale': [1, 0, 0.5, 2.0], 'tankrun_claw_damage_scale': [1, 0, 0.05, 10.0], 'tankrun_claw_block_hit': [1, 1, 0.0, 1.0], 'tank_swing_range': [0, 0, 16.0, 500.0], 'tank_attack_range': [0, 0, 0.0, 500.0], 'tank_fist_radius': [0, 0, 0.0, 200.0], 'tank_swing_interval': [0, 0, 0.1, 10.0], 'tank_swing_fast_interval': [0, 0, 0.1, 10.0], 'tank_swing_miss_interval': [0, 0, 0.1, 10.0], 'tank_windup_time': [0, 0, 0.0, 5.0], 'tank_swing_duration': [0, 0, 0.0, 5.0], 'z_tank_attack_interval': [0, 0, 0.1, 10.0], 'tankrun_rock_types': [1, 1, 0.0, 15.0], 'tankrun_rock_no_turn': [1, 1, 0.0, 1.0], 'tankrun_rock_keep_loft': [1, 1, 0.0, 1.0], 'tankrun_rock_after_delay': [1, 0, 0.0, 1.5], 'tankrun_rock_cancel_clear_stamina': [1, 1, 0.0, 1.0], 'tankrun_rock_recovery': [1, 0, 0.0, 3.0], 'tankrun_rock_enabled': [1, 1, 0.0, 1.0], 'tankrun_rock_min_delay': [1, 0, 0.0, 60.0], 'tankrun_rock_force_scale': [1, 0, 0.2, 3.0], 'z_tank_throw_interval': [0, 0, 0.0, 999999.0], 'tank_throw_min_interval': [0, 0, 0.0, 120.0], 'z_tank_throw_fail_interval': [0, 0, 0.0, 120.0], 'tank_throw_allow_range': [0, 0, 0.0, 5000.0], 'z_tank_throw_force': [0, 0, 0.0, 3000.0], 'tank_throw_lead_time_factor': [0, 0, 0.0, 5.0], 'tank_throw_loft_rate': [0, 0, 0.0, 1.0], 'tank_throw_max_loft_angle': [0, 0, 0.0, 89.0], 'tank_throw_aim_error': [0, 0, 0.0, 500.0], 'tank_rock_overhead_percent': [0, 0, 0.0, 100.0], 'tankrun_target_mode': [1, 1, 0.0, 4.0], 'tankrun_target_fixed': [1, 1, 0.0, 255.0], 'tankrun_target_skip_incap': [1, 1, 0.0, 1.0], 'tankrun_target_hysteresis': [1, 0, 0.0, 2000.0], 'tankrun_target_scan': [1, 0, 0.1, 5.0], 'tankrun_firstrock_enabled': [1, 1, 0.0, 1.0], 'tankrun_firstrock_allow_props': [1, 1, 0.0, 1.0], 'tankrun_firstrock_quick_throw': [1, 1, 0.0, 1.0], 'tankrun_firstrock_quick_range': [1, 0, 0.0, 1000.0], 'tankrun_firstrock_timeout': [1, 0, 0.0, 30.0], 'tankrun_firstrock_attempts': [1, 1, 1.0, 5.0], 'tankrun_ai_only': [1, 1, 0.0, 1.0], 'tankrun_spawn_visibility': [1, 1, 0.0, 2.0], 'tankrun_spawn_min_dist': [1, 0, 0.0, 5000.0], 'tankrun_spawn_max_dist': [1, 0, 100.0, 10000.0], 'tankrun_spawn_attempts': [1, 1, 1.0, 20.0], 'tankrun_spawn_fallback': [1, 1, 0.0, 1.0], 'tankrun_human_seats': [1, 1, 0.0, 1.0], 'tankrun_afk_timeout': [1, 1, 0.0, 3600.0], 'tankrun_skip_intro': [1, 1, 0.0, 2.0], 'tankrun_fast_wipe': [1, 1, 0.0, 2.0], 'tankrun_wipe_delay': [1, 0, 0.5, 7.0], 'tankrun_no_friendly_fire': [1, 1, 0.0, 1.0], 'tankrun_no_water_slowdown': [1, 1, 0.0, 1.0], 'tankrun_rock_target_glow': [1, 1, 0.0, 1.0], 'tankrun_deaths_door': [1, 1, 0.0, 1.0], 'tankrun_bait_rock_slay': [1, 1, 0.0, 1.0], 'tankrun_bait_punch_slay': [1, 1, 0.0, 1.0], 'z_spawn_range': [0, 0, 200.0, 10000.0], 'z_spawn_safety_range': [0, 0, 0.0, 5000.0], 'z_finale_spawn_tank_safety_range': [0, 0, 0.0, 5000.0], 'nb_allow_avoiding': [0, 1, 0.0, 1.0], 'nb_allow_climbing': [0, 1, 0.0, 1.0], 'tank_stuck_failsafe': [0, 1, 0.0, 1.0], 'tank_stuck_time_choose_new_target': [0, 0, 0.0, 30.0], 'tank_stuck_time_suicide': [0, 0, 0.0, 60.0], 'tank_visibility_tolerance_suicide': [0, 0, 0.0, 120.0], 'tankrun_rock_pairing': [1, 1, 0.0, 1.0], 'tankrun_rock_glow': [1, 1, 0.0, 1.0], 'tankrun_player_limit': [1, 1, -1.0, 31.0], 'tankrun_capacity_enabled': [1, 1, 0.0, 1.0], 'tankrun_claw_types_idle': [1, 1, 0, 7], 'tankrun_claw_types_rock': [1, 1, 0, 7], 'tankrun_claw_range_idle': [1, 0, 0, 500], 'tankrun_claw_range_rock': [1, 0, 0, 500], 'tankrun_rock_view_undercut': [1, 1, 0, 2], 'tankrun_rock_view_onehand': [1, 1, 0, 2], 'tankrun_rock_view_hip': [1, 1, 0, 2], 'tankrun_rock_view_twohand': [1, 1, 0, 2]}
SM='left4dead2/addons/sourcemod/'
TEMP=SM+'gamedata/left4dhooks.temp.txt'
README='left4dead2/addons/readme.txt'
STOCK='106a2f5dd1785e3c1b78abbd8f6433c8e787f8bdb07445e3072f73a597d1ea06'

def plain(p):
    try:s=p.lstat()
    except FileNotFoundError:return False
    require(not getattr(s,'st_file_attributes',0)&1024 and
            (stat.S_ISDIR(s.st_mode) or (stat.S_ISREG(s.st_mode) and s.st_nlink==1)), '拒绝链接或异常路径 '+str(p))
    return True

def rootcheck(p):
    require(p.is_absolute() and len(p.drive)==2 and '..' not in p.parts,'仅支持本地绝对路径')
    for q in [*reversed(p.parents),p]:require(plain(q) and q.is_dir(),'无效根目录')
    for k in ['left4dead2',GAME,'left4dead2/gameinfo.tr251-original','left4dead2/gameinfo.tr251-new']:plain(p/k)
    return p

def scan(root):
    rootcheck(root)
    for name,h in [('left4dead2.exe','c1007187e05ed681173b1c44c043980edf72dfcb2183ad90ec8e6d874d1b14e3'),
                   ('left4dead2/bin/client.dll','4d01ed9fb856d57ce549b8587c386f361083ee581b001295fac0eff4c835d52d')]:
        if name.startswith('left'):plain(root/'left4dead2/bin')
        if plain(root/name):require(digest(root/name)==h,'非专服入口或混装 '+name)
    for k in ['bin','left4dead2/bin',*BASE]:plain(root/k)
    todo=[root/'left4dead2/addons',root/'left4dead2/cfg']
    while todo:
        p=todo.pop()
        if not plain(p):continue
        require(p.is_dir(),'目录被占用 '+str(p))
        for q in p.iterdir():
            require(plain(q),'文件变化')
            if q.is_dir():todo.append(q)
            else:yield q

def temp_ok(p):
    if p.stat().st_size!=3598:return False
    b,n=re.subn(rb'(?<=\\x68)(?:\\x[A-F0-9]{2}){4}(?=(?:\\x68)?")',b'@'*16,p.read_bytes())
    return n==4 and hashlib.sha256(b).hexdigest()=='74e97cf9643d5db4f111d0250bbb8aa5255accba7e4db223e46ed4ecf3d34b7b'

def cfg_ok(p,kind):
    if not 0<p.stat().st_size<=65536:return False
    lines=p.read_text(encoding='utf8').removesuffix('\n').split('\n')
    if not 3<=len(lines)<1024 or lines[0]!='#version=1' or lines[-1]!='#end':return False
    keys=set()
    for line in lines[1:-1]:
        if len(line.encode())>508:return False
        k,sep,x=line.partition('=')
        if not sep or k in keys:return False
        keys.add(k)
        if k=='#name' and kind.startswith('preset') and 0<len(x.encode())<64 and x==x.strip() and x.isprintable():continue
        if k not in SCHEMA or not re.fullmatch(r'[+-]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?',x):return False
        plugin,integer,low,high=SCHEMA[k]
        number=float(x)
        if kind=='settings' and not plugin:return False
        if not low<=number<=high or integer and not number.is_integer():return False
        if k=='tankrun_auto_interval' and number<=0:return False
    return bool(keys-{'#name'}) and (not kind.startswith('preset') or '#name' in keys)

def known(p,key):
    if key==TEMP:return temp_ok(p)
    if not key.startswith(SM):return False
    sub=key[len(SM):]
    if re.fullmatch(r'logs/(?:(?:L|errors_)[0-9]{8}\.log|tankrun_control\.log|tankrun_control_dump\.txt)',sub):return True
    if sub in ('data/tr251-slots.txt','data/tr251-slots.bak'):
        if p.stat().st_size>32:return False
        settings(p)
        return True
    m=re.fullmatch(r'configs/tankrun_control_(originals|settings|preset[1-8])\.cfg(\.bak|\.deleted)?',sub)
    if not m:return False
    kind,suffix=m.groups()
    if suffix=='.deleted' and not kind.startswith('preset'):return False
    if suffix=='.bak' and not (p.with_suffix('').is_file() or (kind.startswith('preset') and p.with_suffix('.deleted').is_file())):return False
    return cfg_ok(p,kind)

def preflight(root,files,install=False,stock=False):
    found=list(scan(root))
    addons=check_base(root)
    for p in found:
        k=p.relative_to(root).as_posix()
        if k in files:continue
        if k.startswith('left4dead2/cfg/'):
            if k=='left4dead2/cfg/sourcemod/left4dhooks.cfg':
                require(digest(p)=='385edc752051ecc9ec52d8b4ca87e4e1210be6896bd7364c2b8a3289d85025b6','未知 Left4DHooks 配置')
            elif k.lower().startswith(('left4dead2/cfg/sourcemod/','left4dead2/cfg/tr_native')):raise ValueError('未知配置 '+k)
            continue
        if install and stock and k==README and digest(p)==STOCK:continue
        require(known(p,k),'冲突或未知组件 '+k)
    for k,h in files.items():
        p=root/k
        if install:require(not p.exists(),'禁止覆盖 '+k)
        elif k.endswith('/configs/admins_simple.ini'):require(p.is_file(),'缺少管理员文件')
        else:require(p.is_file() and digest(p)==h,'缺失或版本冲突 '+k)
    return settings(addons/'sourcemod/data/tr251-slots.txt')


def install(root,home=ROOT):
    files,lab=bundle(home)
    preflight(root,files,True)
    created=[]
    try:
        for k in files:
            p=root/k
            p.parent.mkdir(parents=True,exist_ok=True)
            with (home/'payload'/k).open('rb') as src,p.open('xb') as dst:
                created.append(p)
                shutil.copyfileobj(src,dst)
        preflight(root,files)
    except BaseException:
        for p in reversed(created):p.unlink(missing_ok=True)
        raise

def patched(data):
    out,count=re.subn(rb'(?im)^([ \t]*SearchPaths[ \t]*\r?\n[ \t]*\{[ \t]*\r?\n)',rb'\1\t\t\tGameBin\t\t\t|gameinfo_path|addons/metamod/bin\r\n',data)
    require(count==1,'无法唯一定位 SearchPaths')
    return out

def restore(root):
    info=root/GAME
    backup=info.with_suffix('.tr251-original')
    require(backup.is_file() and digest(backup)==BASE[GAME],'找不到正确备份')
    original=backup.read_bytes()
    require(info.read_bytes() in (original,patched(original)),'gameinfo 已被第三方改写，保留备份')
    os.replace(backup,info)

@contextlib.contextmanager
def gamebin(root):
    info=root/GAME
    backup=info.with_suffix('.tr251-original')
    tmp=info.with_suffix('.tr251-new')
    require(digest(info)==BASE[GAME] and not backup.exists() and not tmp.exists(),'检查上次 GameBin 恢复状态')
    old=info.read_bytes()
    new=patched(old)
    with backup.open('xb') as f:f.write(old)
    try:
        with tmp.open('xb') as f:f.write(new)
        os.replace(tmp,info)
        yield
    finally:
        if tmp.is_file() and tmp.read_bytes()==new:tmp.unlink()
        restore(root)

def main():
    a=argparse.ArgumentParser(allow_abbrev=False)
    a.add_argument('--root',type=Path)
    a.add_argument('--slots',type=int)
    a.add_argument('--tick',type=int,choices=(30,100,128),default=100)
    a.add_argument('--solo-full',action='store_true')
    m=a.add_mutually_exclusive_group()
    for key in ['install','show','start','restore']:m.add_argument('--'+key,action='store_true')
    args=a.parse_args()
    try:
        root=rootcheck(args.root) if args.root else None
        if args.restore:
            require(root,'需要 --root')
            restore(root)
            return
        files,lab=bundle()
        if args.show: total,goal=255,0
        else:
            require(root,'用 --root 指定全新专服副本，或 --show 只看计划')
            if args.install:
                require(args.slots is None,'安装阶段不设置槽数')
                install(root)
            total,goal=preflight(root,files)
        if args.slots is not None:
            if not args.show and (root/'left4dead2/addons/sourcemod/data/tr251-slots.txt').exists():
                require(total==args.slots,'显式总槽与已存值冲突')
            total=args.slots
        flags=plan(total,args.tick,args.solo_full,goal,lab)
        print('LAB' if lab else 'Native','计划总槽',total,'单席理论上限',total-(1 if args.solo_full else 2),'目标',goal,flush=True)
        print(subprocess.list2cmdline(flags),flush=True)
        if args.start:
            import sys
            code=None
            try:
                with gamebin(root):
                    child=subprocess.Popen([str(root/'srcds.exe'),*flags],cwd=root)
                    while True:
                        try:
                            code=child.wait()
                            break
                        except KeyboardInterrupt:
                            print('等待专服进程退出后恢复 GameBin',flush=True)
            except (OSError,ValueError,KeyError) as error:
                if code is None:
                    raise
                print(f'专服退出码 {code} (0x{code & 0xffffffff:08X})。GameBin 恢复失败：{error}',
                      file=sys.stderr,flush=True)
                print('请勿重启。保留备份，确认专服已退出并排除占用或改写后，用同一根目录执行 --restore，再干跑核对。',
                      file=sys.stderr,flush=True)
                # Never replace a failed child status with the cleanup error.
                raise SystemExit(code if code != 0 else 2)
            if code != 0:
                print(f'专服异常退出，退出码 {code} (0x{code & 0xffffffff:08X})。gameinfo.txt 已恢复。请核对专服日志和 Windows 应用程序事件。',
                      file=sys.stderr,flush=True)
            else:
                print('专服退出码 0，gameinfo.txt 已恢复。',flush=True)
            raise SystemExit(code)
        print('只校验包和参数，未启动' if args.show else '预检通过，未启动')
    except (OSError,ValueError,KeyError) as e:a.error(str(e))
if __name__=='__main__':main()
