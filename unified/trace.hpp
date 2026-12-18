#pragma once
#include <windows.h>
#include "trace_core.hpp"
#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <string>

namespace gi_sdl {
// Win32 adapter only. Format, 64 MiB cap and markers live in the portable,
// tested unified::TraceCore. Keep diagnostics suitable for a long gameplay
// session, while bounding disk use per process.
class GameTrace {
    struct FileSink {
        HANDLE file=INVALID_HANDLE_VALUE;
        bool write(const char* data,std::size_t size,std::size_t* written) noexcept {
            DWORD count=0;
            const BOOL ok=WriteFile(file,data,static_cast<DWORD>(size),&count,nullptr);
            *written=count;return ok!=FALSE;
        }
        std::uint64_t now() noexcept {return GetTickCount64();}
        unsigned long thread() noexcept {return static_cast<unsigned long>(GetCurrentThreadId());}
    };
    FileSink sink_;
    unified::TraceCore<FileSink> core_;
public:
    explicit GameTrace(const std::wstring& directory,std::size_t limit=unified::TraceCore<FileSink>::productionLimit) :core_(sink_,limit) {
        const auto name=directory+L"gameinput-unified-"+std::to_wstring(GetCurrentProcessId())+
            L"-"+std::to_wstring(GetTickCount64())+L".log";
        sink_.file=CreateFileW(name.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    }
    GameTrace(const GameTrace&)=delete;GameTrace& operator=(const GameTrace&)=delete;
    bool valid()const noexcept{return sink_.file!=INVALID_HANDLE_VALUE;}
    ~GameTrace(){if(valid())CloseHandle(sink_.file);}
    void line(const char* fmt,...) noexcept {
        if(!valid())return;
        va_list args;va_start(args,fmt);core_.vline(fmt,args);va_end(args);
    }
    std::size_t bytes() noexcept {return core_.bytes();}
    std::uint64_t droppedLong() const noexcept {return core_.droppedLong();}
    std::uint64_t writeFailures() const noexcept {return core_.writeFailures();}
};
inline std::atomic<GameTrace*> gameTrace{nullptr};
template<class... A> void trace(const char* fmt,A... a) noexcept {
    if(auto* t=gameTrace.load())t->line(fmt,a...);
}
}
