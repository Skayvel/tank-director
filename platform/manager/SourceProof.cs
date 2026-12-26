// SPDX-License-Identifier: GPL-3.0-only
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
namespace TankRun {
// Mirrors F12d's bounded sampler. It may stop sampling long before the player leaves.
internal sealed class SourceProof {
    public bool Ready,Ending,Complete;
    public int Samples;
    int line;
    readonly Dictionary<string,string> fields=new Dictionary<string,string>(StringComparer.Ordinal);
    void Check(bool condition) {
        Safe.Need(condition,"SourceMod 第 "+line+" 行不完整或与本轮不符。");
    }
    long N(string key){
        string raw;long n;
        if(!fields.TryGetValue(key,out raw)||!long.TryParse(raw,NumberStyles.None,CultureInfo.InvariantCulture,out n))return -1;
        return n;
    }
    bool Is(string key,string expected){
        string v;return fields.TryGetValue(key,out v)&&v==expected;
    }
    bool All(long value,params string[] keys){
        foreach(var k in keys)if(N(k)!=value)return false;
        return true;
    }
    internal static SourceProof Parse(string text,int pid,long born,long until,Evidence trace) {
        var p=new SourceProof();
        p.Scan(text,pid,born,until,trace);
        return p;
    }
    void Scan(string text,int pid,long born,long until,Evidence trace) {
        Check(born>0 && until>=born && text.Length>0 && text.EndsWith("\n",StringComparison.Ordinal));
        int stage=0,attempts=0,gaps=0,streak=0,count=0,high=0,peak=0;
        long lastTime=born,tick=-1,lastSample=-1,serial=-1,generation=-1,net=-1;
        long[] previous=new long[256],oldUid=new long[256],oldGen=new long[256],oldSm=new long[256],oldNet=new long[256],sequence=new long[256];
        long topRun=0,longest=0;
        int transition=0; // -1 for legacy, 2..255 for a confirmed queued AI, 0 for none
        bool inSample=false,established=false,capacity=false,manual=false;
        var users=new HashSet<long>();
        using(var reader=new StringReader(text)){
            string row;
            while((row=reader.ReadLine())!=null){
                ++line;fields.Clear();
                Check(!Complete && row.Length>0 && row.Length<960);
                var parts=row.Split(' ');
                Check(parts.Length>=5 && parts[0].StartsWith("utc100ns=",StringComparison.Ordinal)
                    && parts[1]=="pid="+pid && parts[2]=="tid="+trace.ThreadId
                    && parts[3].StartsWith("event=",StringComparison.Ordinal));
                foreach(string token in parts){
                    int sep=token.IndexOf('=');
                    Check(sep>0 && sep<token.Length-1 && sep==token.LastIndexOf('='));
                    string k=token.Substring(0,sep);
                    Check(!fields.ContainsKey(k));fields.Add(k,token.Substring(sep+1));
                }
                long now=N("utc100ns");
                Check(now>=lastTime && now<=until);lastTime=now;
                string ev=fields["event"];
                if(ev=="stop"||ev=="incomplete")throw new InvalidDataException("SourceMod 报告 "+ev+"，本轮未通过。");
                if(manual)Check(ev=="end"||ev=="dependency"||ev=="unload");
                if(inSample)Check(ev=="identity"||ev=="sample"||ev=="check"||ev=="unconfirmed");
                if(transition!=0)Check(ev=="unconfirmed");
                switch(ev) {
                case "attach":Check(stage==0 && Is("version","F12d") && N("once")==1);stage=1;break;
                case "load":Check(stage==1 && All(1,"engine","local") && N("smAPI")==22 && N("tables")==2);stage=2;break;
                case "start":Check(stage==2 && All(255,"arg","global","manager","compiled"));stage=3;break;
                case "armed":
                    Check(stage==3 && Is("map","c2m2_fairgrounds") && Is("mode","tankrun") && All(1,"observe","sameOwner"));
                    stage=4;break;
                case "capacity":Check(stage==4 && !capacity && N("value")==255 && N("active")==1);capacity=true;break;
                case "state":
                    Check(stage==4 && All(255,"arg","global","engine","sm") && N("error")==0);
                    if(N("action")==1){
                        Check(capacity && All(1,"connected","inGame","local","host") && N("client")==255);
                        stage=5;
                    }else Check(N("action")==0);
                    break;
                case "inspect":
                    // After attempt 240, only unresolved protected transitions buy another attempt.
                    Check(stage==5 && attempts<251 && (attempts<240 || gaps>0) && N("tick")>tick && All(255,"arg","global","engine","sm","client")
                        && All(256,"svMax","clMax","svN","clN") && All(8,"svBits","clBits"));
                    attempts++;tick=N("tick");topRun=0;count=0;high=0;users.Clear();inSample=true;break;
                case "check":
                    Check(inSample && count==0 && transition==0 && fields.Count==9 && Is("c","0"));
                    if(Is("stage","0")){
                        // N() also returns -1 for malformed or absent fields. Require the literal token.
                        Check(Is("index","-1") && Is("a","0") && Is("b","0"));
                        transition=-1;
                    }else{
                        long index=N("index");
                        Check(Is("stage","29") && index>=2 && index<=255 &&
                            Is("index",index.ToString(CultureInfo.InvariantCulture)) && Is("a","1") && Is("b","1"));
                        transition=(int)index;
                    }
                    break;
                case "unconfirmed":
                    long suspect=N("slot");
                    Check(inSample && transition!=0 && fields.Count==8 && N("tick")==tick &&
                        Is("detail","0") && suspect>=2 && suspect<=255 && Is("slot",suspect.ToString(CultureInfo.InvariantCulture)));
                    Check(transition<0 ? (Is("why","7") || Is("why","8")) : (Is("why","13") && suspect==transition));
                    Check(++gaps<12);
                    // Keep established owner evidence but never count a gap or bridge any identity run across it.
                    Array.Clear(previous,0,previous.Length);
                    lastSample=-1;streak=0;transition=0;inSample=false;break;
                case "identity":
                    long slot=N("slot"),uid=N("uid"),sm=N("sm"),gen=N("gen"),network=N("net");
                    Check(inSample && N("tick")==tick && slot>high && slot<=255 && N("key")==slot-1 &&
                        uid>0 && users.Add(uid) && sm>=0 && sm<uint.MaxValue && (sm&255)==slot &&
                        gen>0 && network>=0 && network<=1023 && N("sequence")>0);
                    sequence[slot]=(previous[slot]>0 && tick-previous[slot]==15 && oldUid[slot]==uid &&
                        oldGen[slot]==gen && oldSm[slot]==sm && oldNet[slot]==network)?sequence[slot]+1:1;
                    Check(N("sequence")==sequence[slot]);
                    previous[slot]=tick;oldUid[slot]=uid;oldGen[slot]=gen;oldSm[slot]=sm;oldNet[slot]=network;
                    if(slot==255)topRun=sequence[slot];
                    if(count==0){
                        Check(slot==1 && N("bot")==0 && uid==trace.HostUid && sm==trace.HostSerial);
                        if(serial>=0)Check(serial==sm && generation==gen && net==network);
                        serial=sm;generation=gen;net=network;
                        Check(N("sequence")==((tick-lastSample==15 && lastSample>=0)?streak+1:1));
                    }else Check(N("bot")==1);
                    count++;high=(int)slot;break;
                case "sample":
                    Check(inSample && Samples<240 && count>0 && N("tick")==tick && N("n")==Samples+1 && N("total")==255 &&
                        N("active")==count && N("bots")==count-1 && N("high")==high);
                    streak=lastSample>=0 && tick-lastSample==15?streak+1:1;
                    Check(N("streak")==streak);
                    Check(N("topRun")==topRun);longest=Math.Max(topRun,longest);
                    peak=Math.Max(peak,high);Samples++;lastSample=tick;gaps=0;inSample=false;
                    if(streak>=12)established=true;
                    break;
                case "manual-end":
                    Check(stage==5 && established && gaps==0 && N("tick")>tick && N("sameOwner")==1 &&
                        N("connected")==0 && N("samples")==Samples);
                    Ending=manual=true;break;
                case "end":
                    Check(stage==5 && established && gaps==0 && N("samples")==Samples && N("total")==255 &&
                        N("topRun")==longest && N("high")==peak && N("complete")==1 && All(0,"gaps","listener","hook"));
                    Ending=true;stage=6;break;
                case "dependency":
                    Check(stage==6 && All(1,"released","ended"));stage=7;break;
                case "unload":
                    Check(stage==7 && N("end")==1 && N("failed")==0);Complete=true;break;
                default:Check(false);break;
                }
            }
        }
        Ready=established && !Ending && !inSample && gaps==0;
    }
}
}
