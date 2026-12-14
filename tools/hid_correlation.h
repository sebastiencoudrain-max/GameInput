#pragma once
#include <vector>
#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <string>

namespace correlation {
struct Edge { uint64_t ms; bool pressed; };
using Trace=std::vector<Edge>;
constexpr size_t MaxEdges=128;
constexpr uint64_t WindowMs=100;
inline bool Append(Trace& t,uint64_t ms,bool pressed){
    if(t.size()>=MaxEdges)return false;
    t.push_back({ms,pressed});return true;
}
struct Match {
    unsigned pairs=0, presses=0, releases=0;
    unsigned coverage=0; // evidence coverage, not a probability
    bool qualifies=false;
};
// Match chronological edges once, with matching polarity. No idle-state evidence.
inline Match Compare(const Trace& a,const Trace& b){
    Match m;
    size_t i=0,j=0;
    while(i<a.size()&&j<b.size()){
        const auto x=a[i],y=b[j];
        const uint64_t distance=x.ms>y.ms?x.ms-y.ms:y.ms-x.ms;
        if(distance<=WindowMs&&x.pressed==y.pressed){
            ++m.pairs;if(x.pressed)++m.presses;else ++m.releases;
            ++i;++j;
        }else if(x.ms<=y.ms)++i;else ++j;
    }
    const size_t total=a.size()>b.size()?a.size():b.size();
    if(total)m.coverage=static_cast<unsigned>(100*m.pairs/total);
    m.qualifies=m.presses>=3&&m.releases>=3&&m.coverage>=80;
    return m;
}
struct Decision { int index=-1; unsigned candidates=0; Match evidence{}; };
inline Decision Select(const Trace& slot,const std::vector<Trace>& hid){
    Decision d;
    for(size_t i=0;i<hid.size();++i){
        auto m=Compare(slot,hid[i]);
        if(m.qualifies){++d.candidates;d.index=static_cast<int>(i);d.evidence=m;}
    }
    if(d.candidates!=1)d.index=-1;
    return d;
}
// A candidate must be unique in both directions. Never break ties by index.
struct PairResult { size_t slot=0,hid=0; Match evidence{}; bool unique=false; };
inline std::vector<PairResult> AllPairs(const std::vector<Trace>& slots,const std::vector<Trace>& hid){
    std::vector<PairResult> pairs;
    std::vector<unsigned> rows(slots.size()),cols(hid.size());
    for(size_t i=0;i<slots.size();++i)for(size_t j=0;j<hid.size();++j){
        auto m=Compare(slots[i],hid[j]);
        if(m.qualifies){pairs.push_back({i,j,m,false});++rows[i];++cols[j];}
    }
    for(auto& p:pairs)p.unique=rows[p.slot]==1&&cols[p.hid]==1;
    return pairs;
}
struct QuietGate {
    bool pending=false;
    uint64_t until=0;
    void Change(uint64_t now){pending=true;until=now+750;}
    bool Due(uint64_t now)const{return pending&&now>=until;}
    void Clear(){pending=false;}
};
// Pattern observed on Wine 11.0: four hex digits, ffffffff, eight hex digits.
// Only a warning: this is not a general Wine serial format contract.
inline bool ObservedSyntheticPattern(std::wstring s){
    if(s.size()!=20)return false;
    for(auto& c:s){
        if(c>=L'A'&&c<=L'F')c+=L'a'-L'A';
        if(!((c>=L'0'&&c<=L'9')||(c>=L'a'&&c<=L'f')))return false;
    }
    return s.compare(4,8,L"ffffffff")==0;
}
struct Model { uint16_t vid=0,pid=0; uint32_t revision=0; };
inline bool SameModel(Model a,Model b){return a.vid&&a.pid&&a.vid==b.vid&&a.pid==b.pid;}
inline bool SameRevision(Model a,Model b){return SameModel(a,b)&&a.revision&&a.revision==b.revision;}
}
