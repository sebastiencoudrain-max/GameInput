#pragma once
// GameInput unified 1.1: portable part of IGameInputDispatcher support.
//
// The unified runtime performs all GameInput work (polling, history and
// callback delivery) on its own serialized owner thread. A dispatcher
// created by a game therefore never has queued work: Dispatch() returns
// false at once and the wait handle is a manual-reset event that is never
// signaled. Callbacks are NOT moved to the thread that calls Dispatch().
//
// This header only holds evidence counters and the bounded report line, so
// that the behaviour actually requested by real games (CreateDispatcher,
// Dispatch, OpenWaitHandle) can be observed in logs and unit-tested on any
// platform. No I/O, no allocation, no lock: relaxed atomics only.
#include <atomic>
#include <cstdint>

namespace unified {
enum class DispatcherApi : unsigned {v0,v1};

struct DispatcherSnapshot {
    std::uint64_t createdV0=0,createdV1=0,createFailures=0,dispatchCalls=0,waitHandles=0,waitFailures=0;
    bool any() const noexcept {return createdV0||createdV1||createFailures;}
};
inline bool operator==(const DispatcherSnapshot& a,const DispatcherSnapshot& b) noexcept {
    return a.createdV0==b.createdV0&&a.createdV1==b.createdV1&&a.createFailures==b.createFailures&&
        a.dispatchCalls==b.dispatchCalls&&a.waitHandles==b.waitHandles&&a.waitFailures==b.waitFailures;
}
inline bool operator!=(const DispatcherSnapshot& a,const DispatcherSnapshot& b) noexcept {return !(a==b);}

class DispatcherStats {
    std::atomic<std::uint64_t> createdV0_{0},createdV1_{0},createFailures_{0},dispatchCalls_{0},waitHandles_{0},waitFailures_{0};
    DispatcherSnapshot reported_{}; // owner (heartbeat) thread only
    static void add(std::atomic<std::uint64_t>& value) noexcept {value.fetch_add(1,std::memory_order_relaxed);}
    static std::uint64_t get(const std::atomic<std::uint64_t>& value) noexcept {return value.load(std::memory_order_relaxed);}
public:
    // Any thread. Returns the 1-based creation ordinal for this API version,
    // used by the caller to bound its trace lines.
    std::uint64_t created(DispatcherApi api) noexcept {
        return (api==DispatcherApi::v1?createdV1_:createdV0_).fetch_add(1,std::memory_order_relaxed)+1;
    }
    void createFailed() noexcept {add(createFailures_);}
    void dispatched() noexcept {add(dispatchCalls_);}
    void waitHandle(bool ok) noexcept {add(ok?waitHandles_:waitFailures_);}
    DispatcherSnapshot snapshot() const noexcept {
        return {get(createdV0_),get(createdV1_),get(createFailures_),get(dispatchCalls_),get(waitHandles_),get(waitFailures_)};
    }
    // Owner only. One line when the counters changed since the last report,
    // and once at final. Nothing at all if no game ever asked for a dispatcher.
    // The snapshot is an aggregate, not an atomic cut across the counters.
    template<class Emit> void report(Emit emit,bool final) noexcept {
        const auto s=snapshot();
        if(!s.any()||(!final&&s==reported_))return;
        reported_=s;
        emit("dispatcher created_v0=%llu created_v1=%llu create_failures=%llu dispatch_calls=%llu wait_handles=%llu wait_failures=%llu queued_work=0 callbacks=owner_thread final=%u",
            static_cast<unsigned long long>(s.createdV0),static_cast<unsigned long long>(s.createdV1),
            static_cast<unsigned long long>(s.createFailures),static_cast<unsigned long long>(s.dispatchCalls),
            static_cast<unsigned long long>(s.waitHandles),static_cast<unsigned long long>(s.waitFailures),
            static_cast<unsigned>(final));
    }
};
}
