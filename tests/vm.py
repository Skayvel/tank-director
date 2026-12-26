# SPDX-License-Identifier: GPL-3.0-or-later
"""从交付源码提取函数，使用 SourcePawn VM 模拟调用。"""
from pathlib import Path
import hashlib,re,subprocess,tempfile,sys,csv,math,struct
assert __debug__
ROCK_HASH={'ca48381f55631c68a637a77fd331f15902f3230439bfbc9a00b9e4518eba240c'}
here=Path(__file__).resolve().parent
src=here.parent/'scripting/tankrun'
cc,shell,sp=[Path(x).resolve() for x in sys.argv[1:]]
def read(f):return f.read_text('utf-8-sig')
def module(f):return read(src/(f+'.inc'))
def part(s,name):
    start=re.search(r'(?m)^(?:public )?(?:bool|int|void|Action|float) '+name+r'\(',s).start()
    return s[start:s.index('\n}',start)+2]+'\n'
def pull(f,names):return ''.join(part(module(f),x)for x in names.split())
def run(code,tag):
    with tempfile.TemporaryDirectory(dir=here) as tmp:
        out=Path(tmp)
        (out/'empty.inc').write_bytes(b'')
        (out/'model.sp').write_text(code,encoding='utf8')
        for args in ([cc,'-pempty.inc','model.sp','-i'+str(sp/'tests'),'-i'+str(sp/'include'),'-omodel.smx','-v0'],[shell,'model.smx']):
            result=subprocess.run(args,cwd=out,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=60)
            if result.returncode or re.search(rb'warning (?!203|204)',result.stdout):
                print(result.stdout.decode('utf8','replace')[-1800:])
                raise RuntimeError(tag)
        assert b'PASS ' in result.stdout and b'FAIL' not in result.stdout
        print(tag,result.stdout.decode().strip().splitlines()[-1])
        return result.stdout

def rock():
    r=module('tr_rock')
    a=module('tr_attacks')
    same=['TR_ResolveQuickRockAimTarget','TR_ComputeNativeEquivalentRockAim','TR_UpdateQuickFirstRockAimPre','TR_IsTankThrowPending']
    rows=list(csv.reader(read(here/'vectors.csv').splitlines()))[1:]
    assert len(rows)==67 and all(len(row)==3 and all(re.fullmatch(r'-?\d+\.\d',x)for x in row)for row in rows)
    samples='static const float samples[][]={'+',\n'.join('{'+','.join(k)+'}'for k in rows)+'};\n'
    program=read(here/'simulate.inc')+'\nConVar g_cvRockRecovery;\n'+samples
    program+=a[a.index('static const int TR_RockSequences'):a.index('int g_iRockPostThinkHookUid')]
    program+='\n'.join(s for s in r.splitlines() if s.startswith(('#define TR_QUICK_ROCK_TURN_RATE ','#define TR_QUICK_ROCK_AIM_RATE ')))+'\n'
    for n in ['TR_AttackControlsActive','TR_InRockPhase','TR_FindAttackType','TR_BeginRockActivation','TR_LockRockView','TR_ConfirmRockWindup','TR_ViewDelta','TR_EndRockWindup','TR_UpdateRockMotion','TR_GetControlledRockView','TR_PrePostThinkRockView','TR_ApplyRockReleaseDirection']:
        program+=part(a,n)
    for n in same+['L4D_TankRock_OnRelease']:program+=part(r,n)
    current=run(program+read(here/'moves.inc'),'投石')
    assert hashlib.sha256(current.replace(b'\r\n',b'\n')).hexdigest() in ROCK_HASH
    raw=current.decode('ascii').splitlines()
    assert len(raw)==5461
    asfloat=lambda s:struct.unpack('<f',struct.pack('<i',int(s)))[0]
    nums=iter(map(asfloat,raw[:-1]))
    triple=lambda: [next(nums),next(nums),next(nums)]
    for body in (2,37,255):
        for rate in (30,100):
            for pose in range(48,52):
                for d,z in [(64,0),(184,32),(249,-46),(280,-8)]:
                    for easy in (False,True):
                        yaw=0
                        for speed in (230,-230,0,120):
                            aim=triple();eye=triple()
                            dist=math.hypot(d,z)
                            y=0 if easy else max(-.65*dist,min(.65*dist,speed*(dist/800+.5)))
                            loft=z+math.tan(math.radians(min(30,dist*.01)))*dist
                            assert max(abs(v-e)for v,e in zip(aim,[d,y,loft]))<.002
                            goal=math.degrees(math.atan2(y,d))
                            yaw+=max(-3600/rate,min(3600/rate,goal-yaw))
                            assert abs(eye[1]-yaw)<.051
                        assert triple()==[456.,-331.,195.]
                assert triple()==[-362.,654.,114.]
    for row in rows:assert max(abs(x-float(y))for x,y in zip(triple(),row))<.0001
    assert triple()==[123.,24.,75.] and not list(nums)

def host():
    code=read(here/'mock.sp')+'\n'
    code+='\n'.join(line for line in module('tr_rock').splitlines() if line.startswith(('#define TR_QUICK_ROCK_FACE_DOT_MIN ','#define TR_QUICK_ROCK_ALLOW_RANGE_GRACE ')))+'\n'
    code+=pull('tr_core','TR_FeatureEnabled')+pull('tr_attacks','TR_AttackControlsActive')
    code+=read(here/'host_mocks.inc')+'\n'
    code+=pull('tr_native','TR_ClientIdentity')
    code+=part(module('listen').split('#else\nbool TR_LocalProfile()')[1],'TR251_Ready')+pull('listen','TR_LocalHost')
    code+=pull('tr_core','TR_IsAdmin TR_CanOpen TR_CanEdit')+pull('tr_slots','TR251_Admin')
    code+=pull('tr_actions','Command_TankMenu3 TR_GroupAccess TR_ViewWrite')
    code+=pull('tr_diag','TR_CommandAccess Command_TankMenu Command_TankMenu2')
    code+=module('tr306')+'\n'
    code+=pull('tr_rock','TR_FirstRockEnabled TR_FirstRockPending TR_FirstRockClawGuard TR_TryQuickFirstRock TR_CloseRockWindow OnPlayerRunCmd')
    code+=read(here/'permissions.inc')+'\n'+read(here/'cases.inc')
    run(code,'房主、入口、专家与首石')

def routes():
    ui=module('tr_actions')
    code=read(here/'navigation.inc')+'\n'
    code+=module('tr_routes')+'\n'+ui[ui.index('enum struct TR_View'):ui.index('bool TR_GroupAccess')]
    code+=pull('tr_actions','TR_Danger TR_ReadAction TR_PageTarget TR_Enter TR_Back TR_OpenGroup TR_GoalAction TR_CheckGeneration TR_Ask TR_MenuCallback')
    code+=pull('tr_slots','TR251_Integer TR251_StorageClass TR251_StoredPair TR251_ReadField TR251_ParseSaved')
    code+=pull('tr_core','TR_TruncateUtf8')
    code+=pull('tr_config','TR_InGroup TR_Owns TR_SafeName')
    code+=read(here/'navigation_cases.inc')
    run(code,'路由、边界、分组与确认')

rock()
host()
routes()

def standard():
    code=read(here/'mock.sp')+'\n#define TR_STANDARD\n#define MAXPLAYERS 101\n#define Engine_Left4Dead2 1\n'
    code+=read(here/'host_mocks.inc').replace('int flags){return authorized;}','int flags,bool overrideOnly=false){return authorized;}')
    code+="""
bool g_SettingsRead,personal;
int GetEngineVersion(){return Engine_Left4Dead2;}
bool FindCommandLineParam(const char[] key){return personal;}
void SetFailState(const char[] fmt,any ...){}
void TR306_MenuRefused(int c){}
void Check(bool test){tests++;if(!test){fail++;print("FAIL ");printnum(tests);}}
public int main(){
    g_cvEnabled=CV(1,1);g_cvPublicReadonly=CV(14,0);g_View[1].group=1;
    MaxClients=8;Check(TR251_Activate());Check(TR_ViewWrite(1));
    Check(!TR_CommandAccess(0,ADMFLAG_CONFIG));
    dedicated=true;Check(TR_CommandAccess(0,ADMFLAG_CONFIG));
    Check(TR_ViewWrite(1) && TR251_Admin(1));
    authorized=false;Check(!TR_CommandAccess(1,ADMFLAG_CONFIG) && !TR_ViewWrite(1));
    vars[14]=1;Check(TR_GroupAccess(1,2) && !TR_GroupAccess(1,3) && !TR_ViewWrite(1));
    authorized=true;vars[14]=0;
    fake=true;Check(!TR_GroupAccess(1,1));fake=false;
    MaxClients=32;Check(!TR251_Ready());Check(TR251_Activate());
    MaxClients=33;Check(!TR251_Activate());
    MaxClients=255;Check(!TR251_Activate());
    MaxClients=8;personal=true;Check(!TR251_Activate());
    print(fail==0?"PASS ":"FAIL ");printnum(tests);return fail;
}
"""
    code+=pull('listen','TR_LocalProfile TR251_Sync TR251_Activate TR251_Ready TR_LocalHost')
    code+=pull('tr_native','TR_ClientIdentity')+pull('tr_core','TR_FeatureEnabled TR_IsAdmin TR_CanOpen TR_CanEdit')
    code+=pull('tr_slots','TR251_Admin')+pull('tr_actions','TR_GroupAccess TR_ViewWrite')+pull('tr_diag','TR_CommandAccess')
    run(code,'普通与专服权限')

standard()

def feedback():
    # 模拟回复、显式对照开关和标题处的 UTF-8 截断。格式串取自实际菜单。
    ui=module('tr_actions')
    fmt=re.search(r'Format\(g_View\[c\].request, 128, "([^"]*号槽[^"]*)"',part(ui,'TR_Ask'))[1]
    before,after=re.search(r'kind == TR_PEND_RENAME \? "([^"]+)" : "([^"]+)", buffer',ui).groups()
    assert (before,after)==('改名','覆盖')
    code=read(here/'navigation.inc').split('bool TR_GroupAccess')[0]
    code+='int strlen('+read(here/'navigation.inc').split('int strlen(',1)[1]
    code+=pull('tr_core','TR_TruncateUtf8 TR_StockThrows')+pull('tr_config','TR_SafeName')
    code+="""
bool g_FirstEdit, g_bRestoringSession, g_bMapEnding, g_ThrowComparison;
int cleared;
char reply[240];
void TR_Reply(int client, const char[] text, any ...){strcopy(reply,sizeof(reply),text);}
void TR_PairClear(){cleared++;}
bool TR_FeatureEnabled(){return true;}
bool TR_CanEdit(int client){return client==1;}
bool equal(const char[] a,const char[] b){return strlen(a)==strlen(b)&&strncmp(a,b,strlen(a),true)==0;}
void Title(const char[] prompt){
    char visible[64];
    TR_TruncateUtf8(prompt,visible,sizeof(visible),55);
    Check(equal(prompt,visible));
}
"""
    code+=pull('tr_config','TR_SetThrowComparison')
    code+="""
public int main(){
    Check(TR_StockThrows());
    TR_SetThrowComparison(1,true);
    Check(g_ThrowComparison && cleared==1);
    TR_SetThrowComparison(1,false);
    Check(!g_ThrowComparison && cleared==1);
    Check(equal(reply,"v2.3.3 对照已关，沿用当前设置，保留原生投距"));
    TR_SetThrowComparison(2,true);
    Check(!g_ThrowComparison && cleared==1);
"""
    names=['A','中'*10,'中'*10+'A','中'*10+'B','A'+'汉'*10,'测'*9+'🌊','z'*31]
    assert max(len(n.encode()) for n in names)==31
    for name in names:
        code+=f'    Check(TR_SafeName("{name}"));\n'
    for g in (1,2):
        for slot in range(1,9):
            labels=[op+' '+name for op in (before,after) for name in names]
            labels+=re.findall(r'TR_Row\(c, A_(?:Apply|Delete), "([^"]+)"',module('tr_routes').split(f'case M{g}_preset:\n')[1].split('}')[0])
            assert len(labels)==16
            for label in labels:
                heading=fmt%(g,slot,label)
                assert len(heading.encode())<=50
                code+=f'    Title("{heading}");\n'
    code+='    print(fail==0?"PASS ":"FAIL ");printnum(tests);return fail;\n}\n'
    run(code,'对照反馈与预设确认')

feedback()
