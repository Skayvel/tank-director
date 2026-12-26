// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.Collections.Generic;
using System.Linq;
using System.IO;
using System.Threading;
using System.Diagnostics;
using System.Text;
using static TankRun.Safe;
namespace TankRun {
internal static partial class Manager {
    // A published plan precedes all changes. Originals keep their own ID on this volume.
    // Park external VDF entries, the known optional loader and the original profiles on this volume.
    static string Journal=>Path.Combine(Home,".switch");
    static string Note=>Path.Combine(Journal,"active.txt");
    static string Old=>Path.Combine(Journal,"original.keep");
    static string New=>Path.Combine(Journal,"game.prepared");
    static string Returned=>Path.Combine(Journal,"game.used");
    static string SourceVdf=>Path.Combine(Home,"entry.template");
    static string LiveVdf=>Path.Combine(Addons,"tankrun255.vdf");
    static string SourceCfg=>Path.Combine(Home,"gamecfg");
    static string Park(int i)=>Path.Combine(Journal,"saved-"+i+".keep");
    const string PublicHeader="\t\t\tGameBin\t\t\t\t|gameinfo_path|addons/metamod/bin\r\n";
    const string PrivateHeader="\t\t\tGameBin\t\t\t\t|gameinfo_path|addons/tankrun255/metamod/bin\r\n";
    const string Anchor="\t\tSearchPaths\r\n\t\t{\r\n";
    static byte[] Modified(byte[] original){
        var latin=Encoding.GetEncoding(28591);
        var text=latin.GetString(original);
        if(Hash(original)==OldInfo) text=text.Replace(PublicHeader,"");
        Need(Hash(latin.GetBytes(text))==baseline["left4dead2/gameinfo.txt"]&&
             text.IndexOf(Anchor,StringComparison.Ordinal)>=0,"gameinfo.txt 与匹配版本不同，已停止。");
        return latin.GetBytes(text.Replace(Anchor,Anchor+PrivateHeader));
    }
    static bool LegalEntry(string leaf){
        return !String.IsNullOrEmpty(leaf)&&leaf.Trim()==leaf&&leaf.Length<=200&&leaf.IndexOfAny(Path.GetInvalidFileNameChars())<0&&
            leaf.EndsWith(".vdf",StringComparison.OrdinalIgnoreCase)&&!Eq.Equals(leaf,"tankrun255.vdf");
    }
    // Optional third-party plug-in distributed in this mod pack. Only this game's
    // exact known copy can temporarily yield. Never inspect or move OS modules.
    const string ExtraLabel="@Skeeto.entrance";
    static string Extra=>Path.Combine(Root,@"bin\wininet.dll");
#if TRIAL
    static readonly string ExtraHash=Hash(Utf.GetBytes("optional lab entrance"));
#else
    const string ExtraHash="b419de74f98c877e6805769217303028ee631287622a7adbe832a62231ff4b49";
#endif
    internal static bool KnownExtra(){
        if(!Dir(Path.Combine(Root,"bin"))||!Exists(Extra)||!Exists(Path.Combine(Root,"skeeto.dll")))return false;
        return Finger(Extra)==ExtraHash;
    }
    static List<string> Other() {
        var items=new List<string>();
        foreach(var p in Directory.GetFiles(Addons)) {
            if(!Eq.Equals(Path.GetExtension(p),".vdf")||Eq.Equals(p,LiveVdf))continue;
            Need(LegalEntry(Path.GetFileName(p))&&Exists(p)&&Single(p),"外部插件入口无法安全暂存\n"+p);
            using(var f=Read(p))Need(f.Length<=1048576,"插件入口异常 "+p);
            items.Add(p);
        }
        items.Sort(Eq);
        if(KnownExtra()){
            Need(Single(Extra),"游戏目录的 Skeeto 入口无法无损暂存。");
            items.Insert(0,Extra);
        }
        return items;
    }
    static void CheckEntries() {
        Need(!Dir(Journal)&&!Dir(Cfg)&&!Exists(LiveVdf),"原目录有同名文件或未还原，请先使用“恢复原状”。");
        Other();Profiles().Count();
    }
    static string Logs=>Path.Combine(Home,@"sourcemod\logs");
    static string ControlLog=>Path.Combine(Logs,"tankrun_control.log");
    static string[] Errors(){
        Need(Dir(Logs),"未找到本轮插件日志。");
        return Directory.GetFiles(Logs,"errors_*.log",SearchOption.TopDirectoryOnly);
    }
    internal static string Failure(int pid){
        var errors=Errors();
        if(errors.Length>0&&errors.Any(p=>Exists(p)&&new FileInfo(p).Length>0))return "本轮 SourceMod 报错。请退出游戏并检查插件日志。";
        if(!Exists(SourceLog))return "";
        using(var f=Read(SourceLog,FileShare.ReadWrite)){
            if(f.Length>8192)f.Seek(-8192,SeekOrigin.End);
            using(var r=new StreamReader(f,Encoding.ASCII)) {
                string text=r.ReadToEnd();
                if(System.Text.RegularExpressions.Regex.IsMatch(text,@" pid="+pid+@" tid=\d+ event=stop "))
                    return "本轮身份核对已停止，请从游戏内正常退出。";
            }
        }
        return "";
    }
    internal static string Health(int pid) {
        Need(Errors().Length==0,"本轮有 SourceMod 错误，请保留本轮日志。\n"+Logs);
        Need(Exists(ControlLog)&&Single(ControlLog),"缺少本轮房主插件日志。");
        string s;
        using(var f=Read(ControlLog,FileShare.ReadWrite))using(var r=new StreamReader(f,Utf)){
            // The map-load record is always at the start, even for long play sessions.
            var buf=new char[131072];s=new string(buf,0,r.ReadBlock(buf,0,buf.Length));
        }
        var hits=System.Text.RegularExpressions.Regex.Matches(s,@"(?m)^\S+ [^\n]*\] event=f49_load map=1 disk=1 total=255 goal=(0|[1-9][0-9]{0,2}) live=\1 applied=1\r?$");
        Need(hits.Count==1&&int.Parse(hits[0].Groups[1].Value)<255&&
            s.Contains("Left4DHooks=可用 SDKHooks=可用 模式=tankrun 脚本=已连接")&&!s.Contains("Unconfirmed provider"),
            "尚未确认本次房主菜单、目标值或玩法依赖。");
        Need(Dir(Path.GetDirectoryName(Loader))&&Exists(Loader)&&Single(Loader),"本轮加载记录缺失。");
        string line;
        using(var f=Read(Loader,FileShare.ReadWrite))using(var r=new StreamReader(f,Utf)){
            Need(f.Length<=8192,"加载记录长度异常。");line=r.ReadToEnd();
        }
        var events=line.Split(new[]{'\n'},StringSplitOptions.RemoveEmptyEntries);
        Need(events.Length==6&&events.All(x=>x.StartsWith("pid="+pid+" tid=",StringComparison.Ordinal))
             &&events[5].TrimEnd('\r').EndsWith(" event=returned version=5 calls=2 repeats=1 init=1",StringComparison.Ordinal),
            "本轮加载顺序未确认。");
        return "玩法已就绪 · 目标 "+hits[0].Groups[1].Value;
    }
    static void Archive(){
        Dir(History,true);
        Dir(Path.Combine(Home,@"sourcemod\logs"),true);
        var prior=Path.Combine(History,DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff")+"-"+Guid.NewGuid().ToString("N").Substring(0,6));
        foreach(string p in new[]{Trace,SourceLog,Loader,ControlLog}.Concat(Errors())) if(Exists(p)){
            Dir(prior,true);File.Move(p,Path.Combine(prior,Path.GetFileName(p)));
        }
    }
    // The game itself rewrites config.cfg and addonlist.txt on shutdown. Let it
    // read the player's actual values, save to transient copies and then put
    // both original files back, including identity, timestamps and bytes.
    static string PlayerSettings=>Path.Combine(Game,@"cfg\config.cfg");
    static string AddonList=>Path.Combine(Game,"addonlist.txt");
    static string Scratch(int i)=>Path.Combine(Journal,"profile-"+i+".new");
    static string SessionFile(int i)=>Path.Combine(Journal,"profile-"+i+".session");
    static IEnumerable<string> Profiles(){
        foreach(var path in new[]{PlayerSettings,AddonList}){
            if(!Dir(Path.GetDirectoryName(path))||!Exists(path))continue;
            Need(Single(path)&&new FileInfo(path).Length<=8388608,"配置无法安全暂存 "+path);
            FileId(path);
            if((File.GetAttributes(path)&FileAttributes.ReadOnly)!=0)continue;
            yield return path;
        }
    }
    static void ProtectProfile(Original it,int i){
        SaveCopy(it.PathName,Scratch(i));Mark("profile-ready");
        Need(it.Matches(it.PathName)&&Finger(Scratch(i))==it.Digest,"配置已变化，停止装载。");
        // Move has no overwrite semantics. File.Replace silently overwrites a concurrently
        // created backup. An interrupted first move is recoverable from the same journal.
        File.Move(it.PathName,Park(i));Mark("profile-parked");
        Need(it.Matches(Park(i)),"暂存前原配置已变化，请保留原件。");
        File.Move(Scratch(i),it.PathName);Mark("profile-active");
        Need(it.Matches(Park(i))&&Finger(it.PathName)==it.Digest,"未完整保留原配置。");
    }
    static void ReturnProfile(Original it,int i){
        string path=it.PathName,tmp=Scratch(i),after=SessionFile(i);
        Need(Dir(Path.GetDirectoryName(path)),"配置的上级目录不可用。");
        if(Exists(Park(i))){
            Need(it.Matches(Park(i)),"原配置校验失败，已保留。");
            if(Exists(path)){
                Need(Single(path),"本局配置有附加数据，保留原件。");
                FileId(path);
                File.Move(path,after);Mark("profile-detached");
            }
            File.Move(Park(i),path);
            Mark("profile-returned");
        }
        Need(it.Matches(path),"无法确认原配置，请保留两份文件。");
        if(File.GetLastWriteTimeUtc(path).ToFileTimeUtc()!=it.Mtime)
            File.SetLastWriteTimeUtc(path,DateTime.FromFileTimeUtc(it.Mtime));
        if(Exists(after)){
            Need(Single(after),"本局配置含额外数据。");
            var digest=Finger(after);
            if(digest!=it.Digest){
                string dest=Path.Combine(Saves,"sessions",digest+"-"+Path.GetFileName(path));
                if(!Dir(Path.GetDirectoryName(dest))||!Exists(dest))SaveCopy(after,dest);
                Need(Finger(dest)==digest,"本局配置留存失败。");
                Mark("profile-kept");
            }
            Need(Finger(after)==digest&&Single(after),"本局配置已变化，已保留。");
            File.Delete(after);
        }
        if(Exists(tmp)){
            Need(Single(tmp)&&Finger(tmp)==it.Digest,"临时配置有变化，已保留。");
            File.Delete(tmp);
        }
    }
    sealed class Original{
        public string PathName,Id,Digest;
        public bool Profile=>Eq.Equals(PathName,PlayerSettings)||Eq.Equals(PathName,AddonList);
        public long Mtime;
        public bool Matches(string p){
            return Exists(p)&&Single(p)&&FileId(p)==Id&&Finger(p)==Digest;
        }
        public Original(string line,int i) {
            string[] f=line.Split('\t');
            Need(f.Length==4&&f[2].Length==64&&long.TryParse(f[3],out Mtime),"切换记录不完整，请保留 "+Journal);
            bool extra=i==1&&f[0]==ExtraLabel&&f[2]==ExtraHash;
            bool config=i>0&&f[0]=="@Config",list=i>0&&f[0]=="@Addons";
            Need(i==0?f[0]=="gameinfo.txt":config||list||extra||LegalEntry(f[0]),"记录中有不合规的文件名。");
            PathName=i==0?Info:config?PlayerSettings:list?AddonList:extra?Extra:Path.Combine(Addons,f[0]);Id=f[1];Digest=f[2];
        }
        public static string Line(string p) {
            return (Eq.Equals(p,Extra)?ExtraLabel:Eq.Equals(p,PlayerSettings)?"@Config":Eq.Equals(p,AddonList)?"@Addons":Path.GetFileName(p))+"\t"+FileId(p)+"\t"+Finger(p)+"\t"+File.GetLastWriteTimeUtc(p).ToFileTimeUtc();
        }
    }
    static List<Original> Originals(){
        Need(Single(Note)&&new FileInfo(Note).Length<131072,"缺少可读的切换记录 "+Journal);
        string t=Text(Note);int end=t.LastIndexOf('\n');
        Need(end>0 && t.StartsWith(Token,StringComparison.Ordinal) &&
              Hash(Utf.GetBytes(t.Substring(0,end)))==t.Substring(end+1),"切换记录不匹配，请保留现场 "+Journal);
        string[] lines=t.Substring(Token.Length,end-Token.Length).Split('\n');
        var items=lines.Select((line,i)=>new Original(line,i)).ToList();
        Need(items.Select(v=>v.PathName).Distinct(Eq).Count()==items.Count &&
              (items[0].Digest==baseline["left4dead2/gameinfo.txt"]||items[0].Digest==OldInfo),"还原清单异常。");
        return items;
    }
    static void StartJournal(){
        var items=Other();items.Insert(0,Info);items.AddRange(Profiles());
        Need(items.Count<=240,"插件入口过多。");
        string plan=Token+String.Join("\n",items.Select(Original.Line));
        byte[] orig=File.ReadAllBytes(Info), next=Modified(orig);
        Dir(Journal,true);
        Create(New,next);Mark("staged");
        string tmp=Path.Combine(Journal,"writing.txt");
        Create(tmp,Utf.GetBytes(plan+"\n"+Hash(Utf.GetBytes(plan))));
        File.Move(tmp,Note);Mark("plan");
    }
    static void Enable(){
        Idle(true); GameCheck();CheckEntries();Verify(Home);Archive();Idle(true);
        StartJournal();
        var items=Originals();
        for(int i=1;i<items.Count;++i){
            Need(items[i].Matches(items[i].PathName),"外部入口已更改，未移走。");
            if(items[i].Profile){ProtectProfile(items[i],i);continue;}
            File.Move(items[i].PathName,Park(i));Mark("park");
        }
        Idle(true);
        Need(Other().Count==0&&(!items.Any(k=>Eq.Equals(k.PathName,Extra))||!Exists(Extra)),"出现新的外部插件入口，已暂停。");
        Directory.Move(SourceCfg,Cfg);Mark("cfg");
        File.Move(SourceVdf,LiveVdf);Mark("vdf");
        Need(items[0].Matches(Info)&&Finger(New)==Hash(Modified(File.ReadAllBytes(Info))),"装载前原始入口发生变化。");
        File.Move(Info,Old);Mark("game-parked");
        Need(items[0].Matches(Old),"暂存前游戏入口已变化，已保留。");
        File.Move(New,Info);Mark("game");
        Need(items[0].Matches(Old)&&Finger(Info)==Hash(Modified(File.ReadAllBytes(Old)))&&
             Finger(LiveVdf)==Hash(data["entry.template"])&&Other().Count==0,"装载后文件不一致。");
        foreach(var item in data.Where(x=>x.Key.StartsWith("gamecfg/",StringComparison.Ordinal)))
            Need(Finger(Under(Cfg,item.Key.Substring(8)))==Hash(item.Value),"临时配置有差异。");
        Output("原目录已装载，临时停用 "+(items.Count(x=>!x.Profile)-1)+" 个外部入口"+(items.Any(x=>Eq.Equals(x.PathName,Extra))?"（含 Skeeto）":"")+"。");
    }
    internal static string Recover() {
        LoadKit();Idle();
        if(!Dir(Journal))return "原游戏入口无需恢复。";
        Need(Owned(Home),"插件标记异常，请保留切换目录。");
        if(!Exists(Note)){
            // No edit can take place before publishing the plan, or after retiring it.
            Need(!Exists(Old)&&!Dir(Cfg)&&!Exists(LiveVdf)&&Exists(Info),"缺少切换记录，文件原位保留。");
            var debris=Directory.GetFileSystemEntries(Journal);
            foreach(var p in debris){
                Need(new[]{New,Path.Combine(Journal,"writing.txt")}.Contains(p,Eq)&&Exists(p)&&Single(p),"存在未知备份，已保留。");
                using(var f=Read(p))Need(f.Length<=131072,"临时文件异常。");
                if(Eq.Equals(p,New))Need(Finger(p)==Hash(Modified(File.ReadAllBytes(Info))),"发现异常的入口暂存文件，已保留。");
                else Need(Text(p).StartsWith(Token,StringComparison.Ordinal),"暂存标记不符，已保留。");
            }
            foreach(var p in debris)File.Delete(p);
            Directory.Delete(Journal,false);return "已收回未生效的切换。";
        }
        var items=Originals();
        var first=items[0];
        var errors=new List<string>();
        Action<Action> attempt=fn=>{try{fn();}catch(Exception ex){errors.Add(ex.Message);}};
        attempt(()=>{
            if(Exists(Old)){
                Need(first.Matches(Old),"原始 gameinfo 备份未通过核对。");
                if(Exists(Info)){
                    Need(Single(Info)&&Finger(Info)==Hash(Modified(File.ReadAllBytes(Old))),"运行期间 gameinfo.txt 已被外部修改，已保留两份。");
                    Need(!Exists(Returned),"存在意外的还原文件。");
                    File.Move(Info,Returned);Mark("game-detached");
                }
                File.Move(Old,Info);Mark("return-game");
            }
            Need(first.Matches(Info),"无法确认原始 gameinfo.txt。");
            if(File.GetLastWriteTimeUtc(Info).ToFileTimeUtc()!=first.Mtime)
                File.SetLastWriteTimeUtc(Info,DateTime.FromFileTimeUtc(first.Mtime));
        });
        attempt(()=>{
            if(Exists(LiveVdf)){
                Need(!Exists(SourceVdf)&&Single(LiveVdf)&&Finger(LiveVdf)==Hash(data["entry.template"]),"插件入口已变化，已保留。");
                File.Move(LiveVdf,SourceVdf);Mark("return-vdf");
            }
            Need(Exists(SourceVdf)&&Finger(SourceVdf)==Hash(data["entry.template"]),"入口模板未归位。");
        });
        attempt(()=>{
            if(Dir(Cfg)){
                Need(!Dir(SourceCfg),"配置目录被占用，已保留两份。");
                foreach(var item in data.Where(x=>x.Key.StartsWith("gamecfg/",StringComparison.Ordinal)))
                    Need(Finger(Under(Cfg,item.Key.Substring(8)))==Hash(item.Value),"插件配置发生变化，请保留 "+Cfg);
                Need(Tree(Cfg).Count()==data.Keys.Count(n=>n.StartsWith("gamecfg/",StringComparison.Ordinal)),
                    "游戏内的临时配置目录新增文件，请先妥善保留再恢复。");
                Directory.Move(Cfg,SourceCfg);Mark("return-cfg");
            }
            Need(Dir(SourceCfg),"插件配置未归位。");
        });
        for(int i=1;i<items.Count;i++){
            var it=items[i];
            attempt(()=>{
                if(it.Profile){ReturnProfile(it,i);return;}
                string from=Park(i);
                if(Exists(from)){
                    Need(it.Matches(from)&&!Exists(it.PathName),"暂存入口或原地址已变化，保留双方 "+it.PathName);
                    File.Move(from,it.PathName);Mark("return-entry");
                }
                Need(it.Matches(it.PathName)&&File.GetLastWriteTimeUtc(it.PathName).ToFileTimeUtc()==it.Mtime,
                    "原插件入口未恢复 "+it.PathName);
            });
        }
        Need(errors.Count==0,String.Join("\n",errors)+"\n请保留 "+Journal+"，排除同名冲突后点“恢复原状”。");
        foreach(var f in new[]{New,Returned})if(Exists(f)){
            Need(Single(f)&&Finger(f)==Hash(Modified(File.ReadAllBytes(Info))),"入口临时文件已变，保留 "+f);
            File.Delete(f);
        }
        Need(Directory.GetFileSystemEntries(Journal).Length==1,"保留未识别的切换文件。");
        File.Delete(Note);Mark("retire");Directory.Delete(Journal,false);
        return "已恢复原 gameinfo 及 "+(items.Count(x=>!x.Profile)-1)+" 个插件入口。";
    }
    internal static Room Launch(string mode) {
#if TRIAL
        throw new InvalidOperationException("测试程序不能开房。");
#else
        LoadKit(); Idle(true); if(Dir(Journal))Recover();
        Need(Ready,"请先安装插件。");
        try{
            Enable();
            string opt=mode=="--play-muted"?" -nosound":"";
            bool quiet=opt.Length>0;
            var start=new ProcessStartInfo(PlayPath,args+opt){
                UseShellExecute=false,WorkingDirectory=Root,CreateNoWindow=quiet,
                WindowStyle=quiet?ProcessWindowStyle.Hidden:ProcessWindowStyle.Normal
            };
            Idle(true);
            return Room.Take(Process.Start(start));
        } catch(Exception failure) {
            try{if(Dir(Journal))Output(Recover());}
            catch(Exception undo){throw new IOException(failure.Message+"\n"+undo.Message,failure);}
            throw;
        }
#endif
    }
#if TRIAL
    internal static void Simulate() { Enable(); }
#endif
}
}
