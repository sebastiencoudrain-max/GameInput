#include "../tools/hid_correlation.h"
#include <cassert>
#include <cstdio>
using namespace correlation;
Trace Sequence(uint64_t shift=0){
    Trace t;for(unsigned i=0;i<10;++i)assert(Append(t,1000+i*350+shift,i%2==0));return t;
}
int main(){
    const auto a=Sequence(),b=Sequence(35),c=Sequence(250);
    assert(!Compare({},{}).qualifies);
    assert(Compare(a,b).qualifies&&Compare(a,b).coverage==100);
    assert(!Compare(a,c).qualifies);
    auto partial=b;partial.erase(partial.begin());
    assert(Compare(a,partial).qualifies&&Compare(a,partial).coverage==90);
    auto shortTrace=b;shortTrace.resize(4);
    assert(!Compare(a,shortTrace).qualifies);
    auto inverse=b;for(auto& x:inverse)x.pressed=!x.pressed;
    assert(!Compare(a,inverse).qualifies);
    assert(Select(a,{b,c}).index==0);
    assert(Select(a,{b,b}).index==-1&&Select(a,{b,b}).candidates==2);
    assert(Select(a,{c}).index==-1);
    Trace bounded;for(size_t i=0;i<MaxEdges;++i)assert(Append(bounded,i,true));
    assert(!Append(bounded,MaxEdges,true)&&bounded.size()==MaxEdges);
    assert(SameModel({0x45e,0x28e},{0x45e,0x28e}));
    assert(!SameModel({0,0},{0,0}));
    assert(!SameModel({0x45e,0x28e},{0x45e,0xb13}));
    auto pairs=AllPairs({a,c,{},{}},{b,Sequence(250)});
    assert(pairs.size()==2&&pairs[0].unique&&pairs[1].unique);
    pairs=AllPairs({a,a},{b});
    assert(pairs.size()==2&&!pairs[0].unique&&!pairs[1].unique);
    pairs=AllPairs({a},{b,b});
    assert(pairs.size()==2&&!pairs[0].unique&&!pairs[1].unique);
    assert(AllPairs({{},{}},{{},{}}).empty());
    // Unrelated continuously held button produces no edges and cannot veto another slot.
    pairs=AllPairs({{},a},{b,{}});
    assert(pairs.size()==1&&pairs[0].slot==1&&pairs[0].unique);
    assert(SameRevision({0x45e,0x28e,0x114},{0x45e,0x28e,0x114}));
    assert(!SameRevision({0x45e,0x28e,0x114},{0x45e,0x28e,0x1130}));
    assert(!SameRevision({0x45e,0x28e,0},{0x45e,0x28e,0}));
    assert(ObservedSyntheticPattern(L"0001FFFFFFFF028E045E"));
    assert(!ObservedSyntheticPattern(L"ABC123"));
    assert(!ObservedSyntheticPattern(L"0001ffffffff028e045g"));
    QuietGate gate; assert(!gate.Due(10000));
    gate.Change(100);assert(!gate.Due(849));gate.Change(500);
    assert(!gate.Due(1249)&&gate.Due(1250));gate.Clear();assert(!gate.Due(2000));
    std::puts("All-slot mutual uniqueness, held idle source, revision and topology debounce passed.");
    std::puts("Correlation: timing, polarity, missing baseline, ambiguity, idle, bounds and model hints passed.");
}
