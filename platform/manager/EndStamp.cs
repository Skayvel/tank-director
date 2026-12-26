// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.Threading;
using System.Diagnostics;
using System.Runtime.InteropServices;
using static TankRun.Safe;

namespace TankRun {
// A published process exit code alone isn't sufficient for receipt verification.
// Wait for the actual process handle; never use the launcher's own time as the upper bound.
internal static class EndStamp {
    [DllImport("kernel32.dll",SetLastError=true)]
    static extern bool GetProcessTimes(IntPtr handle,out long created,out long ended,out long kernel,out long user);
    internal struct Reading {
        public long Born,End;
        public int Error;
    }
    static Reading Read(IntPtr handle){
        Reading r;long kernel,user;
        r.Error=GetProcessTimes(handle,out r.Born,out r.End,out kernel,out user)?0:Marshal.GetLastWin32Error();
        return r;
    }
    internal static long Bound(long expected,Func<Reading> query,Action pause,out int count){
        Need(expected>0,"缺少本局的进程创建时间。");
        for(count=1;count<=16;++count){
            var r=query();
            Need(r.Error==0,"进程时间读取失败，系统错误 "+r.Error+"。");
            Need(r.Born==expected,"进程创建时间与本局凭据不同。");
            if(r.End>=expected)return r.End;
            Need(r.End==0,"退出时间早于本局创建时间。");
            if(count<16)pause();
        }
        throw new InvalidOperationException("进程退出时间仍不可用，未计为正常收尾。");
    }
    internal static long Final(Process p,long expected){
        Need(p.WaitForExit(3000),"进程尚未完全结束。");
        int count;
        long end=Bound(expected,()=>Read(p.Handle),()=>Thread.Sleep(20),out count);
        Manager.Output("LIFETIME pid="+p.Id+" created="+expected+" exited="+end+" reads="+count);
        return end;
    }
#if TRIAL
    internal static long Created(Process p) {
        var r=Read(p.Handle);Need(r.Error==0&&r.Born>0,"缺少测试子进程时间。");return r.Born;
    }
#endif
}
}
