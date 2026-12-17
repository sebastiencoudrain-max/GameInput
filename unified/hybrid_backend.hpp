#pragma once
#include "backend.hpp"
#include "hybrid_config.hpp"
#include "correlation.hpp"
#include <chrono>
#include <algorithm>
#include <memory>
#include <iterator>
#include <vector>

namespace unified {
using namespace gameinput_backend;
constexpr std::uint32_t sdlOwnerBit=0x80000000u;
inline bool hybridXInput(std::uint32_t logicalId)noexcept{return (logicalId&sdlOwnerBit)==0;}
enum class Partition { conservative, active, rejected, revoked };
inline const char* partitionName(Partition p)noexcept{
    switch(p){
    case Partition::active:return "manual-active";
    case Partition::rejected:return "manual-rejected";
    case Partition::revoked:return "manual-revoked";
    default:return "conservative";
    }
}
struct HybridRoute {
    NativeKey source;
    ControllerValue logical;
    std::optional<Snapshot> snapshot;
};
struct HybridStatus {
    std::size_t primaryCount=0,secondaryCount=0,visible=0,adaptiveCount=0;
    bool primaryComplete=false,secondaryComplete=false,stopPending=false;
    Partition partition=Partition::conservative;
    std::uint64_t revision=0;
};
// Two native providers on the same owner thread. Without externally asserted
// ownership, only the primary inventory is published; secondary candidates are
// observed, never guessed to be distinct using names, VID/PID or slot numbers.
// Manual partition is bound to the initial complete native connection sets.
// ANY topology change/incomplete inventory revokes it for the process; stops
// must succeed before primary ownership is restored.
class HybridBackend final : public InputBackend {
    InputBackend& xinput_;
    InputBackend& sdl_;
    const HybridConfig config_;
    Correlator correlation_;
    struct Transfer {NativeKey primary,secondary;};
    std::vector<Transfer> transfers_;
    std::vector<HybridCandidate> observed_;
    std::vector<NativeKey> baseline_;
    std::vector<HybridRoute> routes_;
    HybridStatus status_;
    bool first_=true,complete_=false;
    std::uint32_t nextId_=0;
    std::uint64_t nextEpoch_=0,nextOrder_=0,lastTimestamp_=0;
    InputBackend& provider(Mode mode)noexcept{return mode==Mode::xinput?xinput_:sdl_;}
    Mode secondary()const noexcept{return config_.primary==Mode::xinput?Mode::sdl3:Mode::xinput;}
    static std::vector<NativeKey> keys(const std::vector<HybridCandidate>& candidates){
        std::vector<NativeKey> result;result.reserve(candidates.size());
        for(const auto& item:candidates)result.push_back(item.key);
        return result;
    }
    static bool sameKeys(const std::vector<NativeKey>& a,const std::vector<NativeKey>& b){
        return a.size()==b.size()&&std::all_of(a.begin(),a.end(),[&](const auto& k){
            return std::find(b.begin(),b.end(),k)!=b.end();});
    }
    bool present(Mode mode,std::uint32_t id)const{
        return std::any_of(observed_.begin(),observed_.end(),[&](const auto& c){
            return c.key.provider==mode&&c.key.connection.id==id;});
    }
    bool selected(const NativeKey& k)const noexcept{
        if(status_.partition!=Partition::active){
            const auto transfer=std::find_if(transfers_.begin(),transfers_.end(),[&](const auto& t){
                return t.primary==k||t.secondary==k;});
            if(transfer!=transfers_.end())return transfer->secondary==k;
            return k.provider==config_.primary;
        }
        return k.provider==config_.primary
            ?!hasId(config_.excludePrimary,k.connection.id)
            :hasId(config_.includeSecondary,k.connection.id);
    }
    const ControllerValue* candidate(NativeKey key)const noexcept{
        const auto found=std::find_if(observed_.begin(),observed_.end(),[&](const auto& c){return c.key==key;});
        return found==observed_.end()?nullptr:&found->value;
    }
    bool preferSecondary(const Evidence& e)const noexcept{
        if(config_.pairedOwner==PairedOwner::secondary)return true;
        if(config_.pairedOwner!=PairedOwner::capabilities)return false;
        const auto* p=candidate(e.primary);const auto* s=candidate(e.secondary);
        if(!p||!s)return false;
        // Never trade away an available motor channel to gain another.
        return (!p->mainRumble||s->mainRumble)&&(!p->triggerRumble||s->triggerRumble)&&
            ((!p->mainRumble&&s->mainRumble)||(!p->triggerRumble&&s->triggerRumble));
    }
    bool planTransfers(std::uint64_t now){
        std::vector<Transfer> next;
        if(!config_.manual&&config_.correlation==CorrelationMode::adaptive){
            for(const auto& e:correlation_.evidence())if(e.confirmed()&&candidate(e.primary)&&candidate(e.secondary)&&preferSecondary(e)){
                const bool existing=std::any_of(transfers_.begin(),transfers_.end(),[&](const auto& t){return t.primary==e.primary&&t.secondary==e.secondary;});
                // Switching a live pair is a deliberate disconnect/connect
                // with a fresh lease. Do not start a switch while controls
                // are active; revoke immediately if evidence is invalid.
                if(existing||(correlation_.quiet(e.primary,now)&&correlation_.quiet(e.secondary,now)))
                    next.push_back({e.primary,e.secondary});
            }
        }
        const bool changed=next.size()!=transfers_.size()||std::any_of(next.begin(),next.end(),[&](const auto& t){
            return std::none_of(transfers_.begin(),transfers_.end(),[&](const auto& prev){return prev.primary==t.primary&&prev.secondary==t.secondary;});});
        transfers_=std::move(next);status_.adaptiveCount=transfers_.size();return changed;
    }
    std::vector<HybridRoute>::iterator findRoute(Connection c){
        return std::find_if(routes_.begin(),routes_.end(),[&](const auto& r){return r.logical.connection==c;});
    }
    std::optional<Snapshot> commitSample(HybridRoute& route,const Snapshot& native){
        auto& last=route.snapshot;
        if(last&&equal(last->state,native.state))return std::nullopt;
        const auto logical=route.logical.connection;
        lastTimestamp_=std::max(lastTimestamp_,native.timestamp);
        last=Snapshot{logical.id,logical.epoch,last?last->sequence+1:1,++nextOrder_,
            lastTimestamp_,native.state};
        return last;
    }
public:
    HybridBackend(InputBackend& x,InputBackend& s,HybridConfig config)
        :xinput_(x),sdl_(s),config_(std::move(config)),correlation_(config_.primary){}
    const HybridStatus& status()const noexcept{return status_;}
    const auto& candidates()const noexcept{return observed_;}
    const auto& routes()const noexcept{return routes_;}
    const Correlator& correlation()const noexcept{return correlation_;}
    CorrelationMode correlationMode()const noexcept{return config_.correlation;}
    BackendBatch poll()override{
        const auto now=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
        return pollAt(now);
    }
    // Deterministic owner-clock injection for portable simulation.
    BackendBatch pollAt(std::uint64_t now){
        complete_=false;
        auto primary=provider(config_.primary).poll();
        auto other=provider(secondary()).poll();
        const auto oldKeys=keys(observed_);const auto previous=status_;
        observed_.clear();
        for(const auto& c:primary.controllers)observed_.push_back({{config_.primary,c.connection},c});
        for(const auto& c:other.controllers)observed_.push_back({{secondary(),c.connection},c});
        const auto nowKeys=keys(observed_);
        status_.primaryComplete=primary.complete;status_.secondaryComplete=other.complete;
        status_.primaryCount=primary.controllers.size();status_.secondaryCount=other.controllers.size();
        if(first_){
            first_=false;
            if(config_.manual){
                const bool valid=validHybrid(config_)&&primary.complete&&other.complete&&
                    std::all_of(config_.excludePrimary.begin(),config_.excludePrimary.end(),[&](auto id){return present(config_.primary,id);})&&
                    std::all_of(config_.includeSecondary.begin(),config_.includeSecondary.end(),[&](auto id){return present(secondary(),id);});
                status_.partition=valid?Partition::active:Partition::rejected;
                if(valid)baseline_=nowKeys;
            }
        }else if(status_.partition==Partition::active&&
            (!primary.complete||!other.complete||!sameKeys(baseline_,nowKeys))){
            status_.partition=Partition::revoked;
            status_.stopPending=true;
        }
        bool transferChanged=false;
        if(config_.correlation!=CorrelationMode::off){
            std::vector<SignalSample> samples;
            bool available=primary.complete&&other.complete;
            if(available)for(const auto& c:observed_){
                auto sample=provider(c.key.provider).latest(c.key.connection);
                if(!sample){available=false;break;}
                samples.push_back({c.key,sample->state});
            }
            correlation_.observe(samples,available,now);
            transferChanged=planTransfers(now);
            if(transferChanged)status_.stopPending=true;
        }
        // Both adapters track only outputs issued by us. Retry before
        // publishing the restored primary; never route a new start while
        // ownership is ambiguous or a stop failed.
        if(status_.stopPending)status_.stopPending=!stopOutputs();
        BackendBatch batch;
        batch.complete=primary.complete&&!status_.stopPending&&
            (status_.partition!=Partition::active||other.complete);
        if(batch.complete){
            for(auto it=routes_.begin();it!=routes_.end();){
                const auto found=std::find_if(observed_.begin(),observed_.end(),[&](const auto& c){
                    return c.key==it->source&&selected(c.key);});
                if(found==observed_.end()){
                    batch.departures.push_back(it->logical.connection);
                    it=routes_.erase(it);
                }else ++it;
            }
            for(const auto& c:observed_)if(selected(c.key)){
                auto route=std::find_if(routes_.begin(),routes_.end(),[&](const auto& r){return r.source==c.key;});
                if(route==routes_.end()){
                    if(nextId_==sdlOwnerBit-1u){batch.complete=false;break;}
                    auto value=c.value;
                    value.connection={++nextId_|(c.key.provider==Mode::sdl3?sdlOwnerBit:0u),++nextEpoch_};
                    routes_.push_back({c.key,std::move(value),std::nullopt});
                    route=std::prev(routes_.end());
                    batch.arrivals.push_back(route->logical.connection);
                }
                if(auto native=provider(c.key.provider).latest(c.key.connection))
                    if(auto changed=commitSample(*route,*native))batch.changes.push_back(*changed);
            }
        }
        for(const auto& r:routes_)batch.controllers.push_back(r.logical);
        status_.visible=routes_.size();
        if(!sameKeys(oldKeys,nowKeys)||status_.primaryComplete!=previous.primaryComplete||
            status_.secondaryComplete!=previous.secondaryComplete||status_.partition!=previous.partition||
            status_.visible!=previous.visible||status_.stopPending!=previous.stopPending||transferChanged||!status_.revision)
            ++status_.revision;
        complete_=batch.complete;return batch;
    }
    std::optional<Snapshot> latest(Connection c)override{
        auto r=findRoute(c);return r==routes_.end()?std::nullopt:r->snapshot;
    }
    // Only the already committed conservative XInput routes may publish
    // successful per-slot observations during an incomplete primary scan.
    // The supplied reader MUST prove a successful sample in this poll, not
    // simply expose a cached value. No route changes, no new output starts.
    template<class FreshReader>
    std::optional<Snapshot> partialLatest(Connection c,FreshReader&& fresh){
        if(complete_||config_.primary!=Mode::xinput||config_.manual||
            config_.correlation==CorrelationMode::adaptive||status_.stopPending||
            status_.partition!=Partition::conservative)return std::nullopt;
        auto route=findRoute(c);
        if(route==routes_.end()||route->source.provider!=Mode::xinput)return std::nullopt;
        const auto native=fresh(route->source.connection);
        if(!native||native->id!=route->source.connection.id||
            native->epoch!=route->source.connection.epoch)return std::nullopt;
        commitSample(*route,*native);
        return route->snapshot;
    }
    RumbleResult output(Connection c,Motors value,std::uint32_t duration)override{
        auto r=findRoute(c);
        if(r==routes_.end())return {};
        duration=boundedDuration(duration);if(!duration)value={};
        if(!complete_&&(value.low||value.high||value.left||value.right))
            return status_.stopPending?RumbleResult{Output::error,Output::skipped}:RumbleResult{};
        // No broadcast, no metadata correlation, one exact native lease.
        const auto result=provider(r->source.provider).output(r->source.connection,value,duration);
        if(result.main==Output::error||result.trigger==Output::error){
            // A failed command may still reach a motor. Reuse the global
            // stop barrier before admitting another start or changing routes.
            status_.stopPending=true;complete_=false;
        }
        return result;
    }
    bool stopOutputs()noexcept override{
        const auto x=xinput_.stopOutputs();const auto s=sdl_.stopOutputs();return x&&s;
    }
};
}
