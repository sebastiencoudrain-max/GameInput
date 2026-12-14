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
    std::puts("Correlation: timing, polarity, missing baseline, ambiguity, idle, bounds and model hints passed.");
}
