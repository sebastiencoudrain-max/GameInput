#pragma once
#include <windows.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <string>

namespace gi_sdl {
class GameTrace {
    HANDLE file_=INVALID_HANDLE_VALUE;
    std::mutex lock_;
    std::size_t bytes_=0;
    bool capped_=false;
    // Keep diagnostics suitable for a long gameplay session, while bounding
    // disk use per process. Reserve room for an explicit terminal marker.
    static constexpr std::size_t limit_=64u*1024u*1024u;
    static constexpr std::size_t reserve_=256u;
public:
    explicit GameTrace(const std::wstring& directory) {
        const auto name=directory+L"gameinput-unified-"+std::to_wstring(GetCurrentProcessId())+
            L"-"+std::to_wstring(GetTickCount64())+L".log";
        file_=CreateFileW(name.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    }
    bool valid()const noexcept{return file_!=INVALID_HANDLE_VALUE;}
    ~GameTrace(){if(valid())CloseHandle(file_);}
    void line(const char* fmt,...) noexcept {
        if(!valid())return;
        char message[768]{};
        va_list args;va_start(args,fmt);const int n=std::vsnprintf(message,sizeof(message),fmt,args);va_end(args);
        if(n<0||static_cast<std::size_t>(n)>=sizeof(message))return;
        char line[896]{};
        const int length=std::snprintf(line,sizeof(line),"%llu [tid=%lu] %s\r\n",
            static_cast<unsigned long long>(GetTickCount64()),static_cast<unsigned long>(GetCurrentThreadId()),message);
        if(length<=0||static_cast<std::size_t>(length)>=sizeof(line))return;
        std::lock_guard<std::mutex> guard(lock_);
        if(capped_)return;
        if(bytes_+static_cast<std::size_t>(length)>limit_-reserve_){
            char marker[reserve_]{};
            const int size=std::snprintf(marker,sizeof(marker),"%llu [tid=%lu] trace_limit_reached bytes=%llu limit=%llu\r\n",
                static_cast<unsigned long long>(GetTickCount64()),static_cast<unsigned long>(GetCurrentThreadId()),
                static_cast<unsigned long long>(bytes_),static_cast<unsigned long long>(limit_));
            DWORD written=0;
            if(size>0&&static_cast<std::size_t>(size)<sizeof(marker))
                WriteFile(file_,marker,static_cast<DWORD>(size),&written,nullptr);
            capped_=true;
            return;
        }
        DWORD written=0;
        if(WriteFile(file_,line,static_cast<DWORD>(length),&written,nullptr))bytes_+=written;
    }
};
inline std::atomic<GameTrace*> gameTrace{nullptr};
template<class... A> void trace(const char* fmt,A... a) noexcept {
    if(auto* t=gameTrace.load())t->line(fmt,a...);
}
}

