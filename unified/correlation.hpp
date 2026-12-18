#pragma once
#include "hybrid_identity.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <optional>
#include <iterator>

namespace unified {
// Research evidence, never a hardware identity. Time is one common owner
// clock in microseconds (not independently sampled native device clocks).
inline constexpr std::uint64_t correlationWindow=120000;
inline constexpr std::uint64_t correlationDwell=150000;
inline constexpr std::size_t correlationLimit=512;
inline constexpr unsigned requiredMatches=4,requiredDistinct=3;
using Signature=std::uint32_t;
inline Signature signature(const gameinput_backend::State& s)noexcept{
    const auto axis=[](float v)->unsigned{return v>=0.60f?2u:v<=-0.60f?1u:0u;};
    const auto trigger=[](float v)->unsigned{return v>=0.60f?1u:0u;};
    return (s.buttons&0x3fffu)|(axis(s.leftThumbstickX)<<14)|(axis(s.leftThumbstickY)<<16)|
        (axis(s.rightThumbstickX)<<18)|(axis(s.rightThumbstickY)<<20)|
        (trigger(s.leftTrigger)<<22)|(trigger(s.rightTrigger)<<23);
}
inline bool neutral(const gameinput_backend::State& s)noexcept{
    const auto quiet=[](float v){return v>=-0.20f&&v<=0.20f;};
    return s.buttons==0&&quiet(s.leftTrigger)&&quiet(s.rightTrigger)&&quiet(s.leftThumbstickX)&&
        quiet(s.leftThumbstickY)&&quiet(s.rightThumbstickX)&&quiet(s.rightThumbstickY);
}
inline std::uint64_t distance(std::uint64_t a,std::uint64_t b)noexcept{return a>b?a-b:b-a;}
struct SignalSample {NativeKey key;gameinput_backend::State state;};
struct Evidence {
    NativeKey primary,secondary;
    unsigned matches=0,distinct=0;
    std::uint64_t first=0,last=0;
    std::array<Signature,requiredDistinct> signatures{};
    bool confirmed()const noexcept{return matches>=requiredMatches&&distinct>=requiredDistinct&&last-first>=300000;}
};
// Observation only (0.2.0 rc.1): why evidence was refused or revoked. These
// counters never feed a decision; Correlator logic is unchanged.
struct CorrelationRejections {
    std::uint64_t unmatchedEdges=0;   // distinctive change without any counterpart in the window
    std::uint64_t ambiguousEdges=0;   // several candidates, same-side duplicate or non-reciprocal match
    std::uint64_t competingPairs=0;   // credit refused: a key already paired with another key
    std::uint64_t revokedPairs=0;     // evidence entries actually erased by invalidation
    std::uint64_t expiredPairs=0;     // evidence without activity for 30 s
    std::uint64_t failClosedScans=0;  // incomplete scan, duplicate/invalid key, >32 samples, clock regression
    std::uint64_t overflowResets=0;   // more than correlationLimit pending edges/changes
};
inline bool operator==(const CorrelationRejections& a,const CorrelationRejections& b)noexcept{
    return a.unmatchedEdges==b.unmatchedEdges&&a.ambiguousEdges==b.ambiguousEdges&&a.competingPairs==b.competingPairs&&
        a.revokedPairs==b.revokedPairs&&a.expiredPairs==b.expiredPairs&&a.failClosedScans==b.failClosedScans&&
        a.overflowResets==b.overflowResets;
}
inline bool operator!=(const CorrelationRejections& a,const CorrelationRejections& b)noexcept{return !(a==b);}
struct TopologyHint {
    NativeKey primary,secondary;
    bool arrival=false;
    std::uint64_t delay=0;
};
class Correlator {
    struct Prior {NativeKey key;Signature signature=0;bool neutral=false;std::uint64_t quietSince=0;};
    struct Edge {NativeKey key;Signature sig;std::uint64_t at;bool processed=false;};
    struct Change {NativeKey key;bool arrival;std::uint64_t at;bool processed=false;};
    Mode primary_;
    std::vector<Prior> prior_;
    std::vector<Edge> edges_;
    std::vector<Evidence> pairs_;
    std::vector<NativeKey> topology_;
    std::vector<Change> changes_;
    std::vector<TopologyHint> hints_;
    bool valid_=false;
    std::uint64_t lastTime_=0,revision_=0;
    CorrelationRejections rejections_;
    bool sameTopology(const std::vector<SignalSample>& samples)const{
        return samples.size()==topology_.size()&&std::all_of(samples.begin(),samples.end(),[&](const auto& s){
            return std::find(topology_.begin(),topology_.end(),s.key)!=topology_.end();});
    }
    void resetSignals(){
        prior_.clear();edges_.clear();
        if(!pairs_.empty()){pairs_.clear();++revision_;}
    }
    void invalidate(NativeKey key){
        auto old=pairs_.size();
        pairs_.erase(std::remove_if(pairs_.begin(),pairs_.end(),[&](const auto& p){return p.primary==key||p.secondary==key;}),pairs_.end());
        if(old!=pairs_.size()){++revision_;rejections_.revokedPairs+=old-pairs_.size();}
    }
    void credit(const Edge& p,const Edge& s){
        auto found=std::find_if(pairs_.begin(),pairs_.end(),[&](const auto& pair){return pair.primary==p.key&&pair.secondary==s.key;});
        const bool competing=std::any_of(pairs_.begin(),pairs_.end(),[&](const auto& pair){
            return (pair.primary==p.key&&pair.secondary!=s.key)||(pair.secondary==s.key&&pair.primary!=p.key);
        });
        if(competing){++rejections_.competingPairs;invalidate(p.key);invalidate(s.key);return;}
        if(found==pairs_.end()){pairs_.push_back({p.key,s.key,0,0,p.at,p.at,{}});found=std::prev(pairs_.end());}
        auto& e=*found;
        const bool wasConfirmed=e.confirmed();
        const auto oldMatches=e.matches,oldDistinct=e.distinct;
        if(e.matches<requiredMatches)++e.matches;
        if(e.distinct<requiredDistinct&&std::find(e.signatures.begin(),e.signatures.begin()+e.distinct,p.sig)==e.signatures.begin()+e.distinct)
            e.signatures[e.distinct++]=p.sig;
        e.last=p.at;
        if(oldMatches!=e.matches||oldDistinct!=e.distinct||wasConfirmed!=e.confirmed())++revision_;
    }
    void settleEdges(std::uint64_t now){
        // Wait twice the matching window, so even the latest counterpart's
        // alternative matches have arrived. An event is credited only once.
        for(auto& e:edges_)if(!e.processed&&now-e.at>=2*correlationWindow){
            e.processed=true;
            const Edge* other=nullptr;unsigned same=0,opposite=0;
            for(const auto& item:edges_)if(item.sig==e.sig&&distance(item.at,e.at)<=correlationWindow){
                if(item.key.provider==e.key.provider)++same;
                else {++opposite;other=&item;}
            }
            unsigned reciprocal=0,otherSide=0;
            if(other&&opposite==1){
                for(const auto& item:edges_)if(item.sig==other->sig&&distance(item.at,other->at)<=correlationWindow){
                    if(item.key.provider==e.key.provider)++reciprocal;else ++otherSide;
                }
            }
            if(same!=1||opposite!=1||reciprocal!=1||otherSide!=1){
                ++(opposite==0?rejections_.unmatchedEdges:rejections_.ambiguousEdges);
                // Neutral/identical activity is not a match; ambiguity and
                // unmatched distinctive changes revoke prior evidence.
                invalidate(e.key);
                for(const auto& item:edges_)if(item.sig==e.sig&&distance(item.at,e.at)<=correlationWindow)invalidate(item.key);
                continue;
            }
            if(e.key.provider==primary_&&e.sig!=0)credit(e,*other);
        }
        edges_.erase(std::remove_if(edges_.begin(),edges_.end(),[&](const auto& e){return now-e.at>4*correlationWindow;}),edges_.end());
    }
    void settleTopology(std::uint64_t now){
        for(auto& c:changes_)if(!c.processed&&now-c.at>=2*correlationWindow){
            c.processed=true;
            if(c.key.provider!=primary_)continue;
            const Change* other=nullptr;unsigned same=0,opposite=0;
            for(const auto& t:changes_)if(c.arrival==t.arrival&&distance(c.at,t.at)<=correlationWindow){
                if(t.key.provider==c.key.provider)++same;else {++opposite;other=&t;}
            }
            unsigned reciprocal=0,otherSide=0;
            if(other&&opposite==1)for(const auto& t:changes_)if(t.arrival==other->arrival&&distance(t.at,other->at)<=correlationWindow){
                if(t.key.provider==c.key.provider)++reciprocal;else ++otherSide;
            }
            if(same==1&&opposite==1&&reciprocal==1&&otherSide==1){
                if(hints_.size()>=16)hints_.erase(hints_.begin());
                hints_.push_back({c.key,other->key,c.arrival,distance(c.at,other->at)});++revision_;
            }
        }
        changes_.erase(std::remove_if(changes_.begin(),changes_.end(),[&](const auto& c){return now-c.at>4*correlationWindow;}),changes_.end());
    }
public:
    explicit Correlator(Mode primary):primary_(primary){}
    const auto& evidence()const noexcept{return pairs_;}
    const auto& hints()const noexcept{return hints_;}
    const CorrelationRejections& rejections()const noexcept{return rejections_;}
    std::uint64_t revision()const noexcept{return revision_;}
    bool quiet(NativeKey k,std::uint64_t now)const noexcept{
        if(std::any_of(edges_.begin(),edges_.end(),[&](const auto& e){return e.key==k&&!e.processed;}))return false;
        const auto p=std::find_if(prior_.begin(),prior_.end(),[&](const auto& e){return e.key==k;});
        return p!=prior_.end()&&p->neutral&&now>=p->quietSince&&now-p->quietSince>=correlationDwell;
    }
    void observe(const std::vector<SignalSample>& samples,bool complete,std::uint64_t now){
        // Fail closed on incomplete scans, excessive input cardinality or
        // a clock regression. Do not retain cross-generation evidence.
        const bool unique=std::all_of(samples.begin(),samples.end(),[&](const auto& s){
            return exclusive(s.key.provider)&&s.key.connection.id&&s.key.connection.epoch&&
                std::count_if(samples.begin(),samples.end(),[&](const auto& o){return o.key==s.key;})==1;
        });
        if(!complete||!unique||samples.size()>32||(valid_&&now<lastTime_)){
            ++rejections_.failClosedScans;
            if(valid_||!topology_.empty()||!hints_.empty())++revision_;
            resetSignals();topology_.clear();changes_.clear();hints_.clear();valid_=false;lastTime_=now;return;
        }
        lastTime_=now;
        if(!valid_||!sameTopology(samples)){
            if(valid_){
                for(const auto& k:topology_)if(std::none_of(samples.begin(),samples.end(),[&](const auto& s){return s.key==k;}))
                    changes_.push_back({k,false,now,false});
                for(const auto& s:samples)if(std::find(topology_.begin(),topology_.end(),s.key)==topology_.end())
                    changes_.push_back({s.key,true,now,false});
            }
            resetSignals();topology_.clear();
            for(const auto& s:samples){
                topology_.push_back(s.key);
                prior_.push_back({s.key,signature(s.state),neutral(s.state),now});
            }
            valid_=true;++revision_;
        }
        for(const auto& s:samples){
            auto p=std::find_if(prior_.begin(),prior_.end(),[&](const auto& pr){return pr.key==s.key;});
            if(p==prior_.end())continue;
            const bool n=neutral(s.state);
            if(n!=p->neutral){p->neutral=n;p->quietSince=now;}
            const auto sig=signature(s.state);
            if(p->signature!=sig){
                p->signature=sig;
                // Releases participate as contradiction/ambiguity evidence
                // but an idle frame never builds confidence.
                edges_.push_back({s.key,sig,now,false});
            }
        }
        if(edges_.size()>correlationLimit||changes_.size()>correlationLimit){
            ++rejections_.overflowResets;
            resetSignals();topology_.clear();changes_.clear();hints_.clear();valid_=false;++revision_;return;
        }
        settleEdges(now);settleTopology(now);
        const auto old=pairs_.size();
        pairs_.erase(std::remove_if(pairs_.begin(),pairs_.end(),[&](const auto& e){return now-e.last>30000000u;}),pairs_.end());
        if(old!=pairs_.size()){++revision_;rejections_.expiredPairs+=old-pairs_.size();}

    }
};
}
