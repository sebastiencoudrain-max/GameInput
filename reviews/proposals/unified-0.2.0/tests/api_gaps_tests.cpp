// PROPOSITION 0.2.0 rc.1 — destination prévue : tests/unified/api_gaps_tests.cpp
#include "api_gaps.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"api gaps FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using namespace unified;
int main(){
    // Noms uniques, stables, forme [a-z0-9_] (utilisables comme clés de rapport).
    std::set<std::string> names;
    for(unsigned i=0;i<ApiGapCounters::size;++i){
        const std::string n=apiGapName(static_cast<ApiGap>(i));
        CHECK(n!="invalid"&&names.insert(n).second);
        for(char c:n)CHECK((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_');
    }
    CHECK(std::strcmp(apiGapName(ApiGap::count),"invalid")==0);
    ApiGapCounters c;
    std::vector<std::pair<std::string,std::uint64_t>> lines;
    auto emit=[&](const char* n,std::uint64_t v){lines.emplace_back(n,v);};
    CHECK(c.report(emit,false)==0&&c.report(emit,true)==0); // rien d'appelé : rien d'écrit
    c.hit(ApiGap::v0_create_dispatcher);c.hit(ApiGap::v0_create_dispatcher);c.hit(ApiGap::device_battery_state);
    c.hit(ApiGap::count); // hors bornes : ignoré
    CHECK(c.report(emit,false)==2);
    CHECK(lines[0].first=="v0_create_dispatcher"&&lines[0].second==2&&lines[1].first=="device_battery_state");
    lines.clear();
    CHECK(c.report(emit,false)==0);            // inchangé : silence
    c.hit(ApiGap::device_battery_state);
    CHECK(c.report(emit,false)==1&&lines[0].second==2);
    lines.clear();
    CHECK(c.report(emit,true)==2);             // final : tous les non nuls
    // Concurrence (TSan) : 8 threads, aucune perte d'incrément.
    ApiGapCounters shared;
    std::vector<std::thread> threads;
    for(unsigned t=0;t<8;++t)threads.emplace_back([&,t]{for(unsigned i=0;i<20000;++i)shared.hit(static_cast<ApiGap>((t+i)%ApiGapCounters::size));});
    std::thread reporter([&]{for(int i=0;i<50;++i)shared.snapshot();});
    for(auto& th:threads)th.join();
    reporter.join();
    std::uint64_t total=0;for(auto v:shared.snapshot())total+=v;
    CHECK(total==8u*20000u);
    std::puts("api gaps tests OK");
}
