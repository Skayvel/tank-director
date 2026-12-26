// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Diagnostics;
using System.Threading;
using System.Text.RegularExpressions;
using Ini = System.Globalization.CultureInfo;
using static TankRun.Safe;

namespace TankRun {
internal static partial class Manager {
    internal const string Brand="Tank Run · 原游戏插件";
    const string Owner=".tankrun301",Goal="sourcemod/data/tr251-listen-255.txt";
    const string OldInfo="b26c07cc11f6b9a14e49b6c57dd91d2dd440004bb06b7e60d8b331050340ad31";
    internal static string Root {get; private set;}
    internal static string PlayPath=>Path.Combine(Root,"left4dead2.exe");
    internal static string Game=>Path.Combine(Root,"left4dead2");
    internal static string Addons=>Path.Combine(Game,"addons");
    internal static string Home=>Path.Combine(Addons,"tankrun255");
    internal static string Cfg=>Path.Combine(Game,@"cfg\tankrun255");
    internal static string History=>Path.Combine(Home,"history");
    internal static string SourceLog=>Path.Combine(Home,@"sourcemod\logs\tr263-f12.log");
    internal static string Trace=>Path.Combine(Home,@"tr263_trace\bin\trace-f48.log");
    static string Loader=>Path.Combine(Home,@"tr263_trace\bin\tr263-loader-f48.log");
    static string Stage=>Path.Combine(Game,".tankrun255.install");
    static string Drop=>Path.Combine(Game,".tankrun255.remove");
    static string Receipt=>Path.Combine(Game,".tankrun255.removed");
    static string Key=>Hash(Utf.GetBytes(Root.ToUpperInvariant())).Substring(0,16);
    static string Token=>"TR301\n"+KitId.Value+"\n"+Root.ToUpperInvariant()+"\n";
#if TRIAL
    internal static string Saves=>Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"trial-state");
#else
    internal static string Saves=>Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"TankRun255","Original",Key);
#endif
    static string Backup=>Path.Combine(Saves,"settings.txt");
    static readonly Regex UserConfig=new Regex(@"\Asourcemod/configs/tankrun_(control|g[0-2])_(settings|originals|preset[1-8])\.cfg\z",
        RegexOptions.CultureInvariant|RegexOptions.IgnoreCase);
    // 保留旧混合档和三套分组档。首次原值在重装后重新采集，归档仅供人工核对。
    static readonly string[] Groups={"g0","g1","g2"};
    static readonly string[] GroupPresets=Groups.SelectMany(group=>Enumerable.Range(1,8)
        .Select(slot=>"sourcemod/configs/tankrun_"+group+"_preset"+slot+".cfg")).ToArray();
    static readonly string[] Preferences=new[]{"settings"}.Concat(Enumerable.Range(1,8).Select(x=>"preset"+x))
        .Select(x=>"sourcemod/configs/tankrun_control_"+x+".cfg")
        .Concat(Groups.Select(group=>"sourcemod/configs/tankrun_"+group+"_settings.cfg"))
        .Concat(GroupPresets).Concat(GroupPresets.Select(path=>path+".deleted")).ToArray();
    static string SavedConfig(string rel)=>Path.Combine(Saves,"personal",Path.GetFileName(rel));
    internal static string Info=>Path.Combine(Game,"gameinfo.txt");
    static readonly StringComparer Eq=StringComparer.OrdinalIgnoreCase;
    static readonly Dictionary<string,string> baseline=new Dictionary<string,string>(Eq);
    static readonly Dictionary<string,byte[]> data=new Dictionary<string,byte[]>(Eq);
    static string args;
    internal static Action<string> Output=delegate{};
    static bool Owned(string dir) {
        string file=Path.Combine(dir,Owner);
        return Dir(dir)&&Exists(file)&&Single(file)&&Text(file)==Token;
    }
    internal static bool Ready=>Owned(Home);
    internal static bool Recovery=>Removing||Dir(Stage)||Dir(Journal);
    internal static bool Pending=>Dir(Journal);
    internal static bool Removing=>Dir(Drop)||Exists(Receipt);
    internal static bool Partial=>Dir(Stage);
    internal static void Configure(string root) {
        Need(!String.IsNullOrWhiteSpace(root)&&Path.IsPathRooted(root),"请选择已有的求生之路 2 游戏根目录。");
        root=Path.GetFullPath(root.TrimEnd('\\','/'));
        if(Eq.Equals(Path.GetFileName(root),"left4dead2.exe"))root=Path.GetDirectoryName(root);
        Need(root.Length>3&&root[1]==':'&&root.Length<=127&&Dir(root),"需要本机游戏目录，路径太长、目录链接或路径不存在。");
        Root=root;
        string here=AppDomain.CurrentDomain.BaseDirectory.TrimEnd('\\','/');
        foreach(string path in new[]{Home,Stage,Drop,Cfg})
            Need(!Eq.Equals(here,path)&&!here.StartsWith(path+"\\",StringComparison.OrdinalIgnoreCase),
                "请把管理器放在插件目录以外运行，以免影响卸载。");
        Need(Dir(Game)&&Dir(Addons)&&Dir(Path.Combine(Game,"cfg")),"未找到 left4dead2\\addons 或 cfg，请选择正确的游戏根目录。");
#if TRIAL
        Need(Eq.Equals(root,Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"trial-game")),"试验版仅限自有夹具路径。");
#endif
    }
    internal static string Finger(string p) {
        Need(Dir(Path.GetDirectoryName(p))&&Exists(p),"文件不存在\n"+p);
        using(var f=Read(p))using(var h=new SHA256Cng())return Hex(h.ComputeHash(f));
    }
    static string FileId(string p){using(var f=Read(p))return Identity(f);}
    static string Cat(ZipArchive z,string key) {
        using(var data=z.GetEntry(key).Open())using(var r=new StreamReader(data,Utf))return r.ReadToEnd();
    }
    internal static void LoadKit() {
        if(args!=null)return;
        baseline.Clear();data.Clear();
        using(var x=Assembly.GetExecutingAssembly().GetManifestResourceStream("Kit"))
        using(var h=new SHA256Cng()) {
            Need(x!=null&&Hex(h.ComputeHash(x))==KitId.Value,"插件包损坏。");
            x.Position=0;
            using(var z=new ZipArchive(x,ZipArchiveMode.Read)){
                foreach(var l in Cat(z,"index").Split(new[]{'\n'},StringSplitOptions.RemoveEmptyEntries)){
                    var v=l.Split('\t');
                    Need(v.Length==4 && v[2].Length==64,"清单格式错误。");
                    string rel=v[3];
                    Need(rel.Split('/').All(y=>y!=""&&y!=".."&&y!=".")&&!rel.Contains(":")&&!rel.Contains("\\"),"清单路径错误。");
                    if(v[0]=="G"){baseline.Add(rel,v[2]);continue;}
                    Need(v[0]=="P"&& !rel.EndsWith(".exe",StringComparison.OrdinalIgnoreCase),"禁止包含游戏程序。");
                    using(var s=z.GetEntry("data/"+rel).Open())using(var b=new MemoryStream()){
                        s.CopyTo(b);byte[] bytes=b.ToArray();
                        Need(bytes.Length==int.Parse(v[1],Ini.InvariantCulture)&&Hash(bytes)==v[2],"组件摘要不符 "+rel);
                        data.Add(rel,bytes);
                    }
                }
                Need(z.Entries.Count==data.Count+2&&baseline.Count==10&&data.ContainsKey(Goal)&&data.ContainsKey("entry.template"),"组件缺失。");
                Need(data.Count==237&&data.Keys.Count(k=>k.EndsWith(".smx",StringComparison.OrdinalIgnoreCase))==2,"正式包的插件集合不符。");
                args=Cat(z,"args").Trim();
            }
        }
    }
    internal static string KitSummary() { LoadKit(); return "TR301  plugins="+data.Count+" gameChecks="+baseline.Count+" sha256="+KitId.Value; }
    static bool GoalValid(string v){
        if(v==null||v.Length>15)return false;
        string s=v.TrimEnd('\r','\n');int n;
        return Regex.IsMatch(v,@"\ATR251 255 (0|[1-9][0-9]{0,2})(\r?\n)?\z") &&
              int.TryParse(s.Substring(10),out n)&&n>=0&&n<=254;
    }
    internal static string Setting(){
        var k=Under(Home,Goal);
        if(!Ready||!Dir(Path.GetDirectoryName(k))||!Exists(k))return "";
        string s=Text(k);
        return GoalValid(s)?s.Trim().Substring(10):"?";
    }
    internal static void GameCheck(){
        LoadKit();
        foreach(var v in baseline) {
            string p=Under(Root,v.Key);
            string h=Finger(p);
            Need(h==v.Value||(Eq.Equals(p,Info)&&h==OldInfo),"版本或文件不匹配\n"+p+"\n请保留原件。本包仅适配匹配的 Left4Neko 2.51.0.0 游戏目录。");
        }
        Need(!Exists(Path.Combine(Root,"srcds.exe")),"请选择客户端目录。");
        Need(Single(Info),"gameinfo.txt 含附加数据，请保留原件。");
    }
    internal static string State() {
        if(Dir(Journal))return "插件正在装载或等待恢复";
        if(Removing)return "卸载待继续";
        if(Dir(Stage))return "安装待继续";
        if(!Dir(Home))return "未安装";
        return Ready?"已安装 · 待装载":"同名目录冲突，保留原件";
    }
    internal static string Check() {
        GameCheck();
        if(Ready)Verify(Home);
        else Need(!Dir(Home),"已有其他版本或未知目录，请保留原文件。");
        CheckEntries();
        return "原游戏匹配 · "+State()+" · "+baseline.Count+" 项校验通过"+(Ready?" · "+data.Count+" 个组件 · 目标 "+Setting():"")+" · 临时停用入口 "+Other().Count+(KnownExtra()?"（含 Skeeto）":"");
    }
    static IEnumerable<string> Tree(string dir) {
        Need(Dir(dir),"目录不存在 "+dir);
        foreach(var x in Directory.GetFileSystemEntries(dir)) {
            var a=File.GetAttributes(x);
            Need((a&FileAttributes.ReparsePoint)==0,"目录中有重解析点，未处理 "+x);
            if((a&FileAttributes.Directory)!=0) {
                foreach(var y in Tree(x))yield return y;
            }else {
                using(var f=Read(x))Need(Single(x),"文件有附加数据，请保留 "+x);
                yield return x;
            }
        }
    }
    static string Rel(string dir,string p) {
        Need(p.StartsWith(dir+"\\",StringComparison.OrdinalIgnoreCase),"文件不在插件目录内。");
        return p.Substring(dir.Length+1).Replace('\\','/');
    }
    static void Verify(string folder) {
        Need(Owned(folder),"插件所有权标记不符。没有触碰同名目录。");
        var names=new HashSet<string>(Tree(folder).Select(v=>Rel(folder,v)),Eq);
        foreach(var a in data) {
            Need(names.Contains(a.Key),"缺少插件文件 "+a.Key);
            string p=Under(folder,a.Key);
            if(a.Key==Goal)Need(GoalValid(Text(p)),"三号菜单保存文件格式有误，原文件已保留。");
            else Need(Finger(p)==Hash(a.Value),"插件文件已变化，已停止装载\n"+a.Key);
        }
        foreach(string s in names) {
            if(data.ContainsKey(s)||UserConfig.IsMatch(s))continue;
            string ext=Path.GetExtension(s).ToLowerInvariant();
            Need(!new[]{".smx",".dll",".vdf",".autoload",".ini",".so",".exe",".cfg",".bat",".cmd",".vpk"}.Contains(ext)
               &&!s.StartsWith("sourcemod/plugins/",StringComparison.OrdinalIgnoreCase)&&!s.StartsWith("metamod/",StringComparison.OrdinalIgnoreCase)
               &&!s.StartsWith("gamecfg/",StringComparison.OrdinalIgnoreCase),"私有目录出现附加组件，已保留并停止装载\n"+s);
        }
    }
    internal static string Install() {
        Idle();LoadKit();
        if(Dir(Journal))Recover();
        Need(!Removing,"先完成上次卸载。");
        GameCheck();CheckEntries();
        if(Dir(Home)) {Verify(Home);return "已安装，组件校验通过。没有重复写入。";}
        if(!Dir(Stage)){
            Dir(Stage,true);Create(Path.Combine(Stage,Owner),Utf.GetBytes(Token));Mark("stage");
        }
        Need(Owned(Stage),"临时安装目录不属于本包，已保留。");
        foreach(var x in data){
            var p=Under(Stage,x.Key);
            Dir(Path.GetDirectoryName(p),true);
            if(Exists(p))continue;
            byte[] bytes=x.Value;
            if(x.Key==Goal && Dir(Saves) && Exists(Backup) && GoalValid(Text(Backup)))bytes=Utf.GetBytes(Text(Backup));
            Create(p,bytes);Mark("write");
        }
        foreach(string s in new[]{"sourcemod/logs","history"})Dir(Under(Stage,s),true);
        // 仅恢复白名单内的设置、预设和删除标记。
        foreach(var rel in Preferences) {
            var file=SavedConfig(rel);
            if(!Dir(Path.GetDirectoryName(file))||!Exists(file))continue;
            Need(Single(file)&&new FileInfo(file).Length<=1048576,"保存的菜单文件无法无损读取。");
            var dst=Under(Stage,rel);
            if(!Exists(dst))SaveCopy(file,dst);
            Need(Finger(file)==Finger(dst),"续装时设置发生更改，两份都已保留。");
        }
        Verify(Stage); Idle();Directory.Move(Stage,Home);Mark("installed");
        Verify(Home);
        return "已安装到当前游戏目录。普通启动保持原样。";
    }
    static void SaveCopy(string p,string dest){
        Dir(Path.GetDirectoryName(dest),true);
        Need(!Exists(dest),"备份路径已存在。");
        using(var r=Read(p))using(var t=new FileStream(dest,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
            r.CopyTo(t);t.Flush(true);
        }
        Need(Finger(p)==Finger(dest),"备份校验失败，请保留文件。");
    }
    static void Prune(string path) {
        Need(Dir(path),"插件清理目录已更换。");
        foreach(var s in Directory.GetDirectories(path))Prune(s);
        if(!Directory.EnumerateFileSystemEntries(path).Any())Directory.Delete(path,false);
    }
    static void Retire() {
        Need(Exists(Receipt)&&Single(Receipt)&&Text(Receipt)==Token&&!Dir(Home)&&!Dir(Stage),"卸载完成标记不符，已停止。");
        if(Dir(Drop)) {
            Need(!Directory.EnumerateFileSystemEntries(Drop).Any(),"卸载末尾出现新增文件，已保留。");
            Directory.Delete(Drop,false);
        }
        Mark("retired");
        File.Delete(Receipt);
    }
    internal static string Remove(){
        Idle();LoadKit();
        if(Dir(Journal))Recover();
        Need(new[]{Home,Stage,Drop}.Count(x=>Dir(x))<=1,"存在多个安装状态目录，已停止。");
        if(Exists(Receipt)) {Retire();return "已完成上次卸载。";}
        if(!Dir(Drop)) {
            string p=Dir(Home)?Home:Stage;
            if(!Dir(p))return "已卸载。";
            Need(Owned(p),"目录不属于本包，没有删除。");
            Tree(p).Count();Idle();
            // 只检查完整安装，不能在断点续卸时把已经移除的文件误判为玩家删除。
            if(Eq.Equals(p,Home))foreach(var rel in GroupPresets.SelectMany(x=>new[]{x,x+".deleted"})) {
                string old=SavedConfig(rel);
                if(Exists(Under(Home,rel))||
                   !Dir(Path.GetDirectoryName(old))||!Exists(old))continue;
                Need(Single(old),"原预设备份有附加数据。");
                FileId(old);
                File.Move(old,old+"."+Guid.NewGuid().ToString("N")+".prior");Mark("retire-preset");
            }
            Directory.Move(p,Drop);Mark("remove");
        }
        Need(Owned(Drop),"卸载目录标记不符，请保留原件。");
        string saved=Path.Combine(Saves,"kept-"+Guid.NewGuid().ToString("N"));
        var keep=new List<KeyValuePair<string,string>>();
        var ops=new List<KeyValuePair<string,string>>();
        string id=Path.Combine(Drop,Owner);
        foreach(string path in Tree(Drop)){
            if(Eq.Equals(id,path))continue;
            var rel=Rel(Drop,path);
            string hash=Finger(path);
            if(!data.TryGetValue(rel,out byte[] bytes)||Hash(bytes)!=hash||Eq.Equals(rel,Goal)) {
                string dest=Under(saved,rel);
                SaveCopy(path,dest);keep.Add(new KeyValuePair<string,string>(dest,hash));
                if(Eq.Equals(rel,Goal)&&GoalValid(Text(path))){
                    string newer=Path.Combine(Saves,Guid.NewGuid().ToString("N")+".new");
                    Create(newer,Utf.GetBytes(Text(path)));
                    if(Exists(Backup)) {
                        Need(Single(Backup)&&GoalValid(Text(Backup)),"用户配置备份已变化，保留原状。");
                        File.Move(Backup,Path.Combine(saved,"prior-goal-"+Guid.NewGuid().ToString("N")+".txt"));
                        File.Move(newer,Backup);
                    } else File.Move(newer,Backup);
                }
            }
            if(Preferences.Contains(rel,Eq)) {
                string dst=SavedConfig(rel);
                Need(new FileInfo(path).Length<=1048576,"菜单配置超长，文件已保留。");
                var temp=Path.Combine(Path.GetDirectoryName(dst),Guid.NewGuid().ToString("N")+".new");
                SaveCopy(path,temp);
                if(Exists(dst)) {
                    Need(Single(dst),"旧的菜单备份有附加数据。");
                    FileId(dst);
                    File.Move(dst,Path.Combine(saved,"prior-"+Guid.NewGuid().ToString("N")+".cfg"));
                    File.Move(temp,dst);
                } else File.Move(temp,dst);
                keep.Add(new KeyValuePair<string,string>(dst,hash));
            }
            ops.Add(new KeyValuePair<string,string>(path,hash));
        }
        foreach(var a in keep)Need(Finger(a.Key)==a.Value,"备份摘要不一致。");
        Mark("saved");Idle();
        foreach(var e in ops) {
            Need(Finger(e.Key)==e.Value&&Single(e.Key),"卸载中发现文件被改动，已暂停。");
            File.Delete(e.Key);Mark("delete");
        }
        Need(Owned(Drop)&&Tree(Drop).Count()==1,"保留卸载状态，检测到新文件。");
        foreach(var x in Directory.GetDirectories(Drop))Prune(x);
        File.Move(id,Receipt);Mark("unmarked");
        Retire();
        Need(!Dir(Home)&&!Dir(Stage)&&!Dir(Drop),"卸载未完成。");
        return "已卸载，原有插件保持原状。"+(keep.Count>0?"设置、日志或改动文件保存在 "+Saves:"");
    }
#if TRIAL
    internal static void FakeBaseline(){
        foreach(string key in baseline.Keys.ToList()) {
            var f=Under(Root,key);Dir(Path.GetDirectoryName(f),true);
            Create(f,Utf.GetBytes(Eq.Equals(f,Info)?"test only\r\n"+Anchor+"\t\t}\r\n":"fixture: "+key));
            baseline[key]=Finger(f);
        }
    }
    internal static bool TestGoal(string raw)=>GoalValid(raw);
    internal static Action<string> Interrupt;
#endif
    static void Mark(string phase){
#if TRIAL
        Interrupt?.Invoke(phase);
#endif
    }
}
}
