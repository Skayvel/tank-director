# SPDX-License-Identifier: Zlib
"""Build a typed copy of the public 005 service only for a declined Direct startup.
No addon library participates in the plain server's initialization or shutdown.
"""
from pathlib import Path
import re,hashlib
def make(sdk,folder):
    api=sdk/'public/eiface.h'
    if hashlib.sha256(api.read_bytes()).hexdigest()!='c3f5f6384c94e052734d5c23abc28b096358c682524bc4afa09b1a1cc77a4f17':
        raise ValueError('Changed public SDK')
    b=api.read_text('utf8').split('abstract_class IServerGameDLL')[1].split('\n};')[0]
    b=re.sub(r'//.*','',b)
    methods=re.findall(r'virtual\s+([^;]+);',b)
    assert len(methods)==43
    code=['''// Generated from the supplied L4D2 SDK. Only the stock server lifecycle.
#define IServerGameDLL L4D2PublicGameService
#include "eiface.h"
#undef IServerGameDLL
namespace {
class Plain final: public L4D2PublicGameService {
 public:
    L4D2PublicGameService* original=nullptr;
    void (*release)()=nullptr;
''']
    for m in methods:
        m=' '.join(m.split())
        typ,name,params,cv=re.fullmatch(r'(.+?)([A-Za-z_]\w*)\s*\((.*)\)\s*(const)?\s*=\s*0',m).groups()
        if name=='GetTitleName':continue # _XBOX only
        signature=[];call=[]
        if params.strip() not in ('void',''):
            for n,part in enumerate(params.split(',')):
                v=part.split('=')[0].strip()
                if v.endswith(('*','&'))or v in ('int','bool','float','size_t'):
                    key='p'+str(n);v+=' '+key
                else:key=re.search(r'\w+$',v).group()
                signature.append(v)
                call.append(key)
        body='return original->'+name+'('+','.join(call)+');'
        if name=='DLLShutdown':
            body='''auto* game=original;
        if(!game)return;
        original=nullptr;
        game->DLLShutdown();
        if(release){auto f=release;release=nullptr;f();}'''
        code.append('    '+typ.strip()+' '+name+'('+','.join(signature)+') '+(cv or '')+' override { '+body+' }\n')
    code.append('''};
}
extern "C" void* stockService305(void* server, void (*finish)()){
    static Plain service;
    if(!server||!finish||service.original)return nullptr;
    service.original=static_cast<L4D2PublicGameService*>(server);
    service.release=finish;
    return static_cast<L4D2PublicGameService*>(&service);
}
''')
    (folder/'stock305.cpp').write_text(''.join(code),encoding='utf8',newline='\n')
