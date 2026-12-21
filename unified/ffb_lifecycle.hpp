// Owner-thread force-feedback lifecycle. SDL transport is injected by callers,
// so stop failures, retries, focus and generation retirement are testable
// without haptic hardware. Only the published logical state is read off owner.
#pragma once
#include "force_feedback.hpp"
#include <atomic>
#include <map>
#include <memory>
#include <utility>
#include <cstddef>

namespace unified::ffb {

struct EffectKey {
    std::uint64_t epoch=0;
    int id=-1;
    bool operator<(const EffectKey& other) const noexcept {
        return epoch<other.epoch||(epoch==other.epoch&&id<other.id);
    }
};
struct EffectStatus {
    std::atomic<State> state{State::stopped};
};
enum class Notice {stopFailed, stopRecovered, stopExhausted, startDenied, runFailed};

class Lifecycle {
    struct Record {
        std::shared_ptr<EffectStatus> status;
        Spec configured;
        Spec played;
        std::uint64_t started=0,lastAttempt=0;
        State target=State::stopped;
        unsigned attempts=0;
        bool pending=false,destroy=false,issued=false,estimateValid=false;
    };
    using Entries=std::map<EffectKey,Record>;
    Entries records_;
    bool suppressed_=false;
    bool blocked(std::uint64_t epoch) const noexcept {
        for(const auto& item:records_)
            if(item.first.epoch==epoch&&item.second.pending)return true;
        return false;
    }
    template<class Stop,class Destroy,class Report>
    bool attempt(Entries::iterator it,std::uint64_t now,Stop& stop,Destroy& destroy,Report& report) {
        auto& r=it->second;
        const auto key=it->first;
        r.lastAttempt=now;
        ++r.attempts;
        if(!stop(key)){
            if(r.attempts==1)report(Notice::stopFailed,key);
            if(r.attempts==maxAttempts)report(Notice::stopExhausted,key);
            return false;
        }
        if(r.attempts>1)report(Notice::stopRecovered,key);
        r.pending=false;r.issued=false;
        r.status->state.store(r.target,std::memory_order_release);
        if(r.destroy){destroy(key);records_.erase(it);}
        return true;
    }
    template<class Stop,class Destroy,class Report>
    bool requestStop(Entries::iterator it,State wanted,std::uint64_t now,bool release,
        Stop& stop,Destroy& destroy,Report& report) {
        auto& r=it->second;
        r.target=wanted;r.destroy=r.destroy||release;
        // Never allow repeated caller requests to turn retries into a tight
        // loop. A new explicit stop after exhaustion opens one bounded window.
        if(r.pending&&r.attempts<maxAttempts)return false;
        if(r.pending&&now>=r.lastAttempt&&now-r.lastAttempt<retryUs)return false;
        r.pending=true;r.attempts=0;
        return attempt(it,now,stop,destroy,report);
    }
public:
    static constexpr std::size_t capacity=128;
    static constexpr unsigned maxAttempts=8; // initial attempt plus 7 retries
    static constexpr std::uint64_t retryUs=50000;
    Lifecycle()=default;
    Lifecycle(const Lifecycle&)=delete;
    Lifecycle& operator=(const Lifecycle&)=delete;
    ~Lifecycle(){retireAll();}
    bool canCreate() const noexcept {return records_.size()<capacity;}
    std::size_t size() const noexcept {return records_.size();}
    std::shared_ptr<EffectStatus> add(EffectKey key,const Spec& spec) {
        if(key.id<0||!canCreate()||records_.count(key))return {};
        Record record;record.status=std::make_shared<EffectStatus>();record.configured=spec;
        auto status=record.status;
        records_.emplace(key,std::move(record));
        return status;
    }
    bool allowsOutput(std::uint64_t epoch) const noexcept {return !suppressed_&&!blocked(epoch);}
    bool canUpdate(EffectKey key) const noexcept {
        const auto it=records_.find(key);
        return it!=records_.end()&&!it->second.destroy&&allowsOutput(key.epoch);
    }
    bool configure(EffectKey key,const Spec& spec) noexcept {
        const auto it=records_.find(key);
        if(it==records_.end()||it->second.destroy)return false;
        auto& r=it->second;
        if(r.issued&&(r.configured.lengthMs!=spec.lengthMs||r.configured.iterations!=spec.iterations||r.configured.infinite!=spec.infinite))
            r.estimateValid=false; // device timing after a live duration change is not known
        r.configured=spec;
        // A gain-only update leaves the duration snapshot unchanged.
        return true;
    }
    template<class Run,class Report>
    bool start(EffectKey key,std::uint64_t now,Run&& run,Report&& report) {
        const auto it=records_.find(key);
        if(it==records_.end())return false;
        auto& r=it->second;
        if(suppressed_||r.destroy||blocked(key.epoch)){
            report(Notice::startDenied,key);return false;
        }
        if(!run(key,r.configured.infinite?0xffffffffu:r.configured.iterations)){
            report(Notice::runFailed,key);return false;
        }
        r.played=r.configured;r.started=now;r.issued=true;r.estimateValid=true;
        r.status->state.store(State::running,std::memory_order_release);
        return true;
    }
    template<class Stop,class Destroy,class Report>
    bool stop(EffectKey key,State wanted,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        const auto it=records_.find(key);
        if(it==records_.end()||it->second.destroy||wanted==State::running)return false;
        if(!it->second.issued&&!it->second.pending){
            it->second.status->state.store(wanted,std::memory_order_release);return true;
        }
        return requestStop(it,wanted,now,false,stop,destroy,report);
    }
    template<class Stop,class Destroy,class Report>
    void release(EffectKey key,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        const auto it=records_.find(key);
        if(it==records_.end())return;
        auto& r=it->second;
        // An effect never started (or stopped successfully) needs no stop.
        if(!r.issued&&!r.pending){destroy(key);r.status->state.store(State::stopped,std::memory_order_release);records_.erase(it);return;}
        requestStop(it,State::stopped,now,true,stop,destroy,report);
    }
    template<class Stop,class Destroy,class Report>
    void focus(bool suppressed,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        if(suppressed_==suppressed)return;
        suppressed_=suppressed;
        if(!suppressed)return; // never replay effects on focus return
        for(auto it=records_.begin();it!=records_.end();){
            auto current=it++;
            auto& r=current->second;
            if(r.issued||r.pending)
                requestStop(current,State::stopped,now,r.destroy,stop,destroy,report);
        }
    }
    template<class Stop,class Destroy,class Report>
    void tick(std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        for(auto it=records_.begin();it!=records_.end();){
            auto current=it++;
            auto& r=current->second;
            if(r.pending){
                if(r.attempts<maxAttempts&&now>=r.lastAttempt&&now-r.lastAttempt>=retryUs)
                    attempt(current,now,stop,destroy,report);
            }else if(r.issued&&r.estimateValid&&finished(r.played,r.started,now)){
                // Natural completion is a timing estimate, not device status.
                // Keep issued=true so focus/release still explicitly stop it.
                r.status->state.store(State::stopped,std::memory_order_release);
            }
        }
    }
    void retire(std::uint64_t epoch) noexcept {
        for(auto it=records_.begin();it!=records_.end();){
            if(it->first.epoch!=epoch){++it;continue;}
            it->second.status->state.store(State::stopped,std::memory_order_release);
            it=records_.erase(it);
        }
    }
    void retireAll() noexcept {
        for(auto& item:records_)item.second.status->state.store(State::stopped,std::memory_order_release);
        records_.clear();
    }
};

} // namespace unified::ffb
