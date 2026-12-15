#pragma once
#include "hid_correlation.h"
#include <utility>
#include <array>
namespace correlation {
using ButtonState=std::vector<uint16_t>;
using StateChange=std::pair<uint64_t,ButtonState>;
using StateChanges=std::vector<StateChange>;
struct Channel { uint16_t id=0; Trace edges; };
using Channels=std::vector<Channel>;
constexpr size_t MaxChannels=64;
// Input states must be sorted and unique. First observed state is a baseline,
// never a fabricated press. Overflow discards all channel evidence.
inline bool BuildChannels(const StateChanges& states,Channels& out){
    out.clear();
    if(states.size()>MaxEdges)return false;
    for(size_t i=0;i<states.size();++i){
        const auto& b=states[i].second;
        if(b.size()>MaxChannels||(!b.empty()&&!b.front())||
           !std::is_sorted(b.begin(),b.end())||std::adjacent_find(b.begin(),b.end())!=b.end()||
           (i&&states[i].first<states[i-1].first))return false;
    }
    for(size_t i=1;i<states.size();++i){
        const auto& a=states[i-1].second;const auto& b=states[i].second;
        if(a.size()>MaxChannels||b.size()>MaxChannels||states[i].first<states[i-1].first){out.clear();return false;}
        size_t j=0,k=0;
        while(j<a.size()||k<b.size()){
            if(j<a.size()&&k<b.size()&&a[j]==b[k]){++j;++k;continue;}
            const bool down=j==a.size()||(k<b.size()&&b[k]<a[j]);
            const uint16_t id=down?b[k++]:a[j++];
            auto it=std::find_if(out.begin(),out.end(),[&](const Channel& c){return c.id==id;});
            if(it==out.end()){
                if(out.size()>=MaxChannels){out.clear();return false;}
                out.push_back({id,{}});it=out.end()-1;
            }
            if(!Append(it->edges,states[i].first,down)){out.clear();return false;}
        }
    }
    return true;
}
inline ButtonState MaskState(uint16_t mask){
    ButtonState s;for(unsigned i=0;i<16;++i)if(mask&(1u<<i))s.push_back(static_cast<uint16_t>(1u<<i));return s;
}
struct ButtonPair { uint16_t x=0,h=0; Match evidence{}; bool unique=false; };
// Learn candidate correspondences without assuming HID usage numbers match
// XInput bits. Require uniqueness in both directions, including chords.
inline std::vector<ButtonPair> ButtonPairs(const Channels& x,const Channels& h){
    std::vector<ButtonPair> out;
    std::vector<unsigned> rows(x.size()),cols(h.size());
    for(size_t i=0;i<x.size();++i)for(size_t j=0;j<h.size();++j){
        auto m=Compare(x[i].edges,h[j].edges);
        if(m.qualifies){out.push_back({x[i].id,h[j].id,m,false});++rows[i];++cols[j];}
    }
    for(auto& p:out){
        auto i=std::find_if(x.begin(),x.end(),[&](const Channel& c){return c.id==p.x;})-x.begin();
        auto j=std::find_if(h.begin(),h.end(),[&](const Channel& c){return c.id==p.h;})-h.begin();
        p.unique=rows[i]==1&&cols[j]==1;
    }
    return out;
}
// These labels describe evidence, not a probability of physical identity.
// Strong and Confirmed are reserved for a future independent identity backend.
enum class Confidence { Indeterminate, Possible, Probable, Strong, Confirmed, Ambiguous, Invalid };
inline const char* ConfidenceName(Confidence c){
    switch(c){case Confidence::Possible:return "POSSIBLE (unobserved competitor)";
    case Confidence::Probable:return "PROBABLE (temporal only)";
    case Confidence::Strong:return "STRONG";case Confidence::Confirmed:return "CONFIRMED";
    case Confidence::Ambiguous:return "AMBIGUOUS";case Confidence::Invalid:return "INVALID";
    default:return "INDETERMINATE";}
}
inline const wchar_t* ConfidenceLabel(Confidence c){
    switch(c){case Confidence::Possible:return L"POSSIBLE (unobserved competitor)";
    case Confidence::Probable:return L"PROBABLE (temporal only)";
    case Confidence::Strong:return L"STRONG";case Confidence::Confirmed:return L"CONFIRMED";
    case Confidence::Ambiguous:return L"AMBIGUOUS";case Confidence::Invalid:return L"INVALID";
    default:return L"INDETERMINATE";}
}
struct DetailedPair {
    size_t slot=0,hid=0;
    Match aggregate{};
    std::vector<ButtonPair> buttons;
    bool unique=false;
    Confidence confidence=Confidence::Indeterminate;
    bool temporalUnique=false;
    unsigned UniqueButtons()const{
        unsigned n=0;for(const auto& b:buttons)if(b.unique)++n;return n;
    }
};
inline std::vector<DetailedPair> DetailedPairs(const std::vector<Trace>& xs,const std::vector<Trace>& hs,
                                               const std::vector<Channels>& xc,const std::vector<Channels>& hc){
    std::vector<DetailedPair> out;
    if(xs.size()!=xc.size()||hs.size()!=hc.size())return out;
    std::vector<unsigned> rows(xs.size()),cols(hs.size());
    for(size_t i=0;i<xs.size();++i)for(size_t j=0;j<hs.size();++j){
        auto m=Compare(xs[i],hs[j]);auto b=ButtonPairs(xc[i],hc[j]);
        // Ambiguous button-only evidence is retained as a competitor but
        // cannot by itself authorize a unique association.
        if(m.qualifies||!b.empty()){
            out.push_back({i,j,m,std::move(b),false});++rows[i];++cols[j];
        }
    }
    // An enumerated but silent HID collection cannot be ruled out by
    // temporal evidence. Preserve the candidate but downgrade confidence.
    unsigned silent=0;
    for(size_t j=0;j<hs.size();++j)if(hs[j].empty()&&hc[j].empty())++silent;
    for(auto& p:out){
        p.temporalUnique=rows[p.slot]==1&&cols[p.hid]==1&&(p.aggregate.qualifies||p.UniqueButtons()>0);
        p.confidence=!p.temporalUnique?Confidence::Ambiguous:silent?Confidence::Possible:Confidence::Probable;
        p.unique=p.confidence==Confidence::Probable;
    }
    return out;
}
inline void Invalidate(std::vector<DetailedPair>& pairs){
    for(auto& p:pairs){p.unique=false;p.temporalUnique=false;p.confidence=Confidence::Invalid;
        for(auto& b:p.buttons)b.unique=false;}
}
enum class Activity { Idle, Correlated, Ambiguous, HidOnly, Unmatched, Possible, Invalid };
inline Activity HidActivity(const std::vector<DetailedPair>& pairs,size_t hid,size_t edges,bool xActivity){
    bool candidate=false,possible=false,invalid=false;
    for(const auto& p:pairs)if(p.hid==hid){
        if(p.unique)return Activity::Correlated;
        if(p.confidence==Confidence::Invalid)invalid=true;
        else if(p.confidence==Confidence::Possible)possible=true;
        else candidate=true;
    }
    if(invalid)return Activity::Invalid;
    if(candidate)return Activity::Ambiguous;
    if(possible)return Activity::Possible;
    if(!edges)return Activity::Idle;
    return xActivity?Activity::Unmatched:Activity::HidOnly;
}
// Adaptive quiet interval for burst re-enumeration; never accepts a capture
// during settling. A second equal snapshot is required by the UI.
struct AdaptiveGate {
    bool pending=false;
    uint64_t until=0;
    unsigned burst=0;
    void Change(uint64_t now){
        if(!pending)burst=0;
        if(burst<10)++burst;
        pending=true;until=now+Delay();
    }
    uint64_t Delay()const{return (std::min)(uint64_t(3000),uint64_t(750)+uint64_t(burst?burst-1:0)*250);}
    bool Due(uint64_t now)const{return pending&&now>=until;}
    void ConfirmLater(uint64_t now){pending=true;until=now+500;}
    void Clear(){pending=false;burst=0;}
};
struct Observation {
    uint64_t epoch=0;
    size_t slot=0;
    std::wstring path,container;
    unsigned aggregate=0,buttons=0;
};
inline void Remember(std::vector<Observation>& h,Observation value){
    constexpr size_t limit=32;
    if(h.size()>=limit)h.erase(h.begin());
    h.push_back(std::move(value));
}
}
