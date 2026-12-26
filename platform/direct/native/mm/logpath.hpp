// SPDX-License-Identifier: Zlib
// Use a separate file per game. No move, truncate, or delete operation on old data.
namespace tr305 {
struct RunLog {
    wchar_t value[MAX_PATH]{};
    explicit RunLog(const wchar_t* prefix) noexcept {
        FILETIME b{},out{},kernel{},user{};
        if(!GetProcessTimes(GetCurrentProcess(),&b,&out,&kernel,&user))return;
        tr301::GameFile file(prefix);
        if(!file.name[0]||wcslen(file.name)>MAX_PATH-44)return;
        if(swprintf_s(value,L"%ls-%08lx%08lx-%lu.log",file.name,b.dwHighDateTime,b.dwLowDateTime,GetCurrentProcessId())<=0)
            value[0]=0;
    }
    operator const wchar_t*()const noexcept{return value;}
};
}
