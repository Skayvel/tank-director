# SPDX-License-Identifier: Zlib
"""Generate a visibly marked local fork from one verified upstream snapshot."""
import hashlib,json
from pathlib import Path
base=Path(__file__).resolve().parent
def one(t,p,q):
    if t.count(p)!=1:raise ValueError('unexpected revision '+repr(p))
    return t.replace(p,q)
def prepare(mm):
    for f,h in json.loads((base/'upstream.json').read_bytes()).items():
        if hashlib.sha256((mm/f).read_bytes()).hexdigest()!=h:raise ValueError(f)
    original=(mm/'loader/gamedll.cpp').read_text('utf-8')
    t='// Altered by Tank Run TR263 F48 for the isolated Listen experiment. Upstream license below.\n'+original
    t=one(t,'class IServerGameDLL;','#include "local_launch.hpp"\nclass IServerGameDLL;')
    t=one(t,'else if (strncmp(name, "ServerGameDLL", 13) == 0)\n\t{',
          'else if (strncmp(name, "ServerGameDLL", 13) == 0)\n\t{\n'+(base/'factory.inc').read_text('utf-8'))
    t=one(t,'\t\t\tgamedll_iface = (IServerGameDLL *)ptr;', '''            if (direct305 && (!once263.bind(name, ptr) || !logLine263("bound", atoi(&name[13]))))
                return NULL;
            gamedll_iface = (IServerGameDLL *)ptr;''')
    t=one(t,'\t\tmm_backend = mm_DetermineBackend(engineFactory, gamedll_qvi, game_name);',
         '''        if (!once263.begin())
        {
            logLine263("refused-init", gamedll_version);
            return false;
        }
        if (!logLine263("begin", gamedll_version))
            return false;
        mm_backend = mm_DetermineBackend(engineFactory, gamedll_qvi, game_name);''')
    pre,t=t.split('class IServerGameDLL\n{')
    t=one(t,'\t\tmm_PatchDllInit(false);\n\n\t\treturn result;', '''        mm_PatchDllInit(false);
        logLine263(result ? "returned" : "failed", gamedll_version);
        return result;''')
    pre=one(pre,'mm_GetGameName(game_name, sizeof(game_name));',
        'mm_GetGameName(game_name, sizeof(game_name));\n    if (!strcmp(game_name, ".") || !*game_name) strcpy_s(game_name, "left4dead2");')
    t=one(t,'\t\t\tmm_PatchDllInit(true);','\t\t\tif (direct305) mm_PatchDllInit(true);')
    key='void *\nmm_GameDllRequest('
    t=one(t,key,"""extern "C" void* stockService305(void*,void(*)());
static void finishStock305(){
    void* lib=gamedll_lib;
    gamedll_lib=NULL;
    gamedll_iface=NULL;
    gamedll_qvi=NULL;
    if(lib)mm_UnloadLibrary(lib);
}
"""+key)
    key='gamedll_iface = (IServerGameDLL *)ptr;'
    t=one(t,key,"""if (!direct305 && !strcmp(name,"ServerGameDLL005")){
                ptr=stockService305(ptr,finishStock305);
                if(!ptr){finishStock305();return NULL;}
            }
            """+key)
    return original,pre+'class IServerGameDLL\n{'+t
