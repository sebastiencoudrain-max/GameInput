#pragma once
#include "rotating_log.h"
#include <vector>
#include <memory>
#include <chrono>
#include <sstream>

namespace game_logging {
// No global std::clog redirection, per-thread buffer map, or shared metadata.
// Each call constructs its own record; only sink delivery is serialized.
class Logger {
    const AixLog::Severity minimum_;
    const std::vector<AixLog::log_sink_ptr> sinks_;
    std::mutex mutex_;
public:
    Logger(AixLog::Severity minimum,std::vector<AixLog::log_sink_ptr> sinks)
        : minimum_(minimum),sinks_(std::move(sinks)) {}
    bool Accepts(AixLog::Severity severity) const noexcept {
        return !sinks_.empty()&&severity>=minimum_;
    }
    template<class Format>
    void Write(AixLog::Severity severity,const char* function,const char* file,
               size_t line,Format format) noexcept {
        if(!Accepts(severity))return;
        try{
            std::ostringstream stream;
            format(stream);
            const auto message=stream.str();
            AixLog::Metadata metadata;
            metadata.severity=severity;
            metadata.function=AixLog::Function(function,file,line);
            metadata.timestamp=AixLog::Timestamp(std::chrono::system_clock::now());
            std::lock_guard<std::mutex> lock(mutex_);
            for(const auto& sink:sinks_){
                try{if(sink->filter.match(metadata))sink->log(metadata,message);}
                catch(...){} // one failing sink must not block other sinks
            }
        }catch(...){} // never change the game API result
    }
};
}
