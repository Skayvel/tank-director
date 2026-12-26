// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.IO;
using System.Linq;
using System.Threading.Tasks;
using System.Windows.Forms;
using System.Text;
using static TankRun.Safe;
using WPanel=System.Windows.Forms.Panel;

namespace TankRun {
internal sealed class Panel:Form {
    static Color Ink=Color.FromArgb(21,34,51), Navy=Color.FromArgb(17,34,55),
        Muted=Color.FromArgb(68,88,108), Paper=Color.FromArgb(240,244,248),
        Line=Color.FromArgb(206,217,227), Orange=Color.FromArgb(255,175,70),
        Rust=Color.FromArgb(155,52,30),Ocean=Color.FromArgb(2,96,109),Mint=Color.FromArgb(193,244,224);
    const string NameText="Tank Run 255  ·  原游戏插件管理";
    readonly float scale;
    readonly Button act,remove,choose,check,repair;
    readonly TextBox path,detail;
    readonly CheckBox silent;
    readonly Label badge,status,purpose,indicator,head,metric;
    readonly Timer timer=new Timer{Interval=700};
    readonly ToolTip help=new ToolTip{InitialDelay=350,AutoPopDelay=8000};
    Room room;
    bool busy,ready,valid,hasFolder,recover,partial,removing;
    string lastOutput="",lastDisplay="";
    readonly bool preview;
    int D(int n)=>(int)Math.Round(scale*n);
    Font Face(float size,bool bold=false,string family="Microsoft YaHei UI")=>new Font(family,size*scale,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);
    T Put<T>(Control parent,T c,int x,int y,int w,int h)where T:Control {
        c.SetBounds(D(x),D(y),D(w),D(h));parent.Controls.Add(c);return c;
    }
    Label Word(Control parent,string text,int x,int y,int w,int h,float size,Color ink,bool bold=false,ContentAlignment align=ContentAlignment.MiddleLeft,string font="Microsoft YaHei UI") {
        return Put(parent,new Label{Text=text,ForeColor=ink,AutoEllipsis=true,Font=Face(size,bold,font),AutoSize=false,BackColor=Color.Transparent,
             UseMnemonic=false,TextAlign=align,Padding=Padding.Empty,Margin=Padding.Empty},x,y,w,h);
    }
    Button ActionButton(Control parent,string text,int x,int y,int w,int h,bool primary=false){
        var b=Put(parent,new Button{Text=text,TextAlign=ContentAlignment.MiddleCenter,UseVisualStyleBackColor=false,
            Font=Face(primary?16:14,true),Cursor=Cursors.Hand,FlatStyle=FlatStyle.Flat,BackColor=primary?Orange:Color.White,
            ForeColor=Ink,Padding=Padding.Empty,Margin=Padding.Empty},x,y,w,h);
        b.FlatAppearance.BorderColor=Line;b.FlatAppearance.BorderSize=primary?0:1;
        b.FlatAppearance.MouseOverBackColor=primary?Color.FromArgb(255,192,107):Paper;
        b.FlatAppearance.MouseDownBackColor=primary?Color.FromArgb(244,157,45):Line;
        return b;
    }
    WPanel Block(Control parent,int x,int y,int w,int h,Color color)=>Put(parent,new WPanel{BackColor=color},x,y,w,h);
    protected override void Dispose(bool disposing){
        if(disposing){timer.Dispose();help.Dispose();if(room!=null)room.Dispose();}
        base.Dispose(disposing);
    }
    public Panel(bool mock=false,int dpi=0){
        preview=mock;
        using(var dc=CreateGraphics())scale=(dpi>0?dpi:dc.DpiX)/96f;
        AutoScaleMode=AutoScaleMode.None;Text=NameText;StartPosition=FormStartPosition.CenterScreen;
        Font=Face(14);BackColor=Paper;DoubleBuffered=true;FormBorderStyle=FormBorderStyle.FixedSingle;
        MaximizeBox=false;AutoScroll=true;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        Rectangle area=Screen.PrimaryScreen.WorkingArea;
        ClientSize=new Size(Math.Min(D(740),area.Width-D(24)),Math.Min(D(546),area.Height-D(60)));
        var canvas=Block(this,0,0,740,546,Paper);
        var bar=Block(canvas,0,0,740,92,Navy);
        bar.Paint+=(o,e)=>{
            e.Graphics.SmoothingMode=SmoothingMode.AntiAlias;
            using(var brush=new SolidBrush(Orange))
            for(int i=0;i<3;i++){
                int x=D(24+9*i);
                e.Graphics.FillPolygon(brush,new[]{new Point(x+D(9),D(22)),new Point(x+D(15),D(22)),new Point(x+D(6),D(46)),new Point(x,D(46))});
            }
        };
        Word(bar,"TANK RUN",62,10,163,44,29,Color.White,true,ContentAlignment.MiddleLeft,"Segoe UI");
        Word(bar,"255",224,10,88,44,29,Orange,true,ContentAlignment.MiddleLeft,"Segoe UI");
        Word(bar,"个人房主插件    /    求生之路 2",24,51,430,26,14,Color.FromArgb(202,218,235));
        badge=Word(bar,"正在检测",500,21,214,29,17,Mint,true,ContentAlignment.MiddleRight);
        metric=Word(bar,"F50.3  ·    本机离线",415,50,299,24,13,Color.FromArgb(196,212,228),false,ContentAlignment.MiddleRight);
        var folder=Block(canvas,20,108,700,121,Color.White);
        Word(folder,"现有游戏目录",17,10,175,26,15,Ink,true);
        Word(folder,"请选择原有的 left4dead2.exe",178,10,502,26,13,Muted,false,ContentAlignment.MiddleRight);
        var box=Block(folder,20,43,532,36,Paper);
        path=Put(box,new TextBox{ReadOnly=true,BorderStyle=BorderStyle.None,Font=Face(14,false,"Segoe UI"),
             ForeColor=Ink,BackColor=Paper,TabStop=true,AccessibleName="原游戏目录"},10,7,512,23);
        choose=ActionButton(folder,"选择游戏…",564,42,116,38);
        purpose=Word(folder,"检查当前 Steam 游戏的版本和插件入口。",17,84,666,28,13,Muted);
        var card=Block(canvas,20,241,700,187,Color.White);
        head=Word(card,"正在检测游戏",17,11,490,32,21,Ink,true);
        silent=Put(card,new CheckBox{Text="静音启动",AutoSize=false,Cursor=Cursors.Hand,TextAlign=ContentAlignment.MiddleLeft,
             Font=Face(14),ForeColor=Muted,AccessibleName="本次游戏静音启动"},567,15,114,30);
        status=Word(card,"只使用本机游戏文件。",17,47,663,25,14,Muted);
        act=ActionButton(card,"安装插件",20,82,256,47,true);
        remove=ActionButton(card,"卸载插件",286,82,126,47);
        repair=ActionButton(card,"插件目录",422,82,126,47);
        check=ActionButton(card,"重新检测",558,82,122,47);
        Block(card,20,144,660,1,Line);
        Word(card,"游戏内按 Y 聊天",17,151,125,27,13,Muted);
        Word(card,"!tank",145,149,57,28,15,Ocean,true,ContentAlignment.MiddleLeft,"Consolas");
        Word(card,"主菜单",202,151,70,27,13,Muted);
        Word(card,"!tank3",282,149,72,28,15,Ocean,true,ContentAlignment.MiddleLeft,"Consolas");
        Word(card,"槽位菜单",350,151,90,27,13,Muted);
        Word(card,"单图  ·  黑色狂欢节「游乐场」",451,151,232,27,13,Muted,false,ContentAlignment.MiddleRight);
        indicator=Word(canvas,"使用提示",20,437,150,26,13,Ocean,true);
        Word(canvas,"从 Steam 普通启动时使用原有插件配置",233,437,485,26,13,Muted,false,ContentAlignment.MiddleRight);
        detail=Put(canvas,new TextBox{BorderStyle=BorderStyle.None,Font=Face(14),ReadOnly=true,Multiline=true,WordWrap=true,
             ScrollBars=ScrollBars.Vertical,TabStop=true,BackColor=Paper,ForeColor=Ink,AccessibleName="详细信息"},23,469,697,66);
        help.SetToolTip(choose,"选择已有的游戏主程序，不会复制游戏。");
        help.SetToolTip(repair,"查看本插件在原游戏目录中的位置。");
        help.SetToolTip(remove,"移除本插件，保留用户设置、改动文件和日志。");
        help.SetToolTip(silent,"仅本次使用 -nosound，不修改系统音量。");
        help.SetToolTip(check,"检查原游戏版本和插件完整性，不会开始游戏。");
        if(preview)return;
        Manager.Output=s=>lastOutput=s;
        choose.Click+=(o,e)=>Browse();
        check.Click+=async(o,e)=>await Inspect();
        act.Click+=async(o,e)=>{
            if(room!=null){await End();return;}
            if(recover)await Apply("--recover");
            else if(removing)await Apply("--remove");
            else if(ready)await Play();
            else await Apply("--install");
        };
        remove.Click+=async(o,e)=>await Apply("--remove");
        repair.Click+=(o,e)=>{
            try{
                if(!busy&&room==null&&ready&&Manager.Ready)
                    Process.Start(new ProcessStartInfo(Manager.Home){UseShellExecute=true});
            }catch(Exception ex){Info("插件位置",ex.Message,true);}
        };
        timer.Tick+=async(o,e)=>await Poll();
        FormClosing+=(o,e)=>{
            if(e.CloseReason==CloseReason.UserClosing&&(busy||room!=null)){
                e.Cancel=true;WindowState=FormWindowState.Minimized;
            }
        };
        Shown+=(o,e)=>{
            SetRoot("");
            Resting("请选择要使用的求生之路 2 游戏目录。","");
        };
        LockUi(true);
    }
    void SetRoot(string p){
        path.Text=p;path.SelectionStart=0;path.SelectionLength=0;path.ScrollToCaret();help.SetToolTip(path,p);
    }
    async void Browse(){
        if(busy||room!=null)return;
        using(var dlg=new OpenFileDialog{Title="选择现有游戏中的 left4dead2.exe",FileName="left4dead2.exe",
            Filter="求生之路 2 (left4dead2.exe)|left4dead2.exe",RestoreDirectory=true,CheckFileExists=true,Multiselect=false}){
            if(Directory.Exists(path.Text))dlg.InitialDirectory=path.Text;
            if(dlg.ShowDialog(this)!=DialogResult.OK)return;
            if(!String.Equals(Path.GetFileName(dlg.FileName),"left4dead2.exe",StringComparison.OrdinalIgnoreCase)){
                Warn("请选择原游戏主程序 left4dead2.exe。");return;
            }
            SetRoot(Path.GetDirectoryName(dlg.FileName));await Inspect();
        }
    }
    void Info(string label,string note,bool alert=false){
        indicator.Text=label;indicator.ForeColor=alert?Rust:Ocean;
        if(lastDisplay!=note){
            detail.Text=note.Replace("\r\n","\n").Replace("\n","\r\n");
            detail.SelectionStart=0;detail.SelectionLength=0;detail.ScrollToCaret();lastDisplay=note;
        }
    }
    void LockUi(bool locked){
        busy=locked;
        bool free=room==null&&!locked;
        choose.Enabled=check.Enabled=free;
        repair.Enabled=free&&ready&&!recover;
        remove.Enabled=free&&(ready||partial||removing)&&!recover;
        silent.Enabled=free&&!removing&&!recover;
        act.Enabled=!locked&&(room!=null?room.CanEnd:(valid||recover||removing));
        act.BackColor=act.Enabled?Orange:Color.FromArgb(224,230,234);
    }
    void Warn(string message){
        badge.Text="需要处理";badge.ForeColor=Orange;
        head.Text="请查看下方提示";status.Text="保留原文件，处理提示后重新检测。";
        Info("状态提示",message,true);LockUi(false);
    }
    void Resting(string summary,string goal,string note="",bool error=false){
        badge.Text=recover?"等待恢复":removing?"卸载中断":partial?"安装中断":!valid?"需要检查":ready?"已安装  /  待装载":"尚未安装";
        badge.ForeColor=valid?Mint:Orange;
        metric.Text=(ready&&goal.Length>0?"255 总槽  ·  目标 "+goal:"F50")+"    ·    本地离线";
        purpose.Text=summary;
        head.Text=recover?"请先恢复游戏入口":removing?"继续上次卸载":partial?"继续上次安装":ready?"在原游戏中开房":"安装到现有游戏";
        status.Text=recover?"游戏已退出时可恢复。游戏仍在运行时，请先正常退出。":
            removing?"保留已归档的设置和日志，继续移除本插件。":
            ready?"关房自动恢复外部入口、原按键和模组清单，保留 Tank Run 菜单存档。":
            "插件安装到 left4dead2\\addons\\tankrun255，安装后可随时卸载。";
        act.Text=recover?"恢复原入口":removing?"继续卸载":partial?"继续安装":ready?"装载并进入游戏":"安装插件";
        if(!valid&&!recover&&!partial&&!removing){
            head.Text=hasFolder?"插件需要检查":"请选择匹配的游戏主程序";
            status.Text=hasFolder?"已保留现有文件。请按下方提示检查。":"支持与本机版本匹配的 Windows 版求生之路 2。";
            act.Text="未通过检测";
        }
        var hint=recover?"关掉本轮游戏后点「恢复原入口」。完成前请勿用 Steam 再次启动游戏。":
            "只在本机离线游玩，不可连接受 VAC 保护的服务器。看到游戏插件提示时请核对后点「确定」。"+
            (ready?"\n出门时若第一下只解锁，请松开 E，稍等再按一次。":"\n安装只写入插件文件，不复制游戏。卸载后重装可读回菜单设置。");
        Info(error?"需要检查":note.Length>0?"操作结果":"使用提示",note.Length>0?note:hint,error);
        LockUi(false);
    }
    async Task Inspect(string note="",bool error=false){
        if(room!=null)return;
        string p=path.Text;
        LockUi(true);valid=ready=hasFolder=recover=partial=removing=false;
        head.Text="正在检测游戏和插件…";badge.Text="检查中";
        string summary="请检查游戏路径",goal="",fault="";
        try{
            await Task.Run(()=>Program.Locked(()=>{
                Manager.Configure(p);Manager.LoadKit();
                hasFolder=Dir(Manager.Home);
                ready=Manager.Ready;recover=Manager.Pending;partial=Manager.Partial;removing=Manager.Removing;
                if(recover){
                    room=Room.Resume();summary="已找到本轮切换记录。还原完成前不要重复启动。";
                }else if(removing)summary="保留了上一次的卸载记录。";
                else {summary=Manager.Check();valid=true;}
                if(ready)goal=Manager.Setting();
                return true;
            }));
        } catch(Exception e){valid=false;fault=e.Message;}
        if(room!=null){Live();return;}
        if(fault.Length>0){note=(note.Length>0?note+"\n":"")+fault;error=true;}
        Resting(summary,goal,note,error);
    }
    async Task Apply(string command){
        if(busy||room!=null)return;
        if(command=="--remove"&&MessageBox.Show(this,
             "卸载当前目录中的 Tank Run 插件？\n\n菜单设置、预设、日志和有改动的文件会保存在本机。原游戏及其他插件保留。",Manager.Brand,
             MessageBoxButtons.OKCancel,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.OK)return;
        string p=path.Text;
        LockUi(true);head.Text=command=="--install"?"正在安装插件…":command=="--recover"?"正在恢复原入口…":"正在备份并卸载…";
        badge.Text="处理中";Info("正在处理","请等待操作结束，暂时不要启动游戏。");
        string note;bool error=false;
        try{note=await Task.Run(()=>Program.Execute(command,p));}
        catch(Exception e){note=e.Message;error=true;}
        await Inspect(note,error);
    }
    async Task Play(){
        if(busy||room!=null||!ready||!valid)return;
        string p=path.Text;
        bool mute=silent.Checked;
        LockUi(true);head.Text="正在装载…";lastOutput="";badge.Text="准备开房";
        Info("本地开房","检查原入口并启用插件，请勿从 Steam 重复启动。");
        try{
            room=await Task.Run(()=>Program.Locked(()=>{Manager.Configure(p);return Manager.Launch(mute?"--play-muted":"--play");}));
            Live();
        }catch(Exception e){await Inspect(e.Message+(lastOutput.Length==0?"":"\n"+lastOutput),true);}
    }
    void Live(){
        purpose.Text="本局使用原游戏主程序  ·  PID "+room.Id;
        badge.ForeColor=Mint;badge.Text="本机开房";head.Text="正在读取本局状态";
        status.Text="可以最小化管理器。游戏关闭后将自动恢复原入口。";
        act.Text="结束本局并恢复";LockUi(false);
        Info("装载状态",lastOutput+"\n若看到插件提示，请核对并点「确定」。");
        timer.Start();
    }
    async Task End(){
        if(busy||room==null||!room.CanEnd)return;
        LockUi(true);timer.Stop();
        try{Info("关房请求",await Task.Run(()=>Program.Locked(room.Request)));}
        catch(Exception e){Info("未确认关房",e.Message,true);}
        act.Enabled=false;busy=false;timer.Start();
    }
    async Task Poll(){
        if(room==null||busy)return;
        timer.Stop();
        var r=room;
        if(r.Exited){
            LockUi(true);badge.Text="正在还原";head.Text="正在恢复本局入口…";
            string res;bool error=false;lastOutput="";
            try{res=await Task.Run(()=>Program.Finish(r));}
            catch(Exception e){res=e.Message;error=true;}
            room=null;
            await Inspect(res+(lastOutput.Length>0?"\n"+lastOutput:""),error);
            return;
        }
        busy=true;
        string state="正在检查",message="";
        bool issue=false,enabled=false;
        try {
            await Task.Run(()=>Program.Locked(()=>{
                state=r.Refresh();message=r.Message;enabled=r.CanEnd;
                var why=Manager.Failure(r.Id);
                if(why.Length>0){issue=true;state="本局未通过核验";message=why;}
                else if(enabled){
                    try {message=Manager.Health(r.Id)+"。在游戏内按 Y 输入 !tank 或 !tank3。";}
                    catch(Exception e){issue=true;state="请检查玩法插件";message=e.Message;}
                }
                return true;
            }));
        }catch(Exception e){state="正在读取";message=e.Message;}
        if(IsDisposed)return;
        badge.ForeColor=issue?Orange:Mint;
        badge.Text=issue?"需要检查":enabled?"本局已就绪":"本机开房";
        head.Text=state;
        status.Text="退出本局后自动恢复原入口。关闭管理器窗口会将其最小化。";
        Info(issue?"本轮提示":"游戏状态",message+(issue?"\n可在游戏内退出。管理器会保留运行记录。":enabled?"\n红门若只解锁，请松开 E，稍等再按一次。":"\n看到插件提示时，请核对后点「确定」。"),issue);
        LockUi(false);act.Enabled=enabled;timer.Start();
    }
#if TRIAL
    internal void Preview(int n,string dir){
        SetRoot(@"C:\Example\Left 4 Dead 2");
        valid=true;hasFolder=ready=n!=0;recover=n==2;
        Resting(ready?"原游戏匹配 · 已安装 · 10 项校验通过 · 237 个组件 · 目标 254 · 临时停用入口 4（含 Skeeto）":
                     "原游戏匹配 · 未安装 · 10 项校验通过 · 临时停用入口 4（含 Skeeto）","254");
        if(n==3){act.Text="结束本局并恢复";head.Text="房主已连接";badge.Text="本局已就绪";
            remove.Enabled=repair.Enabled=choose.Enabled=check.Enabled=silent.Enabled=false;
            Info("游戏状态","玩法已就绪 · 目标 254。在游戏内按 Y 输入 !tank 或 !tank3。\n红门若只解锁，请松开 E，稍等再按一次。");}
        var surface=Controls[0];
        Controls.Remove(surface);surface.Visible=true;
        surface.CreateControl();surface.PerformLayout();
        using(surface)using(var bmp=new Bitmap(surface.Width,surface.Height)){
            surface.DrawToBitmap(bmp,surface.ClientRectangle);bmp.Save(Path.Combine(dir,"preview-"+D(96)+"-"+n+".png"));
        }
    }
#endif
}
}
