#pragma once
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace gi_sdl {
// Game-local sidecar config, not CWD or registry. No install-wide settings.
struct GameConfig {
    std::wstring directory;
    bool game=false,share=false,logging=false;
};
inline GameConfig loadGameConfig(const void* anchor) {
    GameConfig c;
    HMODULE dll=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(anchor),&dll))return c;
    std::wstring path(32768,L'\0');
    const auto n=GetModuleFileNameW(dll,path.data(),static_cast<DWORD>(path.size()));
    if(!n||n>=path.size())return c;
    path.resize(n);
    const auto slash=path.find_last_of(L"\\/");
    if(slash==std::wstring::npos)return c;
    c.directory=path.substr(0,slash+1);
    const auto ini=c.directory+L"gameinput-sdl3.ini";
    c.game=GetPrivateProfileIntW(L"GameInputSDL3",L"GameTest",0,ini.c_str())==1;
    c.share=GetPrivateProfileIntW(L"GameInputSDL3",L"ShareSDL",0,ini.c_str())==1;
    c.logging=c.game&&GetPrivateProfileIntW(L"GameInputSDL3",L"Logging",1,ini.c_str())==1;
    return c;
}
class GameTrace {
    HANDLE file_=INVALID_HANDLE_VALUE;
    std::mutex lock_;
    std::size_t bytes_=0;
public:
    explicit GameTrace(const std::wstring& directory) {
        const auto name=directory+L"gameinput-sdl3-"+std::to_wstring(GetCurrentProcessId())+L".log";
        file_=CreateFileW(name.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    }
    bool valid()const noexcept{return file_!=INVALID_HANDLE_VALUE;}
    ~GameTrace(){if(valid())CloseHandle(file_);}
    void line(const char* fmt,...) noexcept {
        if(!valid())return;
        char message[384]{};
        va_list args;va_start(args,fmt);const int n=std::vsnprintf(message,sizeof(message),fmt,args);va_end(args);
        if(n<0)return;
        char line[480]{};
        const int length=std::snprintf(line,sizeof(line),"%llu [tid=%lu] %s\r\n",
            static_cast<unsigned long long>(GetTickCount64()),static_cast<unsigned long>(GetCurrentThreadId()),message);
        if(length<=0||static_cast<std::size_t>(length)>=sizeof(line))return;
        std::lock_guard<std::mutex> guard(lock_);
        if(bytes_+static_cast<std::size_t>(length)>256u*1024u)return;
        DWORD written=0;
        if(WriteFile(file_,line,static_cast<DWORD>(length),&written,nullptr))bytes_+=written;
    }
};
inline std::atomic<GameTrace*> gameTrace{nullptr};
template<class... A> void trace(const char* fmt,A... a) noexcept {
    if(auto* t=gameTrace.load())t->line(fmt,a...);
}
}
