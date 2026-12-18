#pragma once
// Portable bounded diagnostic writer, shared by Win32 and the tests.
// The legacy rc5 line format is retained; no implicit log retention policy.
#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <mutex>

namespace unified {
// Sink : bool write(const char* data,std::size_t size,std::size_t* written) noexcept;
//        std::uint64_t now() noexcept; unsigned long thread() noexcept;
template<class Sink> class TraceCore {
public:
    static constexpr std::size_t productionLimit=64u*1024u*1024u;
    static constexpr std::size_t reserve=256u;
    static constexpr std::size_t messageCapacity=768u,lineCapacity=896u;
private:
    Sink& sink_;
    const std::size_t limit_;
    std::mutex lock_;
    std::size_t bytes_=0;
    bool capped_=false,failed_=false,writeStopped_=false;
    std::atomic<std::uint64_t> droppedLong_{0},writeFailures_{0};
    // Appelé sous lock_. Retourne false si le puits a échoué.
    bool emit(const char* data,std::size_t size) noexcept {
        std::size_t written=0;
        const bool ok=sink_.write(data,size,&written);
        // Synchronous writes can report a partial transfer. Account for all
        // reported bytes, even on failure. Stop after a partial record so
        // later records cannot be concatenated with a truncated line.
        bytes_+=std::min(written,size);
        if(ok&&written==size)return true;
        ++writeFailures_;
        if(written!=0)writeStopped_=true;
        return false;
    }
    int stamp(char* out,std::size_t capacity,const char* message) noexcept {
        return std::snprintf(out,capacity,"%llu [tid=%lu] %s\r\n",
            static_cast<unsigned long long>(sink_.now()),sink_.thread(),message);
    }
public:
    TraceCore(Sink& sink,std::size_t limit=productionLimit) noexcept
        :sink_(sink),limit_(limit>reserve*2?limit:reserve*2){}
    std::size_t bytes() noexcept {std::lock_guard<std::mutex> g(lock_);return bytes_;}
    bool capped() noexcept {std::lock_guard<std::mutex> g(lock_);return capped_;}
    std::uint64_t droppedLong() const noexcept {return droppedLong_.load();}
    std::uint64_t writeFailures() const noexcept {return writeFailures_.load();}

    void vline(const char* fmt,va_list args) noexcept {
        // Formatage hors verrou, comme en 0.1.0.
        char message[messageCapacity]{};
        const int n=std::vsnprintf(message,sizeof(message),fmt,args);
        if(n<0||static_cast<std::size_t>(n)>=sizeof(message)){++droppedLong_;return;}
        char line[lineCapacity]{};
        const int length=stamp(line,sizeof(line),message);
        if(length<=0||static_cast<std::size_t>(length)>=sizeof(line)){++droppedLong_;return;}
        std::lock_guard<std::mutex> guard(lock_);
        if(capped_||writeStopped_)return;
        if(bytes_+static_cast<std::size_t>(length)>limit_-reserve){
            char marker[reserve]{};
            char text[160]{};
            std::snprintf(text,sizeof(text),"trace_limit_reached bytes=%llu limit=%llu",
                static_cast<unsigned long long>(bytes_),static_cast<unsigned long long>(limit_));
            const int size=stamp(marker,sizeof(marker),text);
            if(size>0&&static_cast<std::size_t>(size)<sizeof(marker))emit(marker,static_cast<std::size_t>(size));
            capped_=true;
            return;
        }
        if(emit(line,static_cast<std::size_t>(length))||failed_||writeStopped_)return;
        // Premier échec : une seule tentative de marqueur, jamais de boucle.
        failed_=true;
        char marker[reserve]{};
        const int size=stamp(marker,sizeof(marker),"trace_write_failed");
        if(size>0&&static_cast<std::size_t>(size)<sizeof(marker))emit(marker,static_cast<std::size_t>(size));
    }
    void line(const char* fmt,...) noexcept {
        va_list args;va_start(args,fmt);vline(fmt,args);va_end(args);
    }
};
}
