// SPDX-License-Identifier: MIT
#pragma once
#include <bcrypt.h>
#pragma comment(lib,"bcrypt.lib")
namespace tr305 {
struct Pin { const wchar_t* relative; unsigned long bytes; const char* digest; };
#include "checks.inc"
inline bool regular(const wchar_t* file, bool allowMissing=false) {
    wchar_t v[MAX_PATH]{};
    if(!file || !*file || wcslen(file)>=MAX_PATH || file[1]!=L':' || file[2]!=L'\\')return false;
    wcscpy_s(v,file);
    for(wchar_t* t=v+3;;t++){
        if(!*t || *t==L'\\'){
            wchar_t end=*t;*t=0;
            DWORD a=GetFileAttributesW(v);
            *t=end;
            if(a==INVALID_FILE_ATTRIBUTES)
                return !end && allowMissing && GetLastError()==ERROR_FILE_NOT_FOUND;
            if(a&FILE_ATTRIBUTE_REPARSE_POINT)return false;
            if(!end)return !(a&FILE_ATTRIBUTE_DIRECTORY);
            if(!(a&FILE_ATTRIBUTE_DIRECTORY))return false;
        }
    }
}
inline bool verifyOne(BCRYPT_ALG_HANDLE alg,const Pin& p) {
    tr301::GameFile name(p.relative);
    if(!regular(name))return false;
    auto f=CreateFileW(name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                       FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE)return false;
    BY_HANDLE_FILE_INFORMATION file{};
    BCRYPT_HASH_HANDLE h=nullptr;
    DWORD used=0;
    bool ok=GetFileInformationByHandle(f,&file)&&!(file.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)
        &&file.nFileSizeHigh==0&&file.nFileSizeLow==p.bytes&&
        BCryptCreateHash(alg,&h,nullptr,0,nullptr,0,0)==0;
    unsigned char buf[16384],hash[32];
    while(ok){
        DWORD n=0;
        ok=ReadFile(f,buf,sizeof buf,&n,nullptr)!=0;
        if(!ok||!n)break;
        used+=n;ok=BCryptHashData(h,buf,n,0)==0;
    }
    ok=ok&&used==p.bytes&&BCryptFinishHash(h,hash,sizeof hash,0)==0;
    if(h)BCryptDestroyHash(h);
    CloseHandle(f);
    constexpr char hex[]="0123456789abcdef";
    if(ok)for(int i=0;i<32;i++)if(p.digest[i*2]!=hex[hash[i]>>4]||p.digest[i*2+1]!=hex[hash[i]&15])return false;
    return ok;
}
inline int verifyAll() {
    BCRYPT_ALG_HANDLE alg{};
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0))return -1;
    int fail=0,i=0;
    for(const Pin& p:pins){++i;if(!verifyOne(alg,p)){fail=i;break;}}
    BCryptCloseAlgorithmProvider(alg,0);
    return fail;
}
}
