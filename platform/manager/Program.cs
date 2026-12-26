// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.IO;
using System.Threading;
using System.Windows.Forms;
using static TankRun.Safe;
namespace TankRun {
internal static class Program {
    internal static T Locked<T>(Func<T> act){
        using(var gate=new Mutex(false,@"Local\TankRun.301.original")){
            bool own;
            try{own=gate.WaitOne(1200);}catch(AbandonedMutexException){own=true;}
            Need(own,"另一个插件操作尚未完成，请稍后再试。");
            try{return act();}finally{gate.ReleaseMutex();}
        }
    }
    internal static string Execute(string request,string location,string id=null){
        return Locked(()=>{
            Manager.Configure(location);
            switch(request){
                case "--check":return Manager.Check();
                case "--state":return Manager.State();
                case "--install":return Manager.Install();
                case "--remove":return Manager.Remove();
                case "--recover":return Manager.Recover();
                case "--room-state":case "--end-room":
                    using(var r=Room.Open(id)){
                        if(request=="--end-room")return r.Request();
                        return r.Refresh()+" "+r.Message+" canEnd="+(r.CanEnd?1:0);
                    }
                default:throw new ArgumentException("无此操作。");
            }
        });
    }
    internal static string Finish(Room r){
        string outcome;
        try{outcome=r.Result()+" "+Manager.Health(r.Id);}
        finally{
            r.Dispose();
            Manager.Output(Locked(()=>Manager.Pending?Manager.Recover():"游戏入口已还原。"));
        }
        return outcome;
    }
    [STAThread] static int Main(string[] argv){
        if(argv.Length==0){
            Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
            try{using(var panel=new Panel()){Application.Run(panel);return 0;}}
            catch(Exception e){MessageBox.Show(e.Message,Manager.Brand,MessageBoxButtons.OK,MessageBoxIcon.Warning);return 1;}
        }
        var stdout=new StreamWriter(Console.OpenStandardOutput(),Safe.Utf){AutoFlush=true};
        Manager.Output=stdout.WriteLine;
        try{
            string op=argv[0];
            if(op=="--kit-check" && argv.Length==1){stdout.WriteLine(Manager.KitSummary());return 0;}
            bool pid=op=="--end-room"||op=="--room-state";
            Need(argv.Length==(pid?3:2),"用法：操作、游戏根目录、可选的进程号。");
            if(op=="--play"||op=="--play-muted"){
                using(var r=Locked(()=>{Manager.Configure(argv[1]);return Manager.Launch(op);})){
                    stdout.WriteLine("GAME pid="+r.Id+" path="+Manager.PlayPath);
                    string last="";
                    try{
                        while(!r.Exited) {
                            string s;
                            try{s=Locked(()=>r.Refresh()+" "+r.Message);}catch(Exception ex){s="等待读取 "+ex.Message;}
                            if(s!=last){stdout.WriteLine(s);last=s;}
                            Thread.Sleep(400);
                        }
                        stdout.WriteLine(Finish(r));
                    }catch{if(!Manager.Ready)stdout.WriteLine("请使用恢复原状。");throw;}
                }
            } else stdout.WriteLine(Execute(op,argv[1],pid?argv[2]:null));
            return 0;
        }catch(Exception e){stdout.WriteLine("ERROR "+e.Message);return 1;}
    }
}
}
