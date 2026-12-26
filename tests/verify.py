# SPDX-License-Identifier: GPL-3.0-or-later
"""检查路由、参数归属、字节预算和产物。可选参数是另一份构建的 plugins 目录。"""
from pathlib import Path
import re,struct,sys,zlib,csv,hashlib,json
assert __debug__
here=Path(__file__).resolve().parent
root=here.parent
src=root/'scripting/tankrun'
def read(p):return p.read_text('utf-8-sig')
def load(f):return read(src/('tr_'+f+'.inc'))
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def part(s,n):
    i=re.search(r'(?m)^(?:public )?\w+ '+n+r'\(',s).start()
    return s[i:s.index('\n}',i)+2]
core,cfg,ui,diag,menu,route,slots=map(load,['core','config','actions','diag','menu','routes','slots'])
main=read(src.parent/'tankdirector_menu.sp')
commands=dict(re.findall(r'Reg(?:Console|Admin)Cmd\("sm_(\w+)", (\w+)',diag))
assert all(commands[n]=='Command_TankMenu' for n in ('tank','tank1','tankmenu'))
for i in (1,2,3):
    cmd=commands['tank'+str(i)]
    assert re.findall(r'TR_OpenGroup\(client, (\d)\)',part(ui if i==3 else diag,cmd))==[str(i)]
for name in 'status diag dump params spawn clear kill set restore preset debug log reload help'.split():
    assert 'tank_'+name in commands
assert 'sm_zs' in diag and '"sm_jg"' in read(src.parent/'tankrun_human_seats.sp')
assert 'TR_ApplySessionConVars();' in main and main.index('TR_ApplySessionConVars();')<main.index('TR251_LoadSettings();')
assert 'TR_ApplyHealthPolicy(tank, "单只菜单", false)' in ui
assert 'syncScript &&' in load('tank')
assert 'TR_ExpireMenus(false)' in main and 'if (resetProfiles) TR_ProfileNewLife(i);' in menu
assert 'TR_SpawnNow(c, TRSP_NATIVE, message, sizeof(message), 1)' in ui
assert 'TR_CurrentMenu(c, menu)' in ui and 'g_MenuTarget[c].Matches(tank)' in ui
assert 'g_View[c].serial[item] == GetClientSerial(arg)' in ui and 'g_View[c].life[item] == g_MenuLife[arg]' in ui
assert 'TR_Danger(pending)' in ui and 'A_Reject' in ui and 'A_Accept' in ui
danger=set(re.findall('A_(\\w+)',part(ui,'TR_Danger')))
assert danger==set('Oldest Newest Clear Kill Heal Hp Health Window Strategy Reset Single HealAll HealthAll SpeedAll Store Load Restore Apply SaveAs Rename Delete Default Original'.split())
assert not danger.intersection(re.findall('A_(\\w+)',part(ui,'TR_ReadAction')))
assert 'TR_InGroup(group, idx)' in part(ui,'TR_HandleChatInput')
assert 'TR_InputCurrent(c)' in ui and 'GetEngineTime() + 30.0' in menu
assert 'strlen(buffer) > 31' in ui and 'TR_SafeName(buffer)' in ui
assert 'TR_Number(buffer, amount, true)' in ui and '214748352' in part(cfg,'TR_Number')
assert 'TR251_Integer(buffer, 0, MaxClients - 1)' in ui and 'g_EditGeneration[c] == g_SettingsGeneration' in ui
assert 'TR_ParamWrite(' not in part(slots,'TR251_Save') and 'TR251_WriteAtCapacity' in part(slots,'TR251_Save')
assert 'TR251_Matches(tmp' in slots and 'TR251_Matches(path' in slots
assert 'TR_StockThrows()' in core and 'return true;' in part(core,'TR_StockThrows')
for key,value in [('tankrun_auto_limit','254'),('tankrun_default_expert','1'),('tankrun_firstrock_quick_throw','1')]:
    assert f'CreateConVar("{key}", "{value}"' in core
for file,digest in json.loads(read(here/'baseline.json')).items():assert sha(src/file)==digest,file

owners={name:int(g)for name,g in re.findall(r'i = TR_FindParamByName\("(\w+)"\);\s+if \(i >= 0\) g_Owner\[i\] = (\d);',cfg)}
rules=list(csv.reader(read(root/'docs/parameters.csv').splitlines()))[1:]
assert len(owners)==len(rules)==92
for g,key,kind,s,p,state in rules:
    assert owners[key]==int(g)
    assert '"'+key+'"' in core,key
    assert (s=='1')==(kind=='PLUGIN' and g!='3')
    assert (p=='1')==(kind!='VSCRIPT' and g!='3' and state!='只读效果')
for func in ['TR_GetPresetName','TR_SaveConfig','TR_DeletePreset','TR_LoadConfig','TR_Originals']:
    assert 'TR_GroupFile(' in part(cfg,func)
assert 'TR_Owns(kind, idx, doc.group)' in part(cfg,'TR_Parse')
assert 'TR_Owns(kind, i, group)' in part(cfg,'TR_LoadConfig') and 'TR_Owns(kind, i, group)' in part(cfg,'TR_SaveConfig')
assert 'TR_InGroup(group, i)' in part(cfg,'TR_Restore')
assert 'TR_OpenConfig(source, kind, old, client, true, group)' in cfg and 'TR_CommitConfig(copy, kind, path, client)' in cfg
assert 'source.values.ContainsKey' in cfg and 'client < 0) strcopy(path, size, old)' in cfg
assert 'TR_CommitConfig(copy, kind, old' not in cfg and 'FileExists(marker)' in cfg and 'TR_Matches(path, doc.before)' in cfg
assert 'tankrun_g%d_%s.cfg' in cfg and 'data/tr251-listen-255.txt' in slots
for func in ('TR_SaveConfig','TR_LoadConfig','TR_DeletePreset','TR_Restore'):
    assert all(x.endswith('group') for x in re.findall(func+r'\(([^;]*)\);',ui))

layout=json.loads(read(here/'layout.json'))
param=dict(re.findall(r'case (M\w+): return TR_FindParamByName\("(\w+)"\);',route))
assert all(owners[v]==int(k[1]) for k,v in param.items())
seen=set()
for page,(width,rows) in layout.items():
    block=route.split('case '+page+':\n        {')[1].split('\n        }')[0]
    assert int(re.search(r'TR_Header\(c, ".*", (\d+)\);',block)[1])==width
    actual=re.findall(r'TR_Row\(c, A_(\w+), "([^"]+)"(?:, (.*?))?\);',block)
    assert len(actual)==len(rows)
    for (op,label,arg),(expected,target) in zip(actual,rows):
        assert label==expected,(page,label,expected)
        if target:
            if target.startswith('preset') and target[-1].isdigit():
                assert op=='Slot' and int(arg)==int(target[-1])
                seen.add(page[:3]+'preset')
            elif target=='tank':assert 'TR_List(' in block
            else:
                assert op=='Go' and arg==page[:3]+target and arg in layout
                seen.add(arg)
        else:assert op!='Go'
        if op in ('Toggle','View','Hint'):
            assert owners[re.search(r'"(\w+)"',arg)[1]]==int(page[1])
        if op=='Quick':
            entry=core.split('"'+param[page]+'", "')
            if page in ('M2_param15','M2_param17'):entry=core.split('TR_ClawRangeParams[i], attackLabel,')
            assert len(entry)>1,page
            assert re.search(r'TR_Quick\(p, ',entry[-1]),page
            values=re.search(r'TR_Quick\(p, (.+?)\);',entry[-1])[1].split(', ')
            if label.startswith('常用值'):assert float(label.split()[1])==float(values[int(arg)]),(page,values,label)
        if op in ('Step','Quick','Flip','Note','Default','Original','Input','All'):assert page in param
    assert 3<=width<=7
assert set(layout)-seen=={'M1_home','M2_home','M3_home','M1_tank'}
print('路由',len(layout),'模板',sum(len(v[1])for v in layout.values()),'静态项，参数',len(owners))

# 10 个物理键，每键至多 ->、数字、点、空格和换行。导航与标题额外预留。
assert '240 / g_View[c].width' in ui and 'sizeof(title), 55' in ui
assert 'menu.Pagination = MENU_NO_PAGINATION' in ui and 'menu.ExitButton = false' in ui
assert 'TR_Nav(c, 9, A_Exit' in ui and 'TR_Nav(c, 8, A_Next' in ui and 'TR_Nav(c, 7, A_Prev' in ui
for label in re.findall('TR_Nav\\(c, \\d, [^;]*?\\);',ui):
    assert all(len(s.encode())<=6 for s in re.findall('"([^"]*)"',label))
worst=55+240+10*6+3*6+8
assert worst<=400
assert core.count('TR_TruncateUtf8(buf, clipped, sizeof(clipped), 230);')==2
chat=230+len('[TankRun] '.encode())
assert chat<254
# 菜单字节预算只适用于主件及其嵌入依赖，独立诊断插件另行编译。
extras = {'tankrun_control.sp', 'tankrun_tick_telemetry.sp', 'tankrun_m08_probe.sp', 'tankrun_spawn_logger_v023.sp'}
for f in src.parent.rglob('*'):
    if f.parent == src.parent and f.name in extras:continue
    if not f.is_file():continue
    s=read(f)
    if f.name=='tankrun_capacity.sp':s=s.split('#if !defined TR_EMBEDDED_CAPACITY\n    ReplyToCommand(client, "[TankCapacity] Enabled=')[0]
    for line in re.findall(r'(?:ReplyToCommand|PrintToChat)\(\w+, "([^"]*)"',s):
        if line=='%s %s':continue
        fixed=re.sub(r'%\.\df','x'*44,line)
        fixed=fixed.replace('%d','x'*11)
        if '%s' in fixed:
            cap={'tr_diag.inc':63+31+95,'tr_native.inc':47,'tr_rock_pair.inc':159}.get(f.name)
            assert cap is not None,(f,line)
            size=len(fixed.replace('%s','').encode())+cap
        else:size=len(fixed.encode())
        assert size<254,(f.name,line,size)
        chat=max(chat,size)
print('Radio 保守上界',worst,'聊天上界',chat)

# 对照开关保留原生投距。预设操作按分组及槽位读写，标题预算不变。
comparison_off='v2.3.3 对照已关，沿用当前设置，保留原生投距'
assert comparison_off in part(cfg,'TR_SetThrowComparison') and '尝试归零' not in part(cfg,'TR_SetThrowComparison')
assert '保留原生最小投距' in part(cfg,'TR_FirstFeedback').split('return;')[0]
assert 'kind == TR_PEND_RENAME ? "改名" : "覆盖"' in part(ui,'TR_HandleChatInput')
assert 'strcopy(g_View[c].name, 32, buffer);' in ui
assert 'case A_Apply: TR_LoadConfig(c, slot, group);' in ui
assert 'case A_Delete: TR_DeletePreset(c, slot, group);' in ui
assert 'TR_SaveConfig(c, slot, g_View[c].name, op == A_Rename, group);' in ui
assert 'TR_GroupFile(TR_PRESET, group, slot' in part(cfg,'TR_GetPresetName')
assert 'TR_GroupFile(TR_PRESET, group, slot' in part(cfg,'TR_DeletePreset')
assert 'TR_GroupFile(kind, group, slot' in part(cfg,'TR_LoadConfig')
assert 'TR_GroupFile(kind, group, slot' in part(cfg,'TR_SaveConfig')
fmt=re.search(r'Format\(g_View\[c\].request, 128, "([^"]*号槽[^"]*)"',part(ui,'TR_Ask'))[1]
for g in (1,2):
    for slot in range(1,9):
        for name in ('中'*10+'A','中'*10+'B','中'*9+'🌊','z'*31):
            old=(fmt%(g,slot,'保存覆盖 '+name)).encode()
            new=(fmt%(g,slot,'覆盖 '+name)).encode()
            assert len(old)==56 and old[:53].endswith(name.encode())
            assert len(new)==50 and new.decode().endswith(name+'？')
print('覆盖提示含全名和问号，最长 50 字节')

def unpack(f):
    d=f.read_bytes()
    assert d[:4]==b'FFPS'
    pos=struct.unpack_from('<I',d,20)[0]
    d=d[:pos]+zlib.decompress(d[pos:]) if d[6] else d
    assert len(d)==struct.unpack_from('<I',d,11)[0]
    assert not re.search(rb'(?i)[a-z]:[\\/]|/home/|/users/|/tmp/|7656119[0-9]{10}',d)
    assert comparison_off.encode() in d and '下次开首石尝试归零'.encode() not in d
    assert b'2.6.0\0' in d and all(('sm_'+n+'\0').encode() in d for n in commands)
    table=struct.unpack_from('<I',d,16)[0]
    result={}
    for i in range(d[15]):
        off,start,n=struct.unpack_from('<III',d,24+i*12)
        name=d[table+off:].split(b'\0',1)[0].decode()
        section=d[start:start+n]
        if name=='.data':
            stamp=re.search(rb'\d\d/\d\d/\d{4}\0\0\d\d:\d\d:\d\d\0',section[:64])
            assert stamp and stamp.start() in (24,28)
            section=section[:stamp.start()]+b'@stamp'+section[stamp.end():]
        result[name]=section
    return result
for profile in ('direct','standalone','standard'):
    name=Path(profile)/'tankdirector_menu.smx'
    a=unpack((Path(sys.argv[2]) if len(sys.argv)>2 else root/'plugins')/name)
    assert (b'TR263_CurrentCapacity\0' in a['.names'])==(profile!='standard')
    if len(sys.argv)>1:
        b=unpack(Path(sys.argv[1])/name)
        assert a==b,[k for k in a if a[k]!=b.get(k)]
    print(profile,len(a),'段')
