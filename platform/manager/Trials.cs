// SPDX-License-Identifier: GPL-3.0-only
// Private synthetic tree. No Steam content, no simulator, no game process.
#if TRIAL
using System;
using System.IO;
using System.Linq;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using static TankRun.Safe;
using M=TankRun.Manager;

namespace TankRun {
internal static class Trials {
    [DllImport("kernel32",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool CreateHardLink(string dest,string source,IntPtr unused);
    static int n;
    static string location;
    static Dictionary<string,string> files;
    static string P(string rel)=>Under(location,rel);
    static string A(string rel)=>Under(M.Addons,rel);
    static string H(string rel)=>Under(M.Home,rel);
    static void Is(bool val,string text) {
        Need(val,"FAIL "+text);Console.WriteLine((++n)+". PASS "+text);
    }
    static void Fails(Action f,string title) {
        try{f();}catch(Exception){Is(true,title);return;}
        throw new Exception("expected refusal: "+title);
    }
    static string Sig(string f){
        using(var r=Read(f))return Identity(r)+"-"+File.GetLastWriteTimeUtc(f).Ticks+"-"+M.Finger(f);
    }
    static void Int(string phase,Action op,int skip=0) {
        bool hit=false,err=false;
        M.Interrupt=p=>{
            if(p==phase&&skip--==0){hit=true; throw new IOException("simulated interruption "+phase);}
        };
        try{op();}catch(IOException){err=true;}catch(InvalidOperationException){err=true;}
        finally{M.Interrupt=null;}
        Is(hit&&err,"reached interruption "+phase);
    }
    static void Returned(string label) {
        Is(files.All(kv=>Exists(kv.Key)&&Sig(kv.Key)==kv.Value)&&!M.Pending&&!Dir(M.Cfg)&&!Exists(A("tankrun255.vdf")),
            label+" bytes, IDs, write times and entrances");
    }
    static void ClockCases(){
        int calls=0,waits=0;
        Func<EndStamp.Reading> delayed=()=>new EndStamp.Reading{Born=50,End=++calls==4?63:0};
        int n;
        Is(EndStamp.Bound(50,delayed,()=>waits++,out n)==63&&n==4&&waits==3,"only accept exact delayed exit");
        waits=0;
        Fails(()=>EndStamp.Bound(50,()=>new EndStamp.Reading{Born=50},()=>waits++,out n),"no exit timestamp");
        Is(waits==15,"bounded exit timestamp wait");
        Fails(()=>EndStamp.Bound(50,()=>new EndStamp.Reading{Born=51,End=60},()=>{},out n),"wrong birth time");
        Fails(()=>EndStamp.Bound(50,()=>new EndStamp.Reading{Born=50,End=49},()=>{},out n),"inverted time");
        Fails(()=>EndStamp.Bound(50,()=>new EndStamp.Reading{Born=50,End=60,Error=6},()=>{},out n),"unreadable time");
        var probe=System.Reflection.Assembly.GetExecutingAssembly().Location;
        for(int i=0;i<12;i++){
            var start=new System.Diagnostics.ProcessStartInfo(probe,"--test-exit"){UseShellExecute=false,CreateNoWindow=true};
            using(var p=System.Diagnostics.Process.Start(start)){
                var time=EndStamp.Created(p);
                var end=EndStamp.Final(p,time);
                Is(p.WaitForExit(0)&&p.ExitCode==0&&end>=time,"live test process lifetime "+i);
            }
        }
    }
    static void InstallCases(){
        var drop=P("left4dead2/.tankrun255.remove");
        Dir(drop,true);Fails(()=>M.Remove(),"unmarked empty folder");Is(Dir(drop),"did not delete empty folder");Directory.Delete(drop);
        Dir(M.Home,true);Create(H("unknown.txt"),Utf.GetBytes("private"));
        Fails(()=>M.Install(),"install refuses name conflict");Fails(()=>M.Remove(),"remove refuses name conflict");
        Is(Text(H("unknown.txt"))=="private","unknown file untouched");
        File.Delete(H("unknown.txt"));Directory.Delete(M.Home);
        Int("stage",()=>M.Install());
        Int("write",()=>M.Install(),73);
        Int("installed",()=>M.Install());
        Is(M.Ready&&M.Setting()=="254","completed interrupted installation");
        var before=Sig(H("sourcemod/bin/sourcemod_mm.dll"));
        M.Install();Is(before==Sig(H("sourcemod/bin/sourcemod_mm.dll")),"second install does not replace components");
        foreach(var v in new[]{"0","1","36","254"})foreach(var end in new[]{"","\n","\r\n"})
            Is(M.TestGoal("TR251 255 "+v+end),"saved target "+v+" ending="+end.Length);
        foreach(var v in new[]{"","TR251 254 36","TR251 255 -1","TR251 255 255","TR251 255 7#",
            "TR251 255 07","TR251 255 01\n","TR251 255 1\nTR251 255 2\n","TR251 255 1 2","TR251 255 3 ","TR251 255 000","tr251 255 7"})
            Is(!M.TestGoal(v),"invalid menu value refused");
        string extra=H("sourcemod/plugins/extra.smx");Create(extra,Utf.GetBytes("foreign"));
        Fails(()=>M.Simulate(),"unlisted plugin");Returned("unlisted plugin");File.Delete(extra);
        var link=H("sourcemod/plugins/foreign-link");
        Need(CreateHardLink(link,P("left4dead2/aaa.cfg"),IntPtr.Zero),"hardlink fixture could not be created");
        Fails(()=>M.Simulate(),"file with multiple links");File.Delete(link);Returned("hardlink");
        var reserved=A("tankrun255.vdf");Create(reserved,Utf.GetBytes("other entry"));
        Fails(()=>M.Simulate(),"foreign VDF at reserved path");Is(Text(reserved)=="other entry","retained reserved entry");File.Delete(reserved);
        Dir(M.Cfg,true);Fails(()=>M.Simulate(),"existing cfg folder");Is(Dir(M.Cfg),"foreign cfg dir retained");Directory.Delete(M.Cfg);
        var tmp=P("left4dead2/bin/client.dll");var org=Text(tmp);File.AppendAllText(tmp,"changed");
        Fails(()=>M.Simulate(),"changed engine input");File.WriteAllText(tmp,org,Utf);
        File.SetLastWriteTimeUtc(tmp,DateTime.UtcNow.AddSeconds(-1));files[tmp]=Sig(tmp);Returned("before switching");
        var other=P("left4dead2/addons/demo.vdf");using(var h=MakeTestStream(other+":extra",0x40000000,0,IntPtr.Zero,1,0,IntPtr.Zero))Need(!h.IsInvalid,"could not create fixture stream");
        Fails(()=>M.Simulate(),"entry with alternate data stream");
        NativeDelete(other+":extra");files[other]=Sig(other);
    }
    [DllImport("kernel32",EntryPoint="DeleteFileW",ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern bool NativeDelete(string p);
    [DllImport("kernel32",EntryPoint="CreateFileW",ExactSpelling=true,CharSet=CharSet.Unicode)]
    static extern Microsoft.Win32.SafeHandles.SafeFileHandle MakeTestStream(string name,uint access,int share,IntPtr unused,int mode,int flags,IntPtr template);
    internal static void RequireFixture(){
        Need(location!=null&&Path.GetFullPath(location)==Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"trial-game")&&
            String.Equals(M.Root,location,StringComparison.OrdinalIgnoreCase),"fixture path");
    }
    static void Collision(string phase,string rel,bool returning,bool directory=false) {
        var path=H(".switch/"+rel);
        if(returning)M.Simulate();
        string proof=null;
        M.Interrupt=p=>{
            if(p!=phase||proof!=null)return;
            if(directory)Dir(path,true);
            else Create(path,Utf.GetBytes("not managed by the plugin "+phase));
            proof=directory?"dir":Sig(path);
        };
        try {
            Fails(()=>{if(returning)M.Recover();else M.Simulate();},"collision blocks "+rel);
        }finally{M.Interrupt=null;}
        Fails(()=>M.Recover(),"journal retained for "+rel);
        Is(proof!=null&&(directory?Dir(path):Sig(path)==proof),"late arrival retained "+rel);
        if(directory)Directory.Delete(path,false);else File.Delete(path);
        M.Recover();Returned("after resolving "+rel);
    }
    static void MountCases(){
        var optional=P("bin/wininet.dll");var extension=P("skeeto.dll");
        Create(extension,Utf.GetBytes("test add-on"));files[extension]=Sig(extension);
        Create(optional,Utf.GetBytes("unknown optional entry"));files[optional]=Sig(optional);
        M.Simulate();Is(Sig(optional)==files[optional],"never park unknown third-party binary");M.Recover();Returned("unknown add-on unchanged");
        File.WriteAllText(optional,"optional lab entrance",Utf);files[optional]=Sig(optional);Is(M.KnownExtra(),"recognize pinned add-on");
        M.Simulate();Is(!Exists(optional)&&Sig(extension)==files[extension],"only pinned add-on entrance parked");
        Create(optional,Utf.GetBytes("incoming update"));Fails(()=>M.Recover(),"unexpected add-on update blocks overwrite");
        Is(Text(optional)=="incoming update","incoming update preserved");File.Delete(optional);M.Recover();Returned("pinned add-on collision");
        var player=P("left4dead2/cfg/config.cfg");var addons=P("left4dead2/addonlist.txt");
        Collision("profile-ready","saved-5.keep",false);
        Collision("profile-ready","saved-5.keep",false,true);
        Collision("vdf","original.keep",false);
        Collision("vdf","original.keep",false,true);
        Collision("return-vdf","profile-5.session",true);
        foreach(var step in new[]{"profile-ready","profile-parked","profile-active"})for(int count=0;count<2;count++){
            Int(step,M.Simulate,count);M.Recover();Returned("protected "+step+count);
        }
        foreach(var step in new[]{"profile-detached","profile-returned","profile-kept"})for(int count=0;count<2;count++){
            M.Simulate();Is(Sig(player)!=files[player]&&Sig(addons)!=files[addons],"profile copy with independent ID");
            File.WriteAllText(player,"temporary game settings",Utf);File.WriteAllText(addons,"temporary addon list",Utf);
            Int(step,()=>M.Recover(),count);M.Recover();Returned("restored "+step+count);
        }
        Is(Directory.GetFiles(Path.Combine(M.Saves,"sessions")).Length==2,"keep changed game settings once per digest");
        M.Simulate();File.Delete(player);File.Delete(addons);M.Recover();Returned("temporary settings missing");
        for(int i=0;i<4;i++) {
            Int("park",M.Simulate,i); M.Recover();Returned("park #"+i);
            M.Simulate();Int("return-entry",()=>M.Recover(),i);M.Recover();Returned("return #"+i);
        }
        foreach(var s in new[]{"staged","plan","cfg","vdf","game-parked","game"}){
            Int(s,M.Simulate);M.Recover();Returned(s);
        }
        foreach(var s in new[]{"game-detached","return-game","return-vdf","return-cfg","retire"}){
            M.Simulate();Int(s,()=>M.Recover());M.Recover();Returned(s);
        }
        M.Simulate();
        Is(Directory.GetFiles(M.Addons,"*.vdf").Length==1&&Text(M.Info).Contains("addons/tankrun255/metamod/bin")&&
            Text(A("tankrun255.vdf")).Contains("addons/tankrun255/tr263_trace")&&File.Exists(Path.Combine(M.Cfg,"sourcemod.cfg")),"only private loaders exposed");
        Create(A("demo.vdf"),Utf.GetBytes("new plugin installed while room open"));
        Fails(()=>M.Recover(),"no overwrite on return");
        Is(Text(A("demo.vdf")).StartsWith("new plugin")&&M.Pending&&Sig(M.Info)==files[M.Info],"both versions retained, main entry restored first");
        File.Delete(A("demo.vdf"));M.Recover();Returned("resume after external plugin collision");
        M.Simulate();
        string changed=Text(M.Info);File.AppendAllText(M.Info,"foreign");
        Fails(()=>M.Recover(),"gameinfo edited while active");
        Is(Text(M.Info).EndsWith("foreign")&&M.Pending,"foreign gameinfo change retained");
        File.WriteAllText(M.Info,changed,Utf);M.Recover();Returned("collision resolved");
        M.Simulate();var unknown=H(".switch/other.keep");Create(unknown,new byte[1]);
        Fails(()=>M.Recover(),"unowned file in transaction");Is(File.Exists(unknown),"unknown preserved");File.Delete(unknown);
        M.Recover();Returned("unknown removed by user");
        M.Simulate();string note=H(".switch/active.txt");string plan=Text(note);
        File.AppendAllText(note,"invalid");Fails(()=>M.Recover(),"broken journal");
        Is(M.Pending&&File.Exists(H(".switch/original.keep")),"original safely retained");
        File.WriteAllText(note,plan,Utf);M.Recover();Returned("journal recovery");
        M.Simulate();var path=Path.Combine(M.Cfg,"external.cfg");Create(path,new byte[1]);Fails(()=>M.Recover(),"foreign config");
        Is(Exists(path),"foreign config retained in place");File.Delete(path);M.Recover();Returned("foreign config");
    }
    static void RemoveCases(){
        string goal=H("sourcemod/data/tr251-listen-255.txt");
        File.WriteAllText(goal,"TR251 255 37\r\n",Utf);
        var presets=new[]{"settings","preset1","preset8"}.Select(s=>H("sourcemod/configs/tankrun_control_"+s+".cfg")).ToArray();
        foreach(var path in presets)Create(path,Utf.GetBytes("test settings"));
        Is(M.Check().Contains("37"),"first-run saves do not block subsequent loads");
        // 只测试平台的文件事务，菜单解析由玩法套件验证。
        string Group(string key)=>H("sourcemod/configs/tankrun_"+key+".cfg");
        var groups=new Dictionary<string,string>();
        foreach(string prefix in new[]{"g0_","g1_","g2_"}) {
            foreach(string suffix in new[]{"settings"}.Concat(Enumerable.Range(1,8).Select(i=>"preset"+i))) {
                var file=Group(prefix+suffix);
                groups.Add(file,"#version=1\n#name="+prefix+suffix+"\n#end\n");
            }
            Create(Group(prefix+"originals"),Utf.GetBytes("original"));
        }
        foreach(var entry in groups)Create(entry.Key,Utf.GetBytes(entry.Value));
        string deleted=Group("g2_preset8"),marker=deleted+".deleted";

        Create(Group("g1_settings")+".bak",Utf.GetBytes("previous"));
        var users=groups.Keys.Concat(presets).Concat(new[]{goal}).ToDictionary(k=>k,Sig);
        M.Simulate();
        var audit=H("sourcemod/logs/tankrun_control.log");
        var loader=H("tr263_trace/bin/tr263-loader-f48.log");
        string line="L 01/01/2000 - 00:00:01: [1.00] event=f49_load map=1 disk=1 total=255 goal=37 live=37 applied=1\r\n";
        string probe="运行态探测：Left4DHooks=可用 SDKHooks=可用 模式=tankrun 脚本=已连接 Tank Run 模式脚本\r\n";
        Create(audit,Utf.GetBytes(line+probe));
        Create(loader,Utf.GetBytes(String.Concat(Enumerable.Repeat("pid=31 tid=1 event=fixture\r\n",5))+
            "pid=31 tid=1 event=returned version=5 calls=2 repeats=1 init=1\r\n"));
        Is(M.Health(31).Contains("目标 37"),"本局已装载时识别菜单、目标和依赖事件");
        Fails(()=>M.Health(32),"拒绝不同会话的加载记录");
        File.AppendAllText(audit,line,Utf);Fails(()=>M.Health(31),"拒绝重复目标写入事件");
        M.Recover();Returned("grouped configuration switch");
        M.Install();M.Check();
        Is(users.All(x=>Sig(x.Key)==x.Value),"重复安装和切换保留分组、旧档、目标及删除记录");
        foreach(string key in new[]{"g3_settings","g2_preset9","g1_other","g0_preset0","control_preset10"}) {
            string path=Group(key);
            Create(path,Utf.GetBytes("foreign"));
            Fails(()=>M.Check(),"不接纳额外配置 "+key);
            File.Delete(path);
        }
        var mod=H("sourcemod/plugins/tankdirector_menu.smx");
        File.AppendAllText(mod,"custom");
        string sum=M.Finger(mod);
        Create(H("foreign.txt"),Utf.GetBytes("preserve"));
        Fails(M.Simulate,"modified package blocked");
        Int("remove",()=>M.Remove());Int("saved",()=>M.Remove());Int("delete",()=>M.Remove(),41);
        Int("delete",()=>M.Remove(),130);Int("unmarked",()=>M.Remove());Int("retired",()=>M.Remove());
        M.Remove();M.Remove();
        Is(!M.Ready&&!M.Recovery&&!Directory.Exists(M.Home),"uninstall and resume complete");
        Is(Directory.GetFiles(M.Saves,"tankdirector_menu.smx",SearchOption.AllDirectories).Any(f=>M.Finger(f)==sum),
            "preserved changed component");
        Is(Directory.GetFiles(M.Saves,"foreign.txt",SearchOption.AllDirectories).Any(f=>Text(f)=="preserve"),"preserved foreign data");
        M.Install();
        Is(M.Setting()=="37"&&presets.All(p=>Text(p)=="test settings")&&M.Finger(mod)!=sum&&!File.Exists(H("foreign.txt")),
           "reinstall restores menu and presets only");
        M.Simulate();M.Recover();Returned("second installation");
        Is(groups.All(x=>Text(x.Key)==x.Value)&&!Exists(marker),"第一轮仅有主档，续卸重装无额外标记");
        Is(!Exists(Group("g1_originals"))&&Directory.GetFiles(M.Saves,"tankrun_g1_originals.cfg",SearchOption.AllDirectories).Length>0,
            "首次原值保留在归档中");
        File.Move(deleted,marker);
        Int("retire-preset",()=>M.Remove());
        Int("remove",()=>M.Remove());M.Remove();M.Install();
        Is(!Exists(deleted)&&Text(marker)==groups[deleted]&&Text(Group("g1_preset8"))==groups[Group("g1_preset8")],
            "删除后卸载重装不复活旧槽、不影响另一组");
        Is(Directory.GetFiles(M.Saves,"tankrun_g2_preset8.cfg.*.prior",SearchOption.AllDirectories).Length==1,
            "过期预设保留归档");
        M.Simulate();M.Recover();Returned("删除记录续装后再次开房");
        string replacement="#version=1\n#name=新预设\n#end\n";
        Create(deleted,Utf.GetBytes(replacement));
        var shared=Group("g1_preset8");
        var unmodified=Sig(shared);
        M.Install();M.Check();Is(Sig(shared)==unmodified,"同号其他组文件保持不变");
        Int("saved",()=>M.Remove());Int("delete",()=>M.Remove(),65);M.Remove();M.Install();
        Is(Text(deleted)==replacement&&Text(marker)==groups[deleted]&&Text(shared)==groups[shared],
            "删除后重新保存，主档和旧标记都保留，主档优先");
        M.Simulate();M.Recover();Returned("主档和旧标记并存后开房");
        File.Delete(marker);File.Move(deleted,marker);
        Int("delete",()=>M.Remove(),102);M.Remove();M.Install();
        Is(!Exists(deleted)&&Text(marker)==replacement&&Text(shared)==groups[shared]&&Text(presets.Last())=="test settings",
           "再次删除后只留最新标记，同号其他组和旧混合档保留");
        Is(Directory.GetFiles(M.Saves,"tankrun_g2_preset8.cfg.*.prior",SearchOption.AllDirectories)
            .Select(Text).OrderBy(x=>x).SequenceEqual(new[]{groups[deleted],replacement}.OrderBy(x=>x)),
           "两个过时备份均单独归档，不再参加重装");
        M.Simulate();M.Recover();Returned("再次删除重装后开房");
        File.Delete(marker);Create(deleted,Utf.GetBytes(replacement));
        M.Remove();M.Install();
        Is(!Exists(marker)&&Text(deleted)==replacement&&Text(shared)==groups[shared],"主档单独存在时也不恢复陈旧标记");
        M.Remove();Returned("final uninstall");
        Is(Directory.GetFiles(location,"*",SearchOption.AllDirectories).Length==files.Count,"no files left by product");
        Fails(()=>M.Launch("--play"),"fixture cannot start a game");
    }
    [STAThread] static int Main(string[] args){
        try{
            if(args.Length==1&&args[0]=="--test-exit")return 0;
            Console.OutputEncoding=Utf;
            location=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"trial-game");
            Need(!Directory.Exists(location),"new test directory required");
            Dir(P("left4dead2/addons"),true);Dir(P("left4dead2/cfg"),true);
            M.Configure(location);M.LoadKit();M.FakeBaseline();
            foreach(string path in new[]{"left4dead2/addons/demo.vdf","left4dead2/addons/中文入口.vdf","left4dead2/addons/metamod_x64.vdf",
              "left4dead2/aaa.cfg","left4dead2/addonlist.txt","left4dead2/addons/sourcemod/plugins/legacy.smx","left4dead2/cfg/sourcemod/sourcemod.cfg",
              "left4dead2/addons/workshop/1234.vpk","left4dead2/cfg/config.cfg"}) {
                string file=P(path);Dir(Path.GetDirectoryName(file),true);Create(file,Utf.GetBytes("canary "+path));
            }
            files=Directory.GetFiles(location,"*",SearchOption.AllDirectories).ToDictionary(p=>p,Sig,StringComparer.OrdinalIgnoreCase);
            ClockCases();InstallCases();MountCases();RemoveCases();
            Console.WriteLine("PASS "+n+" checks with synthetic data only");return 0;
        }catch(Exception ex){Console.WriteLine(ex);return 1;}
    }
}
}
#endif
