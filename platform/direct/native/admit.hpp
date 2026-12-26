// SPDX-License-Identifier: Zlib
// Private API agreed between the three local plugins. It is not an engine patch.
#pragma once
#include "gamepath.hpp"
namespace tr305 {
inline bool approved(){
    tr301::GameFile file(LR"(bin\neko\plugins\TankRun255.dll)");
    HMODULE plugin=GetModuleHandleW(file);
    wchar_t loaded[MAX_PATH]{};
    if(!plugin||!GetModuleFileNameW(plugin,loaded,MAX_PATH)||_wcsicmp(file,loaded))return false;
    using Check=int (__cdecl*)();
    auto fn=reinterpret_cast<Check>(GetProcAddress(plugin,"TR305_LocalProfile"));
    return fn&&fn()==305;
}
}
