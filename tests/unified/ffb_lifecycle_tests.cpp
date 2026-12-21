#include "../../unified/ffb_lifecycle.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"ffb lifecycle FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using namespace unified::ffb;
struct Fake {
    unsigned stops=0,runs=0,destroys=0;
    bool stopOk=true,runOk=true;
    std::uint32_t iterations=0;
    std::vector<Notice> notices;
    auto stop(){return [this](EffectKey){++stops;return stopOk;};}
    auto run(){return [this](EffectKey,std::uint32_t n){++runs;iterations=n;return runOk;};}
    auto destroy(){return [this](EffectKey){++destroys;};}
    auto report(){return [this](Notice n,EffectKey){notices.push_back(n);};}
};
int main(){
    const EffectKey a{1,0},b{1,1},other{2,0};
    Spec condition;condition.infinite=true;
    Spec finite;finite.lengthMs=100;finite.iterations=2;
    {
        Lifecycle effects;Fake io;
        auto pa=effects.add(a,condition),pb=effects.add(b,finite),po=effects.add(other,finite);
        CHECK(pa&&pb&&po&&!effects.add(a,finite));
        CHECK(effects.start(a,0,io.run(),io.report())&&io.iterations==0xffffffffu);
        CHECK(pa->state.load()==State::running);
        io.stopOk=false;
        CHECK(!effects.stop(a,State::paused,100,io.stop(),io.destroy(),io.report()));
        CHECK(pa->state.load()==State::running&&io.stops==1&&io.notices.back()==Notice::stopFailed);
        CHECK(!effects.canUpdate(b)&&(!effects.start(b,200,io.run(),io.report()))&&io.runs==1);
        CHECK(effects.start(other,200,io.run(),io.report())&&io.iterations==2); // unrelated generation
        CHECK(!effects.stop(a,State::stopped,200,io.stop(),io.destroy(),io.report())&&io.stops==1);
        effects.tick(100+Lifecycle::retryUs-1,io.stop(),io.destroy(),io.report());CHECK(io.stops==1);
        io.stopOk=true;
        effects.tick(100+Lifecycle::retryUs,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==2&&pa->state.load()==State::stopped&&io.notices.back()==Notice::stopRecovered);
        CHECK(effects.canUpdate(b)&&effects.start(b,100000,io.run(),io.report()));
        effects.tick(299999,io.stop(),io.destroy(),io.report());CHECK(pb->state.load()==State::running);
        effects.tick(300000,io.stop(),io.destroy(),io.report());CHECK(pb->state.load()==State::stopped);
        // Release still issues a stop after an estimated end.
        effects.release(b,300001,io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==1&&effects.size()==2);
    }
    {
        Lifecycle effects;Fake io;
        auto p=effects.add(a,condition),q=effects.add(b,condition);
        CHECK(effects.start(a,0,io.run(),io.report()));
        io.stopOk=false;
        effects.focus(true,1,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==1&&p->state.load()==State::running);
        CHECK(!effects.start(b,2,io.run(),io.report()));
        effects.focus(false,3,io.stop(),io.destroy(),io.report());
        CHECK(io.runs==1&&!effects.start(b,3,io.run(),io.report()));
        for(unsigned i=1;i<Lifecycle::maxAttempts+3;++i)
            effects.tick(1+i*Lifecycle::retryUs,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==Lifecycle::maxAttempts&&p->state.load()==State::running);
        CHECK(io.notices.back()==Notice::stopExhausted);
        CHECK(!effects.start(b,1000000,io.run(),io.report()));
        // Explicit new stop after exhaustion opens one bounded retry window.
        io.stopOk=true;
        CHECK(effects.stop(a,State::paused,1000000,io.stop(),io.destroy(),io.report()));
        CHECK(p->state.load()==State::paused&&q->state.load()==State::stopped);
        CHECK(effects.start(a,1000001,io.run(),io.report()));
        effects.focus(true,1000002,io.stop(),io.destroy(),io.report());CHECK(p->state.load()==State::stopped);
        effects.focus(false,1000003,io.stop(),io.destroy(),io.report());
        CHECK(io.runs==2&&p->state.load()==State::stopped); // no automatic replay
    }
    {
        Lifecycle effects;Fake io;
        auto p=effects.add(a,condition);
        CHECK(effects.start(a,0,io.run(),io.report()));
        io.stopOk=false;
        effects.release(a,1,io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==0&&effects.size()==1&&p->state.load()==State::running);
        CHECK(!effects.canUpdate(a)&&!effects.start(a,2,io.run(),io.report()));
        io.stopOk=true;
        effects.tick(1+Lifecycle::retryUs,io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==1&&effects.size()==0&&p->state.load()==State::stopped);
        // Old status is inert after SDL recycles an effect ID.
        auto fresh=effects.add(a,condition);
        CHECK(fresh!=p&&effects.start(a,100000,io.run(),io.report()));
        CHECK(p->state.load()==State::stopped&&fresh->state.load()==State::running);
        io.stopOk=false;
        CHECK(!effects.stop(a,State::stopped,100001,io.stop(),io.destroy(),io.report()));
        const unsigned calls=io.stops;
        effects.retire(a.epoch);
        CHECK(fresh->state.load()==State::stopped&&effects.size()==0);
        auto next=effects.add(other,condition);
        CHECK(effects.start(other,200000,io.run(),io.report()));
        effects.tick(200001,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==calls&&next->state.load()==State::running);
        CHECK(!effects.start(a,200002,io.run(),io.report()));
        effects.retireAll();CHECK(next->state.load()==State::stopped);
    }
    {
        // Timing is a snapshot of the last successful start. Gain-only
        // changes do not perturb it; duration updates disable the estimate
        // until an explicit new start.
        Lifecycle effects;Fake io;
        auto p=effects.add(a,finite);
        CHECK(effects.start(a,0,io.run(),io.report()));
        auto gainOnly=finite;gainOnly.level=42;
        CHECK(effects.configure(a,gainOnly));effects.tick(200000,io.stop(),io.destroy(),io.report());
        CHECK(p->state.load()==State::stopped);
        CHECK(effects.start(a,300000,io.run(),io.report()));
        auto longer=finite;longer.lengthMs=1000;
        CHECK(effects.configure(a,longer));effects.tick(3000000,io.stop(),io.destroy(),io.report());
        CHECK(p->state.load()==State::running);
        io.runOk=false;
        CHECK(!effects.start(a,3000001,io.run(),io.report())&&p->state.load()==State::running);
        CHECK(effects.stop(a,State::paused,3000002,io.stop(),io.destroy(),io.report())&&p->state.load()==State::paused);
    }
    {
        // Published state can be read concurrently without waiting for owner
        // dispatch. No other thread accesses the owner registry/transport.
        Lifecycle effects;Fake io;auto p=effects.add(a,condition);
        std::atomic<bool> ready{false};
        std::thread reader([&]{ready.store(true,std::memory_order_release);
            for(unsigned i=0;i<10000;++i){const auto s=p->state.load(std::memory_order_acquire);CHECK(s==State::running||s==State::stopped||s==State::paused);}
        });
        while(!ready.load(std::memory_order_acquire))std::this_thread::yield();
        for(unsigned i=0;i<256;++i){CHECK(effects.start(a,i*2u,io.run(),io.report()));CHECK(effects.stop(a,State::stopped,i*2u+1,io.stop(),io.destroy(),io.report()));}
        reader.join();CHECK(p->state.load()==State::stopped);
        for(std::size_t i=1;i<Lifecycle::capacity;++i)CHECK(effects.add({3,static_cast<int>(i)},condition));
        CHECK(!effects.canCreate()&&!effects.add({4,0},condition));
    }
    std::puts("ffb lifecycle PASS (confirmed stop, bounded retry, generation, release, focus, concurrent state)");
}
