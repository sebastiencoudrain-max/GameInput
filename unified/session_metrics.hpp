#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <limits>
#include <string_view>
#include "selection.hpp"
namespace unified {
// Configurable diagnostics only; never consulted by routing or input logic.
constexpr std::uint32_t logCapMiB(std::wstring_view value) noexcept {return parseBoundedMs(value,16,1024,64);}
constexpr std::uint32_t heartbeatMs(std::wstring_view value) noexcept {return parseBoundedMs(value,1000,60000,5000);}
constexpr std::uint64_t elapsed(std::uint64_t begin,std::uint64_t end) noexcept {return end>=begin?end-begin:0;}
constexpr std::uint64_t saturatingAdd(std::uint64_t a,std::uint64_t b) noexcept {
    return b>UINT64_MAX-a?UINT64_MAX:a+b;
}
struct DurationMetrics {
    std::uint64_t count=0,totalUs=0,maxUs=0;
    void record(std::uint64_t us) noexcept {count=saturatingAdd(count,1);totalUs=saturatingAdd(totalUs,us);maxUs=std::max(maxUs,us);}
    std::uint64_t averageUs()const noexcept{return count?totalUs/count:0;}
};
enum class PollOutcome {complete,partial,failed};
// All fields below are owner-only except explicitly atomic game-thread counters.
struct SessionMetrics {
    DurationMetrics poll,gap;
    std::uint64_t complete=0,partial=0,failed=0,slowGap=0,clockRegression=0,lastStart=0;
    std::uint64_t connects=0,disconnects=0,outputDrained=0,outputExpired=0,outputRejected=0,outputErrors=0;
    std::atomic<std::uint64_t> outputQueued{0},outputCoalesced{0},outputDenied{0},dispatchBusy{0};
    void recordPoll(std::uint64_t begin,std::uint64_t end,PollOutcome outcome) noexcept {
        if(end<begin||(poll.count&&begin<lastStart))++clockRegression;
        if(poll.count&&begin>=lastStart){const auto interval=begin-lastStart;gap.record(interval);if(interval>=50000u)++slowGap;}
        lastStart=begin;poll.record(elapsed(begin,end));
        if(outcome==PollOutcome::complete)++complete;else if(outcome==PollOutcome::partial)++partial;else ++failed;
    }
};
template<class Emit> void reportSession(Emit emit,const SessionMetrics& m,bool final) noexcept {
    const auto u=[](std::uint64_t v){return static_cast<unsigned long long>(v);};
    emit("session_poll samples=%llu complete=%llu partial=%llu failed=%llu poll_avg_us=%llu poll_max_us=%llu interval_avg_us=%llu interval_max_us=%llu interval_ge_50ms=%llu clock_regressions=%llu final=%u",
        u(m.poll.count),u(m.complete),u(m.partial),u(m.failed),u(m.poll.averageUs()),u(m.poll.maxUs),u(m.gap.averageUs()),u(m.gap.maxUs),u(m.slowGap),u(m.clockRegression),static_cast<unsigned>(final));
    emit("session_topology connects=%llu disconnects=%llu dispatch_busy=%llu final=%u",u(m.connects),u(m.disconnects),u(m.dispatchBusy.load()),static_cast<unsigned>(final));
    emit("session_output queued=%llu coalesced=%llu denied=%llu drained=%llu expired=%llu rejected=%llu errors=%llu final=%u",
        u(m.outputQueued.load()),u(m.outputCoalesced.load()),u(m.outputDenied.load()),u(m.outputDrained),u(m.outputExpired),u(m.outputRejected),u(m.outputErrors),static_cast<unsigned>(final));
}
}
