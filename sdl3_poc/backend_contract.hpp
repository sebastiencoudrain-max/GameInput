#pragma once
#include "core.hpp"
#include <atomic>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace gi_sdl {
// Pure value boundary: no SDL handle, Windows/COM type or physical ID.
struct Connection {
    std::uint32_t id{};
    std::uint64_t epoch{};
};
inline bool operator==(Connection a,Connection b) noexcept {
    return a.id==b.id&&a.epoch==b.epoch;
}
struct Lease {
    std::uint64_t session{};
    Connection connection{};
};
struct ControllerValue {
    Connection connection;
    std::string name;
    std::uint16_t vendor{},product{},revision{};
    bool mainRumble{},triggerRumble{};
};
enum class Output { skipped,unsupported,ok,error };
struct RumbleResult { Output main=Output::skipped,trigger=Output::skipped; };
struct BackendBatch {
    bool complete=false;
    std::vector<Connection> arrivals,departures;
    std::vector<ControllerValue> controllers;
    std::vector<Snapshot> changes;
};
class InputBackend {
public:
    virtual ~InputBackend()=default;
    virtual BackendBatch poll()=0;
    virtual std::optional<Snapshot> latest(Connection)=0;
    virtual RumbleResult output(Connection,Motors,std::uint32_t durationMs)=0;
    // Stop only outputs previously issued by this backend.
    virtual bool stopOutputs() noexcept=0;
};
enum class Access { ok,wrongThread,closed,incomplete,stale,outputError };
struct PollReply { Access access=Access::closed;std::uint64_t session{};BackendBatch batch; };
struct ReadReply { Access access=Access::closed;std::optional<Snapshot> snapshot; };
struct OutputReply { Access access=Access::closed;RumbleResult result; };

// Non-owning, thread-confined session. The caller constructs and destroys
// the backend on its owning thread, and calls close() before destruction.
// Session itself never pumps SDL, loads a DLL or performs destructor I/O.
// Calls from other threads are rejected before accessing mutable state.
// Object lifetime must be externally synchronized; not a COM threading model.
class InputSession {
    InputBackend& backend_;
    const std::thread::id owner_=std::this_thread::get_id();
    inline static std::atomic<std::uint64_t> nextScope_{0};
    const std::uint64_t scope_=++nextScope_;
    bool closed_=false,complete_=false;
    bool ownsThread()const noexcept{return std::this_thread::get_id()==owner_;}
    Access access()const noexcept {
        if(!ownsThread())return Access::wrongThread;
        return closed_?Access::closed:Access::ok;
    }
    bool valid(Lease lease)const noexcept {
        return lease.session==scope_&&lease.connection.id&&lease.connection.epoch;
    }
public:
    explicit InputSession(InputBackend& backend):backend_(backend){}
    InputSession(const InputSession&)=delete;
    InputSession& operator=(const InputSession&)=delete;
    InputSession(InputSession&&)=delete;
    InputSession& operator=(InputSession&&)=delete;
    Lease lease(Connection c)const noexcept{return {scope_,c};}
    PollReply poll() {
        const auto a=access();
        if(a!=Access::ok)return {a,scope_,{}};
        complete_=false; // fail closed if the injected backend throws
        auto batch=backend_.poll();
        complete_=batch.complete;
        return {complete_?Access::ok:Access::incomplete,scope_,std::move(batch)};
    }
    ReadReply read(Lease l) {
        const auto a=access();
        if(a!=Access::ok)return {a,{}};
        if(!valid(l))return {Access::stale,{}};
        auto value=backend_.latest(l.connection);
        if(!value||value->id!=l.connection.id||value->epoch!=l.connection.epoch)
            return {Access::stale,{}};
        // Cached observed reading can still be returned when enumeration
        // is incomplete; status preserves that distinction.
        return {complete_?Access::ok:Access::incomplete,value};
    }
    OutputReply output(Lease l,Motors motorsValue,std::uint32_t ms) {
        const auto r=read(l);
        if(!r.snapshot)return {r.access,{}};
        ms=boundedDuration(ms);
        if(!ms)motorsValue={};
        const bool start=motorsValue.low||motorsValue.high||motorsValue.left||motorsValue.right;
        if(!complete_&&start)return {Access::incomplete,{}};
        auto outputResult=backend_.output(l.connection,motorsValue,ms);
        if(outputResult.main==Output::error||outputResult.trigger==Output::error)
            return {Access::outputError,outputResult};
        return {Access::ok,outputResult}; // per-pair accepted/skipped/unsupported remains explicit
    }
    Access close() noexcept {
        if(!ownsThread())return Access::wrongThread;
        if(closed_)return Access::closed;
        closed_=true;complete_=false;
        return backend_.stopOutputs()?Access::ok:Access::outputError;
    }
};
}
