#include "../../unified/adjacent_history.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"adjacent history FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
int main(){
    using namespace gi_sdl;
    using namespace unified;
    using Reading=std::shared_ptr<const Snapshot>;
    Ledger ledger;History<Reading> history;
    std::map<std::uint64_t,Reading> latest;
    unsigned events=0;
    auto record=[&](unsigned id,State state,std::uint64_t now){
        auto sample=ledger.record(id,state,now);CHECK(sample);
        auto r=std::make_shared<const Snapshot>(*sample);
        latest[sample->epoch]=r;CHECK(history.append(*sample,r));++events;return r;
    };
    auto search=[&](const Snapshot* r,std::uint64_t epoch,bool next,bool fresh=true){
        return findAdjacent(history,latest,r,epoch,next,fresh,[](const Reading& value){return value.get();});
    };
    CHECK(ledger.connect(1)&&ledger.connect(2));
    State state{};auto a=record(1,state,1);auto b=record(2,state,2);
    const auto ae=a->epoch,be=b->epoch;
    CHECK(search(a.get(),ae,true).reason==AdjacentReason::retained_end);
    CHECK(search(a.get(),0,true).value&&*search(a.get(),0,true).value==b);
    CHECK(search(b.get(),0,false).value&&*search(b.get(),0,false).value==a);
    for(unsigned i=0;i<600;++i){state.buttons^=A;record(2,state,3+i);}
    CHECK(history.entries().size()==512&&latest.at(ae)==a&&!history.byOrder(a->order));
    CHECK(!history.byOrder(b->order));
    CHECK(!ledger.record(1,State{},1000)); // unchanged observation creates no event
    const auto count=events;const auto tail=history.entries().back().snapshot.order;
    CHECK(search(a.get(),ae,true).reason==AdjacentReason::quiet_current_end);
    CHECK(adjacentNoReading(search(a.get(),ae,true).reason));
    CHECK(search(a.get(),ae,false).reason==AdjacentReason::current_previous);
    CHECK(search(a.get(),0,true).reason==AdjacentReason::current_other_filter);
    CHECK(search(a.get(),be,true).reason==AdjacentReason::current_other_filter);
    CHECK(search(a.get(),ae,true,false).reason==AdjacentReason::current_unavailable);
    CHECK(!adjacentNoReading(search(a.get(),0,true).reason));
    CHECK(search(b.get(),be,true).reason==AdjacentReason::unknown_reference);
    Snapshot foreign=*a;CHECK(search(&foreign,ae,true).reason==AdjacentReason::unknown_reference);
    CHECK(events==count&&history.entries().back().snapshot.order==tail&&latest.at(ae)==a);
    State wake{};wake.buttons=X;auto a2=record(1,wake,1001);
    CHECK(a2->order>tail&&search(a.get(),ae,true).reason==AdjacentReason::unknown_reference);
    CHECK(search(a2.get(),ae,true).reason==AdjacentReason::retained_end);
    CHECK(search(a2.get(),0,false).value!=nullptr);
    // Retire the quiet current again; a replacement generation must not
    // validate a formerly current reference even if native ID is reused.
    for(unsigned i=0;i<600;++i){state.buttons^=A;record(2,state,1100+i);}
    CHECK(search(a2.get(),ae,true).reason==AdjacentReason::quiet_current_end);
    CHECK(ledger.disconnect(1));latest.erase(ae);
    CHECK(search(a2.get(),ae,true).reason==AdjacentReason::unknown_reference);
    CHECK(ledger.connect(1));auto replacement=record(1,wake,1800);
    CHECK(replacement->epoch!=ae&&search(a2.get(),replacement->epoch,true).reason==AdjacentReason::unknown_reference);
    CHECK(search(replacement.get(),replacement->epoch,true).reason==AdjacentReason::retained_end);
    {   // 1.5: kind filter skips other streams, in both directions.
        Ledger l2;History<Reading> h2;std::map<std::uint64_t,Reading> cur;
        CHECK(l2.connect(1)&&l2.connect(2));
        auto add=[&](unsigned id,std::uint32_t buttons,std::uint64_t now){
            State st{};st.buttons=buttons;auto sample=l2.record(id,st,now);CHECK(sample);
            auto r=std::make_shared<const Snapshot>(*sample);cur[sample->epoch]=r;CHECK(h2.append(*sample,r));return r;
        };
        auto p1=add(1,A,1);auto j1=add(2,A,2);auto j2=add(2,B,3);auto p2=add(1,B,4);
        const auto pe=p1->epoch;
        const auto gamepadOnly=[pe](const Reading& r){return r->epoch==pe;};
        const auto id=[](const Reading& value){return value.get();};
        auto f=findAdjacent(h2,cur,p1.get(),0,true,true,id,gamepadOnly);
        CHECK(f.value&&*f.value==p2&&f.reason==AdjacentReason::retained_found);
        f=findAdjacent(h2,cur,p2.get(),0,false,true,id,gamepadOnly);
        CHECK(f.value&&*f.value==p1);
        f=findAdjacent(h2,cur,p2.get(),0,true,true,id,gamepadOnly);
        CHECK(!f.value&&f.reason==AdjacentReason::retained_end);
        f=findAdjacent(h2,cur,p1.get(),0,true,true,id);                 // unfiltered: next is the joystick
        CHECK(f.value&&*f.value==j1);
        (void)j2;
    }
    std::puts("Adjacent history: quiet current, retained order, filters, previous, stale, foreign, generation and kind filter PASS");
}
