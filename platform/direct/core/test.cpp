// SPDX-License-Identifier: GPL-3.0-or-later
#include "private301.h"
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <string>
#include <algorithm>
struct Mock {
    std::vector<std::string> v={"host","-game","left4dead2","-insecure","-console","-ip","127.0.0.1",
        "-port","27049","-play255","-tr263_f12","-tr263_f3","-tr263_runtime","-tr263_probe","-tr263_bridge",
        "-novid","-sw","-w","1280","-h","720","-nojoy","-skiploadingworkshopaddons","+sv_lan","1",
        "+mp_gamemode","tankrun","+tr263_dual_sample","+exec","tr263_menu48.cfg","+sm_basepath",tr301::base};
    int ParmCount(){return static_cast<int>(v.size());}
    const char* GetParm(int i){return v.at(i).c_str();}
    int FindParm(const char* k){for(int i=1;i<ParmCount();++i)if(v[i]==k)return i;return 0;}
    const char* ParmValue(const char* k,const char* fallback){
        int i=FindParm(k);return i&&i+1<ParmCount()?GetParm(i+1):fallback;
    }
};
int checks=0;
void expect(bool ok,const char* label){
    printf("%s %s\n",ok?"ok":"FAILED",label);
    if(!ok)exit(1);
    ++checks;
}
#include "personal_timer.h"
int main(){
    using tr305::privateDelta;
    const float tm=1.0f/30, fast=.01f, a=2188*tm,b=2187*tm;
    expect(privateDelta(a,b,fast,255,2188)==fast,"verified 100Hz");
    expect(privateDelta(a,b,tm,255,2188)==a-b,"30Hz");
    expect(privateDelta(a,b,fast,18,2188)==a-b,"other capacity");
    expect(privateDelta(a,b,fast,255,2189)==a-b,"wrong tick domain");
    expect(privateDelta(a,a,fast,255,2188)==0,"frozen tick");
    expect(privateDelta(b,a,fast,255,2187)==b-a,"clock reset");
    expect(privateDelta(a,b-tm,fast,255,2188)>.06f,"two steps");
    expect(privateDelta(1.0f,.99f,fast,255,100)==1.0f-.99f,"actual 100 domain");
    expect(privateDelta(.0f,b,fast,255,0)==-b,"map start");
    for(int map=0;map<12;++map){
        double elapsed=0, target=0;
        int due=0; float last=0;
        for(int t=1;t<=6600;t++){
            float step=(map%3==0 || (map%3==2 && t>2200 && t<=4400))?fast:tm;
            float now=float(t)*((map%2)?step:tm);
            float dt=t==1?step:privateDelta(now,last,step,255,t);
            last=now;
            elapsed+=dt;target+=step;
            if(dt<=0 || dt>0.034 || elapsed-target>.001 || target-elapsed>.001)exit(30);
            if(elapsed+0.0001>=2*(due+1))++due;
        }
        expect(due==int((target+.0001)/2),"map cadence");
    }
    using namespace tr301;
    Mock good;
    expect(arguments(&good,false),"F49Q + private base");
    expect(!arguments(&good,true),"reject dedicated interface");
    expect(!arguments<Mock>(nullptr,false),"reject missing cmd");
    for(auto k:{"-game","-insecure","-ip","-play255","-tr263_f3","-tr263_runtime","-tr263_probe","-tr263_bridge","+sv_lan","+sm_basepath"}){
        Mock m;
        m.v.erase(m.v.begin()+m.FindParm(k));
        expect(!arguments(&m,false),("reject missing "+std::string(k)).c_str());
        m=good;m.v.emplace_back(k);
        expect(!arguments(&m,false),("reject duplicate "+std::string(k)).c_str());
    }
    for(auto k:{"-tr_native_slots","-secure","-dedicated","+sm_corecfgfile","-sm_corecfgfile","+sm_corecfgfile=x","-sm_basepath","+sm_basepath=addons/sourcemod","+SV_LAN","-ip=0.0.0.0"}){
        auto m=good;m.v.emplace_back(k);expect(!arguments(&m,false),k);
    }
    for(auto v:{"addons/sourcemod","../addons/sourcemod","addons/tankrun_js/sourcemod/",""}){
        Mock m;m.v.back()=v;expect(!arguments(&m,false),"reject wrong base argument");
        expect(!config(v,nullptr),"reject wrong readback");
    }
    for(auto k:{"-game","-ip","+sv_lan"}){
        Mock m;m.v[m.FindParm(k)+1]="0";expect(!arguments(&m,false),k);
    }
    expect(config(base,nullptr),"private cvar");
    expect(!config(nullptr,nullptr),"reject missing readback");
    expect(!config(base,"addons/sourcemod/configs/core.cfg"),"reject external cfg");
    expect(!config(base,""),"reject explicit empty alternate");
    for(auto root:{L"D:\\Test Library\\Owned Edition",L"C:\\TestFolder\\tr301_test\\client",L"E:\\\u6d4b\u8bd5\\demo"}){
        std::wstring path=root,host=path+L"\\left4dead2.exe",dll=path+bin+coreName,loader=path+bin+loaderName;
        std::wstring mod=path+L"\\left4dead2";
        char game[MAX_PATH];
        expect(WideCharToMultiByte(CP_UTF8,0,mod.c_str(),-1,game,MAX_PATH,nullptr,nullptr)>0,"encode synthetic game");
        expect(paths(host.c_str(),dll.c_str(),loader.c_str(),game),"matching synthetic root");
        expect(!paths((host+L".bak").c_str(),dll.c_str(),loader.c_str(),game),"reject host alias");
        expect(!paths(host.c_str(),dll.c_str(),loader.c_str(),"C:\\wrong\\left4dead2"),"reject wrong game dir");
        expect(!paths(host.c_str(),dll.c_str(),loader.c_str(),nullptr),"reject no game dir");
        expect(!paths(host.c_str(),dll.c_str(),(path+L"\\left4dead2\\addons\\sourcemod\\bin\\"+loaderName).c_str(),game),"reject default loader");
        expect(!paths(host.c_str(),(path+L"\\left4dead2\\addons\\sourcemod\\bin\\"+coreName).c_str(),loader.c_str(),game),"reject default core");
        expect(!paths(host.c_str(),(path+bin+L"..\\bin\\"+coreName).c_str(),loader.c_str(),game),"reject path traversal");
        expect(!paths(host.c_str(),(path+L"2"+bin+coreName).c_str(),loader.c_str(),game),"reject sibling");
        expect(!paths(host.c_str(),(dll+L".bak").c_str(),loader.c_str(),game),"reject wrong core filename");
        std::replace(game,game+strlen(game),'\\','/');
        expect(paths(host.c_str(),dll.c_str(),loader.c_str(),game),"MM path slash style");
    }
    wchar_t actual[MAX_PATH];
    expect(image(nullptr,actual),"self process path");
    expect(ordinary(actual,wcsrchr(actual,L'\\')-actual),"ordinary test executable");
    expect(!location("C:\\unrelated\\left4dead2"),"standalone fixture not a valid loader");
    printf("PASS %d\n",checks);
}
