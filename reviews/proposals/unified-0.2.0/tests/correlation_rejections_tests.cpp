// PROPOSITION 0.2.0 rc.1 — destination prévue : tests/unified/correlation_rejections_tests.cpp
// Nécessite unified/correlation.hpp avec correlation.hpp.patch appliqué
// (voir run-tests.sh). Vérifie que chaque cause de refus est comptée, et que
// les compteurs n'influencent aucune décision : mêmes preuves qu'avant.
#include "../../unified/hybrid_backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace unified;
namespace {
unsigned checks=0;
void check(bool v,const char* why){++checks;if(!v){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
State button(std::uint32_t buttons){State s{};s.buttons=buttons;return s;}
NativeKey x1{Mode::xinput,{1,1}},x2{Mode::xinput,{2,2}},s1{Mode::sdl3,{12,1}},s2{Mode::sdl3,{11,2}};
// Même harnais que tests/unified/correlation_tests.cpp.
struct Trace {
    Correlator corr{Mode::xinput};
    std::vector<SignalSample> samples{{x1,{}},{x2,{}},{s1,{}},{s2,{}}};
    std::uint64_t t=1000;
    void tick(std::uint64_t step=0){t+=step;corr.observe(samples,true,t);}
    void set(NativeKey key,State s){for(auto& i:samples)if(i.key==key)i.state=s;}
    void paired(std::uint32_t b,std::uint64_t delay=33000){
        set(x1,button(b));tick(400000);
        set(s2,button(b));tick(delay);
        tick(250000);
    }
    const CorrelationRejections& r()const{return corr.rejections();}
};
}
int main(){
    {   // Repos : aucune preuve, aucun refus.
        Trace trace;trace.tick();trace.tick(10000000);
        check(trace.corr.evidence().empty()&&trace.r()==CorrelationRejections{},"idle counts nothing");
    }
    {   // Appariement nominal : preuve confirmée, aucun refus d'ambiguïté.
        Trace trace;trace.tick();
        for(auto b:{A,B,X,Y})trace.paired(b);
        check(trace.corr.evidence().size()==1&&trace.corr.evidence()[0].confirmed(),"pair confirmed as before");
        check(trace.r().ambiguousEdges==0&&trace.r().competingPairs==0&&trace.r().revokedPairs==0,"no rejection on clean pair");
        // Entrée sans contrepartie : révocation comptée comme non appariée.
        const auto before=trace.r();
        trace.set(x1,button(Up));trace.tick(400000);trace.tick(300000);
        check(trace.corr.evidence().empty(),"unmatched input revokes (unchanged)");
        check(trace.r().unmatchedEdges>before.unmatchedEdges,"unmatched edge counted");
        check(trace.r().revokedPairs==before.revokedPairs+1,"exactly one evidence revoked");
    }
    {   // Manettes identiques synchronisées : abstention, comptée comme ambiguë.
        Trace trace;trace.tick();
        for(unsigned i=0;i<20;++i){
            const auto b=i%2?A:B;
            for(auto& s:trace.samples)s.state=button(b);
            trace.tick(400000);trace.tick(300000);
        }
        check(trace.corr.evidence().empty(),"synchronized identical pads abstain (unchanged)");
        check(trace.r().ambiguousEdges>0,"ambiguity counted");
        check(trace.r().competingPairs==0,"no pair was ever credited");
    }
    {   // Échecs fermés : scan incomplet, régression d'horloge, clé dupliquée.
        Trace trace;trace.tick();
        trace.corr.observe(trace.samples,false,trace.t+1);
        check(trace.r().failClosedScans==1,"incomplete scan counted");
        trace.tick(1000);trace.corr.observe(trace.samples,true,1);
        check(trace.r().failClosedScans==2,"clock regression counted");
        auto dup=trace.samples;dup.push_back(dup[0]);
        trace.corr.observe(dup,true,trace.t+5000);
        check(trace.r().failClosedScans==3,"duplicate key counted");
    }
    {   // Expiration : preuve sans activité pendant 30 s.
        Trace trace;trace.tick();
        for(auto b:{A,B,X,Y})trace.paired(b);
        check(trace.corr.evidence().size()==1,"evidence before expiry");
        trace.set(x1,{});trace.set(s2,{});trace.tick(400000);trace.tick(300000);
        const auto expired=trace.r().expiredPairs;
        trace.tick(31000000);
        check(trace.corr.evidence().empty()&&(trace.r().expiredPairs==expired+1||trace.r().revokedPairs>0),"expiry or revocation counted");
    }
    {   // Les compteurs ne changent pas la révision : le rapport existant
        // (« correlation mode=… revision=… ») garde la même cadence.
        Trace a,b;a.tick();b.tick();
        for(auto k:{A,B,X,Y}){a.paired(k);b.paired(k);}
        check(a.corr.revision()==b.corr.revision()&&a.r()==b.r(),"deterministic counters");
    }
    std::cout<<checks<<" correlation rejection checks PASS\n";
}
