// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#if defined(_WIN32)
#include <windows.h>
#include <cwchar>
#include <cstring>
// A DLL with the same basename outside the verified package cannot answer
// the capacity contract. The extension lives in the dedicated copy only.
static HMODULE TR251_Provider() {
    wchar_t path[1024];
    DWORD n=GetModuleFileNameW(nullptr,path,1024);
    if(!n || n>=1024) return nullptr;
    auto slash=wcsrchr(path,L'\\');
    if(!slash || _wcsicmp(slash+1,L"srcds.exe")) return nullptr;
    slash[1]=0;
    if(wcscat_s(path,L"left4dead2\\addons\\tr_slots251\\bin\\tr_slots251.dll")) return nullptr;
    HMODULE mod=GetModuleHandleW(path),owner=nullptr;
    if(!mod) return nullptr;
    auto fn=GetProcAddress(mod,"TR251_Query");
    if(!fn || !GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
             reinterpret_cast<LPCWSTR>(fn),&owner) || owner!=mod) return nullptr;
    return mod;
}
// Reuse only the two version-checked images from the native provider.
// Do not invoke CreateInterface or load a second image while resolving gamedata.
static inline HMODULE TR251_GameBinary(HMODULE provider,const char *name) {
    if(!provider || !name || (_stricmp(name,"server.dll") && _stricmp(name,"engine.dll"))) return nullptr;
    using Image=void* (__cdecl *)(const char *);
    Image selectImage=reinterpret_cast<Image>(GetProcAddress(provider,"TR251_GameImage"));
    HMODULE owner=nullptr;
    constexpr DWORD flags=GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    if(!selectImage || !GetModuleHandleExW(flags,reinterpret_cast<LPCWSTR>(selectImage),&owner) || owner!=provider)
        return nullptr;
    const char *key=_stricmp(name,"server.dll")?"engine.dll":"server.dll";
    HMODULE image=static_cast<HMODULE>(selectImage(key));
    auto factory=image?GetProcAddress(image,"CreateInterface"):nullptr;
    if(!factory || !GetModuleHandleExW(flags,reinterpret_cast<LPCWSTR>(factory),&owner) || owner!=image) return nullptr;
    return image;
}
#endif
