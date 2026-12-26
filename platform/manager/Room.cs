// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.IO;
using System.Text;
using System.Threading;
using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;
using System.Collections.Generic;
using System.Security.AccessControl;
namespace TankRun {
internal sealed class Evidence {
    public bool Playing,Control,Ending,Finish,Requested,Shutdown,Sm,Vsp,Release,Unregistered,Mm;
    public int HostUid,ThreadId;
    public uint HostSerial;
    public SourceProof Audit;
    public string Reason="";
    public bool Clean {get{return Playing && Finish && Shutdown && Sm && Vsp && Release && Unregistered && Mm;}}
    static void Require(bool b) {Safe.Need(b,"观察记录缺失、损坏或不属于当前房间。");}
    static int Num(Dictionary<string,string> fields,string key) {
        string v; int n;
        if(!fields.TryGetValue(key,out v)||!int.TryParse(v,NumberStyles.None,CultureInfo.InvariantCulture,out n))return -1;
        return n;
    }
    public static Evidence Parse(string text,int pid) {
        var e=new Evidence();
        int seq=0,tid=0,uid=0,host=0,slots=0,samples=0;
        bool activated=false,manager=false,controlSeen=false,frame=false;
        int previousHostTick=-1;
        Require(text.Length>0 && text.EndsWith("\n",StringComparison.Ordinal));
        using(var reader=new StringReader(text)){
            string line;
            while((line=reader.ReadLine())!=null) {
                if(line.Length==0)continue;
                var parts=line.Split(new[]{' '},StringSplitOptions.RemoveEmptyEntries);
                Require(parts.Length>=4 && parts[0]=="pid="+pid && parts[1].StartsWith("tid=")
                    && parts[2]=="seq="+(++seq) && parts[3].StartsWith("event="));
                var f=new Dictionary<string,string>(StringComparer.Ordinal);
                foreach(var pair in parts){
                    int a=pair.IndexOf('=');
                    if(a<1)continue;
                    string k=pair.Substring(0,a);
                    Require(!f.ContainsKey(k));
                    f.Add(k,pair.Substring(a+1));
                }
                string kind=f["event"];
                if(seq==1){tid=Num(f,"tid");Require(tid>0 && kind=="mm-load");}
                Require(tid==Num(f,"tid") && (!e.Mm||kind=="vsp-end"));
                switch(kind){
                case "activation":
                    Require(!activated && Num(f,"actual")==255 && Num(f,"global")==255 && Num(f,"valid")==1);
                    activated=true;break;
                case "sm-activation":
                    Require(!manager && Num(f,"manager")==255 && Num(f,"compiled")==255 && Num(f,"validated")==1);
                    manager=true;break;
                case "active":
                    Require(Num(f,"slot")==1 && Num(f,"real")==1);
                    uid=Num(f,"uid");Require(uid>0 && (host==0||uid==host));break;
                case "sm-slot":
                    if(Num(f,"slot")==1) {
                        Require(Num(f,"human")==1 && Num(f,"local")==1);
                        int hostTick=Num(f,"tick");Require(hostTick>previousHostTick);previousHostTick=hostTick;
                        uint serial;
                        Require(uint.TryParse(f["serial"],NumberStyles.None,CultureInfo.InvariantCulture,out serial)
                            && (serial&255)==1 && (e.HostSerial==0||serial==e.HostSerial));
                        e.HostSerial=serial;
                        int current=Num(f,"uid");
                        Require(current>0 && (host==0||host==current) && (uid==0||uid==current));
                        host=current;slots++;
                    }break;
                case "frame":
                    frame=Num(f,"server")==255 && Num(f,"global")==255 && Num(f,"client")==255 &&
                      Num(f,"connected")==1 && Num(f,"live")==1 && Num(f,"local")==1 && Num(f,"tables")==1;
                    Require(!e.Playing||frame);break;
                case "host":
                    Require(Num(f,"samples")==samples+1 && !e.Ending);samples++;
                    Require(Num(f,"accepted")==1 && Num(f,"same")==1 && Num(f,"mode")==1 && Num(f,"uid")==uid);
                    break;
                case "control":
                    Require(!controlSeen && !e.Ending && !e.Playing);
                    controlSeen=true;e.Control=Num(f,"available")==1;break;
                case "playing":
                    Require(!e.Playing && !e.Ending && activated && manager && controlSeen && frame && samples==12 &&
                        Num(f,"total")==255 && Num(f,"host")==1 && Num(f,"uid")==uid && uid==host && slots>=10);
                    e.HostUid=uid;e.ThreadId=tid;e.Playing=true;break;
                case "finish":
                    Require(!e.Finish);
                    e.Ending=true;
                    string reason;
                    e.Reason=f.TryGetValue("reason",out reason)?reason:"unknown";
                    e.Requested=e.Reason=="launcher-exit";
                    if(e.Requested)Require(e.Control && !e.Shutdown && !e.Sm);
                    if(e.Reason=="session-ended")Require(e.Shutdown);
                    e.Finish=e.Playing && (e.Requested||e.Reason=="session-ended") &&
                        Num(f,"verified")==1 && Num(f,"observations")==samples && samples>=12;
                    if(!e.Finish)return e;
                    break;
                case "shutdown":
                    // The initial map switch also emits shutdown completed=0.
                    if(e.Playing || activated || manager){
                        e.Ending=true;Require(!e.Shutdown && Num(f,"completed")==1);e.Shutdown=true;
                    }break;
                case "sm-end":
                    e.Ending=true;Require(!e.Sm && Num(f,"manager")==255 && Num(f,"hostTicks")>=Math.Max(10,slots));e.Sm=true;break;
                case "vsp-end":e.Ending=true;Require(!e.Vsp);e.Vsp=true;break;
                case "release":e.Ending=true;Require(e.Finish && e.Shutdown && !e.Release && Num(f,"table")==1);e.Release=true;break;
                case "unregister":e.Ending=true;Require(e.Release && !e.Unregistered && Num(f,"removed")==1);e.Unregistered=true;break;
                case "mm-end":e.Ending=true;Require(e.Unregistered);e.Mm=true;break;
                case "compatibility-failed":case "refused-command":case "stop":case "incomplete":case "sm-disagree":case "refused":case "reject":case "pause":case "table-rejected":
                    e.Ending=true;e.Reason=kind;return e;
                }
            }
        }
        Require(seq>0);
        return e;
    }
}
internal enum Dialog { None, Prompt, Crash, Unknown }
internal static class Windows {
    delegate bool Callback(IntPtr window,IntPtr data);
    [DllImport("user32.dll")] static extern bool EnumWindows(Callback cb,IntPtr data);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint id);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,StringBuilder b,int n);
    [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetWindowText(IntPtr h,StringBuilder b,int n);
    internal static Dialog Classify(string name,string title) {
        if(title.Contains("游戏爆炸")||title.Contains("崩溃")||title.IndexOf("crash",StringComparison.OrdinalIgnoreCase)>=0)
            return Dialog.Crash;
        return name=="#32770"||title.Contains("更新")?Dialog.Prompt:Dialog.None;
    }
    public static Dialog Probe(int pid) {
#if FIXTURE
        return Dialog.None;
#else
        var result=Dialog.None;
        bool ok=EnumWindows(delegate(IntPtr h,IntPtr unused){
            uint owner;GetWindowThreadProcessId(h,out owner);
            if(owner!=pid || !IsWindowVisible(h))return true;
            var c=new StringBuilder(128);var t=new StringBuilder(256);
            GetClassName(h,c,c.Capacity);GetWindowText(h,t,t.Capacity);
            var found=Classify(c.ToString(),t.ToString());
            if(found>result)result=found;
            return true;
        },IntPtr.Zero);
        return ok?result:Dialog.Unknown;
#endif
    }
}
internal sealed class Room : IDisposable {
    readonly Process game;
    readonly long born;
    readonly string ticket;
    public readonly int Id;
    bool crash;
    public string Message {get;private set;}
    public bool CanEnd {get;private set;}
    public bool Exited {get{return game.WaitForExit(0);}}
    public void Dispose(){game.Dispose();}
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetProcessTimes(IntPtr handle,out long start,out long end,out long kernel,out long user);
    [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)]
    static extern bool QueryFullProcessImageName(IntPtr handle,uint flags,StringBuilder path,ref int size);
    static long Start(Process p){
        long a,b,c,d;
        Safe.Need(GetProcessTimes(p.Handle,out a,out b,out c,out d),"进程创建时间不可读。");
        return a;
    }
    static string Image(Process p) {
        int n=1024;var b=new StringBuilder(n);
        Safe.Need(QueryFullProcessImageName(p.Handle,0,b,ref n),"进程路径不可读。");
        return b.ToString();
    }
    static string EventName(int id) {
#if FIXTURE
        return @"Local\TankRun.F49Fixture."+id;
#else
        return @"Local\TankRun.Personal255.F48.End."+id;
#endif
    }
    string Receipt {get{return KitId.Value+"|"+Id+"|"+born+"|"+Manager.PlayPath.ToUpperInvariant();}}
    string Pending {get{return ticket+".sent";}}
    string Fault {get{return ticket+".crash";}}
    Room(Process p,bool launched){
        game=p;Id=p.Id;born=Start(p);
        ticket=Manager.History+@"\room-"+Id+"-"+born+".id";
        if(launched)Safe.Create(ticket,Safe.Utf.GetBytes(Receipt));
        Validate();
    }
    void Validate(){
        Safe.Need(!Exited && Manager.Ready && Safe.Dir(Manager.History) && Safe.Exists(ticket) &&
            Safe.Single(ticket) && Safe.Text(ticket)==Receipt && Start(game)==born &&
            string.Equals(Image(game),Manager.PlayPath,StringComparison.OrdinalIgnoreCase) && !Exited,
            "进程不属于本次启动或已退出，未发送命令。");
    }
    public static Room Take(Process p) {
        try{return new Room(p,true);}
        catch(Exception ex){int id=p.Id;string why=p.HasExited?"，退出码 "+p.ExitCode:"，请在游戏内退出";
            p.Dispose();throw new IOException("进程 "+id+" 已创建但未能接管"+why+"。"+ex.Message,ex);}
    }
    public static Room Open(string value) {
        int id;
        Safe.Need(int.TryParse(value,NumberStyles.None,CultureInfo.InvariantCulture,out id)&&id>0&&value==id.ToString(),
            "进程号必须为正整数。");
        Process p=Process.GetProcessById(id);
        try{return new Room(p,false);}catch{p.Dispose();throw;}
    }
    public static Room Resume() {
#if !FIXTURE
        if(!Manager.Ready)return null;
        foreach(var p in Process.GetProcessesByName("left4dead2"))using(p) {
            try{return Open(p.Id.ToString());}catch(Exception){}
        }
#endif
        return null;
    }
    string BoundLog(string path,string key,bool trace) {
        Safe.Need(Safe.Dir(Path.GetDirectoryName(path)) && Safe.Exists(path),"等待本轮"+(trace?"观察":"SourceMod")+"记录。");
        using(var f=Safe.Read(path,FileShare.ReadWrite)) {
            // F12d keeps its writer open, so use its own utc100ns instead of the directory timestamp.
            Safe.Need(f.Length<=16*1024*1024 && (!trace||File.GetLastWriteTimeUtc(path).ToFileTimeUtc()>=born),
                "观察记录过旧或过大。");
            var identity=Safe.Identity(f);
            if(!Safe.Exists(key)){
                try{Safe.Create(key,Safe.Utf.GetBytes(identity));}
                catch(IOException){if(!Safe.Exists(key))throw;}
            }
            Safe.Need(Safe.Single(key)&&Safe.Text(key)==identity,"本轮观察文件已更换。");
            using(var r=new StreamReader(f,Safe.Utf,false))return r.ReadToEnd();
        }
    }
    // A path and a file ID survive a truncate-in-place. Keep the first actionable prefix, too.
    void CheckPrefix(string suffix,string text,bool pin) {
        string key=ticket+suffix+".prefix";
        if(pin && !Safe.Exists(key)){
            var mark=text.Length.ToString(CultureInfo.InvariantCulture)+"|"+Safe.Hash(Safe.Utf.GetBytes(text));
            try{Safe.Create(key,Safe.Utf.GetBytes(mark));}catch(IOException){if(!Safe.Exists(key))throw;}
        }
        if(!Safe.Exists(key))return;
        var parts=Safe.Text(key).Split('|');int len;
        Safe.Need(parts.Length==2 && int.TryParse(parts[0],NumberStyles.None,CultureInfo.InvariantCulture,out len) &&
            len>0 && len<=text.Length && Safe.Hash(Safe.Utf.GetBytes(text.Substring(0,len)))==parts[1],
            "就绪后观察记录被截短或改写。");
    }
    Evidence Read(bool final=false) {
        string native=BoundLog(Manager.Trace,ticket+".trace",true);
        var result=Evidence.Parse(native,Id);
        if(!result.Playing)return result;
        long until=DateTime.UtcNow.ToFileTimeUtc();
        if(final){
            until=EndStamp.Final(game,born);
        }
        string sm=BoundLog(Manager.SourceLog,ticket+".f12",false);
        if(!final)until=DateTime.UtcNow.ToFileTimeUtc();
        result.Audit=SourceProof.Parse(sm,Id,born,until,result);
        bool pin=!final && !result.Ending && result.Control && result.Audit.Ready;
        CheckPrefix(".trace",native,pin);CheckPrefix(".f12",sm,pin);
        return result;
    }
    static EventWaitHandle Signal(int id){
        return EventWaitHandle.OpenExisting(EventName(id),EventWaitHandleRights.Modify);
    }
    Dialog Probe(){
        Dialog d=Windows.Probe(Id);
        if(d==Dialog.Crash) {
            crash=true;
            if(!Safe.Exists(Fault))Safe.Create(Fault,Safe.Utf.GetBytes(Receipt));
        }
        return crash||Safe.Exists(Fault)?Dialog.Crash:d;
    }
    public string Refresh() {
        CanEnd=false;
        Validate();
        var d=Probe();
        if(d!=Dialog.None){
            Message=d==Dialog.Crash?"检测到崩溃提示，请在游戏窗口处理。":"请检查游戏弹窗。启动器不会自动点击。";
            return d==Dialog.Crash?"异常弹窗":"等待窗口";
        }
        if(Safe.Exists(Pending+".intent")){
            Message="关房请求状态不明，请在游戏内确认。";return "待确认";
        }
        bool pending=Safe.Exists(Pending);
        if(pending){
            bool late=(DateTime.UtcNow-File.GetLastWriteTimeUtc(Pending)).TotalSeconds>=30;
            Message=late?"仍未退出。请查看游戏窗口，不会强制结束。":"已发出关房请求，等待进程与组件退出。";
            return late?"等待超时":"退出中";
        }
        if(!Safe.Dir(Path.GetDirectoryName(Manager.Trace))||!Safe.Exists(Manager.Trace)){
            Message="等待本轮观察记录，可从游戏内退出。";return "启动中";
        }
        var proof=Read();
        if(proof.Ending && !proof.Finish && !proof.Shutdown && proof.Reason!=""){
            Message="观察未通过，可从游戏内退出。原因 "+proof.Reason;return "未通过";
        }
        if(proof.Ending){Message="已开始收尾，等待进程退出。"+proof.Reason;return "收尾中";}
        if(!proof.Playing){Message="等待房主与 255 槽核验，可从游戏内退出。";return "加载中";}
        if(proof.Audit.Ending){Message="SourceMod 正在收尾。";return "收尾中";}
        if(!proof.Audit.Ready){Message="身份核验尚未完成，暂不能关房，可从游戏内退出。";return "核验中";}
        if(proof.Control)try{using(Signal(Id)){CanEnd=true;}}catch(WaitHandleCannotBeOpenedException){}
        Message=CanEnd?"本轮已核对 255 槽。可在游戏中输入 !tank。":"无法使用关房通道，请在游戏内退出。";
        return CanEnd?"房主已连接":"未开放控制";
    }
    public string Request(){
        Refresh();
        Safe.Need(CanEnd,"未发送。"+Message);
        using(var signal=Signal(Id)){
            Validate();
            var proof=Read();
            Safe.Need(proof.Playing&&proof.Control&&!proof.Ending&&proof.Audit.Ready&&Probe()==Dialog.None,"房间状态已改变。");
            // Reserve the request first. An interrupted send must never look like an acknowledgement.
            Safe.Create(Pending+".intent",Safe.Utf.GetBytes(Receipt));
            Validate();
            Safe.Need(signal.Set(),"信号未发出，请在游戏内退出。");
            try {File.Move(Pending+".intent",Pending);}
            catch(IOException ex){throw new IOException("关房请求已发送，无法保存确认标记。请检查游戏。",ex);}
        }
        CanEnd=false;
        return "已请求游戏正常退出，请稍候。仅确认信号已发送。";
    }
    internal static string Outcome(int code,bool fault,bool pending,Evidence proof){
        string prefix="退出码 "+code+"。";
        Safe.Need(code==0 && !fault,prefix+"检测到异常退出或崩溃提示。");
        Safe.Need(proof!=null && proof.Clean && proof.Requested==pending,
            prefix+"收尾证据不完整或与请求不符，不能确认正常退出。");
        Safe.Need(proof.Audit!=null && proof.Audit.Complete,
            prefix+"SourceMod 未完成身份核验或退出收尾。");
        return prefix+"游戏、观察组件与 SourceMod 已完整退出。";
    }
    public string Result() {
        Safe.Need(Exited,"游戏进程尚未退出。");
        int code=game.ExitCode;
        if(code!=0)return Outcome(code,crash,false,null);
        try{
            Safe.Need(Safe.Dir(Manager.History)&&Safe.Text(ticket)==Receipt,"本轮凭据不可用。");
            bool sent=Safe.Exists(Pending);
            Safe.Need(!Safe.Exists(Pending+".intent") && (!sent||Safe.Text(Pending)==Receipt),"关房凭据不完整。");
            return Outcome(code,crash||Safe.Exists(Fault),sent,Read(true));
        }catch(Exception ex){throw new IOException("PID="+Id+" 退出码 0，未确认完整退出。"+ex.Message,ex);}
    }
    public string Watch(Action<string> print) {
        string last="";
        while(!game.WaitForExit(300)){
            string now;
            try{now=Refresh()+"  "+Message;}catch(Exception ex){now="状态待核  "+ex.Message;}
            if(now!=last){print(now);last=now;}
        }
        return Result();
    }
    public string EndWait(int ms){
        Request();
        var timer=Stopwatch.StartNew();
        while(!game.WaitForExit(200)){
            Probe();
            if(timer.ElapsedMilliseconds>=ms)throw new TimeoutException("仍未退出，未强制终止。");
        }
        return Result();
    }
}
}
