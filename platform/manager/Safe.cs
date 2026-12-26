// SPDX-License-Identifier: GPL-3.0-only
// Tank Run | Personal 255 | private Windows x86 listen profile
using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net.NetworkInformation;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using Microsoft.Win32.SafeHandles;

[assembly: System.Runtime.Versioning.TargetFramework(".NETFramework,Version=v4.8",FrameworkDisplayName=".NET Framework 4.8")]
[assembly: AssemblyTitle("Tank Run 255 · 原游戏插件管理")]
[assembly: AssemblyProduct("Tank Run")]
[assembly: AssemblyVersion("0.50.3.0")]
[assembly: AssemblyFileVersion("0.50.3.0")]
namespace TankRun {
internal static class Safe {
    [StructLayout(LayoutKind.Sequential)]
    struct Info {
        public uint Attributes;
        public System.Runtime.InteropServices.ComTypes.FILETIME Creation, Access, Write;
        public uint Volume, High, Low, Links, IndexHigh, IndexLow;
    }
    [DllImport("kernel32", SetLastError=true)]
    static extern bool GetFileInformationByHandle(SafeFileHandle handle, out Info info);
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    struct StreamInfo {
        public long Size;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst=296)] public string Name;
    }
    [DllImport("kernel32", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    static extern IntPtr FindFirstStreamW(string path, int mode, out StreamInfo info, int flags);
    [DllImport("kernel32", CharSet=CharSet.Unicode, ExactSpelling=true, SetLastError=true)]
    static extern bool FindNextStreamW(IntPtr handle, out StreamInfo info);
    [DllImport("kernel32")] static extern bool FindClose(IntPtr handle);
    public static bool Single(string path) {
        StreamInfo info;
        var p=FindFirstStreamW(path,0,out info,0);
        if(p==IntPtr.Zero||p==new IntPtr(-1)) return false;
        try {return info.Name=="::$DATA" && !FindNextStreamW(p,out info) && Marshal.GetLastWin32Error()==38;}
        finally {FindClose(p);}
    }
    public static readonly UTF8Encoding Utf=new UTF8Encoding(false,true);
    public static void Need(bool ok,string message) {
        if(!ok) throw new InvalidOperationException(message);
    }
    public static string Under(string folder,string rel) {
        var root=Path.GetFullPath(folder).TrimEnd('\\')+"\\";
        Need(rel.Length>0 && !rel.Contains("\\") && !rel.Contains(":") && !Path.IsPathRooted(rel)
            && rel.Split('/').All(p=>p.Length>0 && !p.EndsWith(".") && !p.EndsWith(" ")), "不安全的相对路径");
        var full=Path.GetFullPath(Path.Combine(root,rel));
        Need(full.StartsWith(root,StringComparison.OrdinalIgnoreCase) && full.Length<250, "路径越界或太长");
        return full;
    }
    public static bool Exists(string path,bool dir=false) {
        FileAttributes a;
        try {a=File.GetAttributes(path);} catch(FileNotFoundException) {return false;} catch(DirectoryNotFoundException) {return false;}
        Need((a&FileAttributes.ReparsePoint)==0 && dir==((a&FileAttributes.Directory)!=0), "遇到链接或路径类型冲突，已停止\n"+path);
        return true;
    }
    public static bool Dir(string path,bool create=false) {
        var a=new DirectoryInfo(path);
        if(a.Parent!=null && !Dir(a.Parent.FullName,create))return false;
        if(Exists(path,true))return true;
        if(!create)return false;
        Directory.CreateDirectory(path);
        return Exists(path,true);
    }
    public static FileStream Read(string path,FileShare share=FileShare.Read) {
        Need(Exists(path),"缺少文件\n"+path);
        var f=new FileStream(path,FileMode.Open,FileAccess.Read,share,8192,FileOptions.SequentialScan);
        Info i;
        if(!GetFileInformationByHandle(f.SafeFileHandle,out i)||i.Links!=1||
           (i.Attributes&(uint)FileAttributes.ReparsePoint)!=0) {
            f.Dispose();throw new IOException("不支持硬链接或重定向文件\n"+path);
        }
        return f;
    }
    public static string Identity(FileStream input) {
        Info i;
        Need(GetFileInformationByHandle(input.SafeFileHandle,out i)&&i.Links==1,"观察记录不可核实。");
        return i.Volume+"-"+i.IndexHigh+"-"+i.IndexLow;
    }
    public static string Hex(byte[] b) {return BitConverter.ToString(b).Replace("-","").ToLowerInvariant();}
    public static string Hash(byte[] input) {using(var h=new SHA256Cng())return Hex(h.ComputeHash(input));}
    public static void Create(string path,byte[] bytes) {
        using(var f=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
            f.Write(bytes,0,bytes.Length);f.Flush(true);
        }
    }
    public static string Text(string path) {
        using(var f=Read(path))using(var r=new StreamReader(f,Utf))return r.ReadToEnd();
    }
    public static void Idle(bool ports=false) {
#if TRIAL
        Trials.RequireFixture();
#elif FIXTURE
        Tests.Idle();
#else
        foreach(var name in new[]{"left4dead2","srcds"})
            foreach(var p in Process.GetProcessesByName(name))using(p)
                Need(p.HasExited,"检测到游戏或专服正在运行。请在退出后重试。");
        if(ports) Need(!IPGlobalProperties.GetIPGlobalProperties().GetActiveUdpListeners()
            .Any(a=>a.Port==27049||a.Port==27005),"本地 UDP 27049 或 27005 正被占用。");
#endif
    }
}
}
