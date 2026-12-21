// Owner-thread force-feedback lifecycle. SDL transport is injected by callers.
// Published logical state is the only field read off owner.
#pragma once
#include "force_feedback.hpp"
#include <atomic>
#include <map>
#include <memory>
#include <optional>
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
struct EffectStatus {std::atomic<State> state{State::stopped};};
enum class Notice {stopFailed, stopRecovered, stopExhausted, startDenied, runFailed, updateFailed, count};

class Lifecycle {
    struct Record {
        std::shared_ptr<EffectStatus> status;
        Spec configured;
        Spec played;
        std::uint64_t started=0,lastAttempt=0,gapStarted=0;
        State target=State::stopped;
        unsigned attempts=0;
        std::uint32_t remaining=0;
        bool pending=false,destroy=false,issued=false,estimateValid=false;
        bool dirty=false,sequence=false,gap=false,nextRepeat=false,resume=false;
        bool startAnchored=false,gapFresh=false,gapAnchored=false;
    };
    using Entries=std::map<EffectKey,Record>;
    Entries records_;
    bool suppressed_=false;
    std::optional<EffectKey> cursor_,outputCursor_;
    bool blocked(std::uint64_t epoch) const noexcept {
        for(const auto& item:records_)
            if(item.first.epoch==epoch&&item.second.pending)return true;
        return false;
    }
    static bool timingChanged(const Spec& a,const Spec& b) noexcept {
        return a.lengthMs!=b.lengthMs||a.iterations!=b.iterations||
            a.infinite!=b.infinite||a.repeatDelayUs!=b.repeatDelayUs;
    }
    static bool delayed(const Spec& s) noexcept {
        return !s.infinite&&s.iterations>1&&s.repeatDelayUs>0;
    }
    static bool elapsed(std::uint64_t now,std::uint64_t then,std::uint64_t duration) noexcept {
        return now>=then&&now-then>=duration;
    }
    static std::uint64_t retryDelay(unsigned attempts) noexcept {
        if(attempts<maxAttempts)return retryUs;
        if(attempts==maxAttempts)return slowRetryUs;
        if(attempts==maxAttempts+1)return 2*slowRetryUs;
        if(attempts==maxAttempts+2)return 4*slowRetryUs;
        return maxRetryUs;
    }
    static void cancelSequence(Record& r) noexcept {
        r.sequence=false;r.gap=false;r.nextRepeat=false;r.remaining=0;r.gapFresh=false;r.gapAnchored=false;
    }
    static void invalidateContinuation(Record& r,std::uint64_t now) noexcept {
        r.resume=false;
        if(!r.sequence&&!r.gap)return;
        cancelSequence(r);
        if(r.issued&&!r.pending){
            r.pending=true;r.attempts=0;r.lastAttempt=now;r.target=State::stopped;
        }else if(!r.issued&&!r.pending)r.status->state.store(State::stopped,std::memory_order_release);
    }
    template<class Stop,class Destroy,class Report>
    bool attempt(Entries::iterator it,std::uint64_t now,Stop& stop,Destroy& destroy,Report& report) {
        auto& r=it->second;
        const auto key=it->first;
        r.lastAttempt=now;
        if(r.attempts<maxAttempts+3)++r.attempts; // saturate; no repeated fast windows
        if(!stop(key)){
            if(r.attempts==1)report(Notice::stopFailed,key);
            if(r.attempts==maxAttempts)report(Notice::stopExhausted,key);
            // Any failed stop cancels autonomous continuation, including focus
            // restore and repeat. Recovery only releases the safety barrier.
            for(auto& item:records_)if(item.first.epoch==key.epoch)
                invalidateContinuation(item.second,now);
            return false;
        }
        if(r.attempts>1)report(Notice::stopRecovered,key);
        r.pending=false;r.issued=false;
        if(r.nextRepeat&&!r.destroy&&!suppressed_){
            r.nextRepeat=false;r.gap=true;r.gapFresh=true;r.gapAnchored=false;
            // Sequence remains logically running during an intentional gap.
            return true;
        }
        cancelSequence(r);
        r.status->state.store(r.target,std::memory_order_release);
        if(r.destroy){destroy(key);records_.erase(it);}
        return true;
    }
    template<class Stop,class Destroy,class Report>
    bool requestStop(Entries::iterator it,State wanted,std::uint64_t now,bool release,
        Stop& stop,Destroy& destroy,Report& report,bool repeat=false) {
        auto& r=it->second;
        r.target=wanted;r.destroy=r.destroy||release;
        if(!repeat)cancelSequence(r);
        else r.nextRepeat=true;
        // Pending caller stop/release only changes intent. Owner ticks retry
        // using the existing deadline, including after fast exhaustion.
        if(r.pending)return false;
        r.pending=true;r.attempts=0;
        return attempt(it,now,stop,destroy,report);
    }
    template<class Run,class Update,class Stop,class Destroy,class Report>
    bool issue(Entries::iterator it,std::uint64_t now,bool continuation,Run& run,Update& update,
               Stop& stop,Destroy& destroy,Report& report) {
        auto& r=it->second;const auto key=it->first;
        if(!allowsOutput(key.epoch)||r.destroy){report(Notice::startDenied,key);return false;}
        const bool updating=r.dirty;
        if(r.dirty){
            if(!update(key,r.configured)){
                report(Notice::updateFailed,key);
                r.resume=false;cancelSequence(r);
                // Failed native update at a start boundary is conservatively
                // stopped; do not assume there was no device-side transition.
                requestStop(it,State::stopped,now,false,stop,destroy,report);
                return false;
            }
            r.dirty=false;
        }
        const bool seq=continuation||delayed(r.configured);
        const auto count=seq?1u:(r.configured.infinite?0xffffffffu:r.configured.iterations);
        if(!run(key,count)){
            report(Notice::runFailed,key);
            if(continuation||updating){
                cancelSequence(r);
                requestStop(it,State::stopped,now,false,stop,destroy,report);
            }
            return false;
        }
        if(!continuation){
            r.played=r.configured;r.sequence=seq;
            r.remaining=seq?r.configured.iterations-1:0;
        }else --r.remaining;
        r.started=now;r.issued=true;r.estimateValid=true;r.gap=false;r.resume=false;r.startAnchored=!seq;
        r.status->state.store(State::running,std::memory_order_release);
        return true;
    }
public:
    static constexpr std::size_t capacity=128;
    static constexpr unsigned maxAttempts=8;
    static constexpr std::uint64_t retryUs=50000;
    static constexpr std::uint64_t slowRetryUs=1000000,maxRetryUs=5000000;
    static constexpr unsigned workBudget=8; // fair, bounded owner-tick transport attempts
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
        records_.emplace(key,std::move(record));return status;
    }
    bool allowsOutput(std::uint64_t epoch) const noexcept {return !suppressed_&&!blocked(epoch);}
    bool suppressed()const noexcept{return suppressed_;}
    bool canUpdate(EffectKey key) const noexcept {
        const auto it=records_.find(key);
        return it!=records_.end()&&!it->second.destroy&&(suppressed_||!blocked(key.epoch));
    }
    template<class Update,class Report>
    bool configure(EffectKey key,const Spec& spec,Update&& update,Report&& report) {
        const auto it=records_.find(key);
        if(!canUpdate(key)||it==records_.end())return false;
        auto& r=it->second;
        if(spec.kind!=r.configured.kind)return false;
        // Delayed sequences keep a stable duration/count/delay snapshot. Gain
        // and same-timing changes are applied at the next intended start.
        if(r.sequence&&timingChanged(r.configured,spec))return false;
        if(suppressed_||!r.issued||r.sequence||
           r.status->state.load(std::memory_order_relaxed)!=State::running){
            r.configured=spec;r.dirty=true;return true;
        }
        if(!update(key,spec)){report(Notice::updateFailed,key);return false;}
        if(timingChanged(r.configured,spec))r.estimateValid=false;
        r.configured=spec;r.dirty=false;return true;
    }
    template<class Run,class Update,class Stop,class Destroy,class Report>
    bool start(EffectKey key,std::uint64_t now,Run&& run,Update&& update,Stop&& stop,Destroy&& destroy,Report&& report) {
        const auto it=records_.find(key);if(it==records_.end())return false;
        auto& r=it->second;
        if(r.destroy||blocked(key.epoch)){report(Notice::startDenied,key);return false;}
        if(suppressed_){r.resume=true;return true;} // newest explicit request, no native output
        // Explicit new Running during a delayed sequence cancels it through a
        // confirmed stop; never overlap the two sequences or restart on failure.
        if(r.sequence&&r.issued&&!requestStop(it,State::stopped,now,false,stop,destroy,report))return false;
        cancelSequence(r);r.resume=false;
        return issue(it,now,false,run,update,stop,destroy,report);
    }
    template<class Stop,class Destroy,class Report>
    bool stop(EffectKey key,State wanted,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        const auto it=records_.find(key);
        if(it==records_.end()||it->second.destroy||wanted==State::running)return false;
        auto& r=it->second;r.resume=false;cancelSequence(r);
        if(!r.issued&&!r.pending){r.status->state.store(wanted,std::memory_order_release);return true;}
        return requestStop(it,wanted,now,false,stop,destroy,report);
    }
    template<class Stop,class Destroy,class Report>
    void release(EffectKey key,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        const auto it=records_.find(key);if(it==records_.end())return;
        auto& r=it->second;r.resume=false;cancelSequence(r);
        if(!r.issued&&!r.pending){destroy(key);r.status->state.store(State::stopped,std::memory_order_release);records_.erase(it);return;}
        requestStop(it,State::stopped,now,true,stop,destroy,report);
    }
    template<class Stop,class Destroy,class Report>
    void focus(bool suppressed,std::uint64_t now,Stop&& stop,Destroy&& destroy,Report&& report) {
        if(suppressed_==suppressed)return;
        suppressed_=suppressed;
        if(!suppressed){
            // Do not defer restoration until an uncertain stop later recovers.
            for(auto& item:records_)if(blocked(item.first.epoch))item.second.resume=false;
            return;
        }
        for(auto it=records_.begin();it!=records_.end();){
            auto current=it++;auto& r=current->second;
            // Only already-running conditions may be restored automatically;
            // finite effects require a fresh Running request while suppressed.
            r.resume=!r.destroy&&!r.pending&&!blocked(current->first.epoch)&&r.issued&&
                r.played.infinite&&r.status->state.load(std::memory_order_relaxed)==State::running;
            const auto target=r.pending?r.target:State::stopped;
            cancelSequence(r);
            if(r.issued||r.pending)requestStop(current,target,now,r.destroy,stop,destroy,report);
            else if(r.status->state.load(std::memory_order_relaxed)==State::running)
                r.status->state.store(State::stopped,std::memory_order_release);
        }
    }
    template<class Run,class Update,class Stop,class Destroy,class Report>
    void tick(std::uint64_t now,bool allowStarts,Run&& run,Update&& update,Stop&& stop,Destroy&& destroy,Report&& report) {
        // An incomplete inventory invalidates all autonomous continuations,
        // including an iteration currently playing. Queue stops before output.
        if(!allowStarts)for(auto& item:records_)invalidateContinuation(item.second,now);
        // Safety stops have priority over new/repeated runs. Round-robin
        // bounded work: persistent errors cannot starve later effect keys.
        if(!records_.empty()){
            auto it=cursor_?records_.upper_bound(*cursor_):records_.begin();
            std::size_t visits=records_.size();unsigned work=0;
            while(visits--&&work<workBudget&&!records_.empty()){
                if(it==records_.end())it=records_.begin();
                auto current=it++;cursor_=current->first;
                auto& r=current->second;
                if(r.pending){
                    if(now<r.lastAttempt)r.lastAttempt=now;
                    if(r.attempts==0||elapsed(now,r.lastAttempt,retryDelay(r.attempts))){++work;attempt(current,now,stop,destroy,report);}
                }else if(r.sequence&&r.issued&&(!r.startAnchored||now<r.started)){
                    // Sample AFTER the native run returned; never shorten the
                    // requested active duration because its call was slow.
                    r.started=now;r.startAnchored=true;
                }else if(r.sequence&&r.issued&&elapsed(now,r.started,static_cast<std::uint64_t>(r.played.lengthMs)*1000u)){
                    ++work;const bool more=r.remaining>0;
                    requestStop(current,State::stopped,now,false,stop,destroy,report,more);
                }else if(r.issued&&r.estimateValid&&!r.sequence&&finished(r.played,r.started,now)){
                    r.status->state.store(State::stopped,std::memory_order_release);
                }
            }
        }
        if(suppressed_)return;
        if(!allowStarts){
            for(auto& item:records_){
                auto& r=item.second;
                if(r.resume||r.gap){
                    r.resume=false;cancelSequence(r);
                    if(!r.issued&&!r.pending)r.status->state.store(State::stopped,std::memory_order_release);
                }
            }
            return;
        }
        unsigned output=0;
        auto it=outputCursor_?records_.upper_bound(*outputCursor_):records_.begin();
        std::size_t visits=records_.size();
        while(visits--&&output<workBudget&&!records_.empty()){
            if(it==records_.end())it=records_.begin();
            auto current=it++;outputCursor_=current->first;
            auto& r=current->second;
            if(r.resume||r.gap){
                // If current inventory is incomplete or a generation is
                // blocked, cancel rather than revive a stale deferred request.
                if(!allowStarts||blocked(current->first.epoch)||r.destroy){
                    r.resume=false;cancelSequence(r);
                    if(!r.issued&&!r.pending)r.status->state.store(State::stopped,std::memory_order_release);
                    continue;
                }
                if(r.resume){r.resume=false;++output;issue(current,now,false,run,update,stop,destroy,report);}
                else{
                    // Anchor the gap on a subsequent tick, after stop returned.
                    if(r.gapFresh){r.gapFresh=false;continue;}
                    if(!r.gapAnchored){r.gapStarted=now;r.gapAnchored=true;continue;}
                    if(now<r.gapStarted)r.gapStarted=now;
                    if(elapsed(now,r.gapStarted,r.played.repeatDelayUs)){
                        ++output;issue(current,now,true,run,update,stop,destroy,report);
                    }
                }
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
        records_.clear();cursor_.reset();outputCursor_.reset();
    }
};

} // namespace unified::ffb
