#include "../../unified/ffb_lifecycle.hpp"
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>

#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"ffb lifecycle FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using namespace unified::ffb;
struct Fake {
    unsigned stops=0,runs=0,destroys=0,updates=0;
    bool stopOk=true,runOk=true,updateOk=true;
    std::vector<EffectKey> stopKeys;
    Spec updated;
    std::uint32_t iterations=0;
    std::vector<Notice> notices;
    auto stop(){return [this](EffectKey key){++stops;stopKeys.push_back(key);return stopOk;};}
    auto run(){return [this](EffectKey,std::uint32_t n){++runs;iterations=n;return runOk;};}
    auto update(){return [this](EffectKey,const Spec& spec){++updates;updated=spec;return updateOk;};}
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
        CHECK(effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report())&&io.iterations==0xffffffffu);
        CHECK(pa->state.load()==State::running);
        io.stopOk=false;
        CHECK(!effects.stop(a,State::paused,100,io.stop(),io.destroy(),io.report()));
        CHECK(pa->state.load()==State::running&&io.stops==1&&io.notices.back()==Notice::stopFailed);
        CHECK(!effects.canUpdate(b)&&(!effects.start(b,200,io.run(),io.update(),io.stop(),io.destroy(),io.report()))&&io.runs==1);
        CHECK(effects.start(other,200,io.run(),io.update(),io.stop(),io.destroy(),io.report())&&io.iterations==2); // unrelated generation
        CHECK(!effects.stop(a,State::stopped,200,io.stop(),io.destroy(),io.report())&&io.stops==1);
        effects.tick(100+Lifecycle::retryUs-1,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==1);
        io.stopOk=true;
        effects.tick(100+Lifecycle::retryUs,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==2&&pa->state.load()==State::stopped&&io.notices.back()==Notice::stopRecovered);
        CHECK(effects.canUpdate(b)&&effects.start(b,100000,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.tick(299999,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(pb->state.load()==State::running);
        effects.tick(300000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(pb->state.load()==State::stopped);
        // Release still issues a stop after an estimated end.
        effects.release(b,300001,io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==1&&effects.size()==2);
    }
    {
        Lifecycle effects;Fake io;
        auto p=effects.add(a,condition),q=effects.add(b,condition);
        CHECK(effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.stopOk=false;
        effects.focus(true,1,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==1&&p->state.load()==State::running);
        CHECK(!effects.start(b,2,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.focus(false,3,io.stop(),io.destroy(),io.report());
        CHECK(io.runs==1&&!effects.start(b,3,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        for(unsigned i=1;i<Lifecycle::maxAttempts+3;++i)
            effects.tick(1+i*Lifecycle::retryUs,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==Lifecycle::maxAttempts&&p->state.load()==State::running);
        CHECK(io.notices.back()==Notice::stopExhausted);
        CHECK(!effects.start(b,1000000,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        // A caller may change desired target but cannot reopen a fast window.
        io.stopOk=true;
        CHECK(!effects.stop(a,State::paused,1000000,io.stop(),io.destroy(),io.report()));
        CHECK(io.stops==Lifecycle::maxAttempts);
        effects.tick(350001+Lifecycle::slowRetryUs-1,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==Lifecycle::maxAttempts);
        effects.tick(350001+Lifecycle::slowRetryUs,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(p->state.load()==State::paused&&q->state.load()==State::stopped);
        CHECK(io.runs==1); // no stale replay after a failed stop
        CHECK(effects.start(a,1400001,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.focus(true,1400002,io.stop(),io.destroy(),io.report());CHECK(p->state.load()==State::stopped);
        effects.focus(false,1400003,io.stop(),io.destroy(),io.report());
        effects.tick(1400004,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.runs==3&&p->state.load()==State::running); // confirmed condition restoration

    }
    {
        Lifecycle effects;Fake io;
        auto p=effects.add(a,condition);
        CHECK(effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.stopOk=false;
        effects.release(a,1,io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==0&&effects.size()==1&&p->state.load()==State::running);
        CHECK(!effects.canUpdate(a)&&!effects.start(a,2,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.stopOk=true;
        effects.tick(1+Lifecycle::retryUs,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.destroys==1&&effects.size()==0&&p->state.load()==State::stopped);
        // Old status is inert after SDL recycles an effect ID.
        auto fresh=effects.add(a,condition);
        CHECK(fresh!=p&&effects.start(a,100000,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        CHECK(p->state.load()==State::stopped&&fresh->state.load()==State::running);
        io.stopOk=false;
        CHECK(!effects.stop(a,State::stopped,100001,io.stop(),io.destroy(),io.report()));
        const unsigned calls=io.stops;
        effects.retire(a.epoch);
        CHECK(fresh->state.load()==State::stopped&&effects.size()==0);
        auto next=effects.add(other,condition);
        CHECK(effects.start(other,200000,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.tick(200001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==calls&&next->state.load()==State::running);
        CHECK(!effects.start(a,200002,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.retireAll();CHECK(next->state.load()==State::stopped);
    }
    {
        // Timing is a snapshot of the last successful start. Gain-only
        // changes do not perturb it; duration updates disable the estimate
        // until an explicit new start.
        Lifecycle effects;Fake io;
        auto p=effects.add(a,finite);
        CHECK(effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        auto gainOnly=finite;gainOnly.level=42;
        CHECK(effects.configure(a,gainOnly,io.update(),io.report()));effects.tick(200000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(p->state.load()==State::stopped);
        CHECK(effects.start(a,300000,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        auto longer=finite;longer.lengthMs=1000;
        CHECK(effects.configure(a,longer,io.update(),io.report()));effects.tick(3000000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(p->state.load()==State::running);
        io.runOk=false;
        CHECK(!effects.start(a,3000001,io.run(),io.update(),io.stop(),io.destroy(),io.report())&&p->state.load()==State::running);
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
        for(unsigned i=0;i<256;++i){CHECK(effects.start(a,i*2u,io.run(),io.update(),io.stop(),io.destroy(),io.report()));CHECK(effects.stop(a,State::stopped,i*2u+1,io.stop(),io.destroy(),io.report()));}
        reader.join();CHECK(p->state.load()==State::stopped);
        for(std::size_t i=1;i<Lifecycle::capacity;++i)CHECK(effects.add({3,static_cast<int>(i)},condition));
        CHECK(!effects.canCreate()&&!effects.add({4,0},condition));
    }
    for(bool released:{true,false}){
        Lifecycle effects;Fake io;auto p=effects.add(a,condition),q=effects.add(b,condition);
        CHECK(p&&q&&effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.stopOk=false;
        if(released)effects.release(a,1,io.stop(),io.destroy(),io.report());
        else CHECK(!effects.stop(a,State::stopped,1,io.stop(),io.destroy(),io.report()));
        for(unsigned i=1;i<Lifecycle::maxAttempts;++i)effects.tick(1+i*Lifecycle::retryUs,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==8&&!effects.allowsOutput(a.epoch));
        for(unsigned i=0;i<100;++i){
            CHECK(!effects.stop(a,State::stopped,400000+i,io.stop(),io.destroy(),io.report()));
            effects.tick(400000+i,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        }
        CHECK(io.stops==8);
        effects.tick(1350001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==9);
        effects.tick(3350000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==9);
        effects.tick(3350001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==10);
        effects.tick(7350001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==11);
        effects.tick(12350000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.stops==11);
        io.stopOk=true;
        effects.tick(12350001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==12&&effects.allowsOutput(a.epoch)&&p->state.load()==State::stopped);
        CHECK(io.destroys==(released?1u:0u)&&effects.size()==(released?1u:2u));
        CHECK(effects.start(b,12350002,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
    }
    {
        Lifecycle effects;Fake io;
        for(int i=0;i<20;++i){
            CHECK(effects.add({4,i},condition));
            CHECK(effects.start({4,i},0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        }
        io.stopOk=false;effects.focus(true,1,io.stop(),io.destroy(),io.report());
        CHECK(io.stops==20);
        for(unsigned i=1;i<=3;++i){
            auto previous=io.stops;
            effects.tick(50001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
            CHECK(io.stops-previous<=Lifecycle::workBudget);
        }
        CHECK(io.stops==40);
        for(int i=0;i<20;++i){bool found=false;for(std::size_t j=20;j<io.stopKeys.size();++j)if(io.stopKeys[j].id==i)found=true;CHECK(found);}
        effects.retire(4);effects.tick(10000000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==40&&effects.size()==0);
    }
    {
        Lifecycle effects;Fake io;auto p=effects.add(a,condition);
        CHECK(p);effects.focus(true,1,io.stop(),io.destroy(),io.report());
        auto configured=condition;configured.rightCoeff=100;
        CHECK(effects.configure(a,configured,io.update(),io.report())&&io.updates==0);
        configured.rightCoeff=200;
        CHECK(effects.configure(a,configured,io.update(),io.report())&&io.updates==0);
        CHECK(effects.start(a,2,io.run(),io.update(),io.stop(),io.destroy(),io.report())&&io.runs==0);
        effects.focus(false,3,io.stop(),io.destroy(),io.report());
        effects.tick(4,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.runs==1&&io.updates==1&&io.updated.rightCoeff==200&&p->state.load()==State::running);
        effects.focus(true,5,io.stop(),io.destroy(),io.report());
        CHECK(effects.stop(a,State::paused,6,io.stop(),io.destroy(),io.report()));
        effects.focus(false,7,io.stop(),io.destroy(),io.report());
        effects.tick(8,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.runs==1&&p->state.load()==State::paused);
        // No replay on missing current inventory.
        effects.focus(true,9,io.stop(),io.destroy(),io.report());
        CHECK(effects.start(a,10,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.focus(false,11,io.stop(),io.destroy(),io.report());
        effects.tick(12,false,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        effects.tick(13,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.runs==1);
    }
    {
        Lifecycle effects;Fake io;Spec s=finite;s.repeatDelayUs=250000;s.iterations=3;
        auto p=effects.add(a,s);CHECK(p);
        CHECK(effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report())&&io.iterations==1);
        auto tick=[&](std::uint64_t t){effects.tick(t,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());};
        tick(1);tick(100000);CHECK(io.stops==0&&io.runs==1);
        tick(100001);CHECK(io.stops==1&&io.runs==1&&p->state.load()==State::running);
        // Allow same-timing update only, applied at a deliberate repeat.
        auto changed=s;changed.level=100;CHECK(effects.configure(a,changed,io.update(),io.report())&&io.updates==0);
        changed.lengthMs=101;CHECK(!effects.configure(a,changed,io.update(),io.report()));
        tick(100002);tick(350001);CHECK(io.runs==1);
        tick(350002);CHECK(io.runs==2&&io.iterations==1&&io.updates==1);
        tick(350003);tick(450003);CHECK(io.stops==2);
        tick(450004);tick(700004);CHECK(io.runs==3&&io.iterations==1);
        tick(700005);tick(800005);CHECK(io.stops==3&&p->state.load()==State::stopped);
        tick(10000000);CHECK(io.runs==3);
        // No catch-up, no restart after failure during a delayed iteration.
        CHECK(effects.start(a,10000001,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        tick(10000002);io.stopOk=false;tick(10100002);CHECK(io.stops==4);
        io.stopOk=true;tick(10150002);CHECK(p->state.load()==State::stopped);
        tick(20000000);CHECK(io.runs==4);
        // Explicit stop during gap cancels all remaining repetitions.
        CHECK(effects.start(a,20000001,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        tick(20000002);tick(20100002);
        CHECK(effects.stop(a,State::paused,20100003,io.stop(),io.destroy(),io.report()));
        tick(30000000);CHECK(io.runs==5&&p->state.load()==State::paused);
    }
    {
        Lifecycle effects;Fake io;Spec s=finite;s.repeatDelayUs=200000;
        auto p=effects.add(a,s);CHECK(p&&effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.tick(1,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        effects.tick(100001,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        effects.focus(true,100002,io.stop(),io.destroy(),io.report());
        effects.focus(false,100003,io.stop(),io.destroy(),io.report());
        effects.tick(1000000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.runs==1&&p->state.load()==State::stopped);
        effects.focus(true,1000001,io.stop(),io.destroy(),io.report());
        auto altered=s;altered.level=10;
        CHECK(effects.configure(a,altered,io.update(),io.report()));
        CHECK(effects.start(a,1000002,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.updateOk=false;effects.focus(false,1000003,io.stop(),io.destroy(),io.report());
        effects.tick(1000004,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.runs==1&&io.updates==1&&p->state.load()==State::stopped&&io.notices.back()==Notice::updateFailed);
    }
    {
        Lifecycle effects;Fake io;Spec s=finite;s.repeatDelayUs=200000;
        auto p=effects.add(a,s),q=effects.add(b,condition);
        CHECK(p&&q&&effects.start(a,0,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        effects.tick(1,false,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.stops==1&&p->state.load()==State::stopped);
        effects.tick(1000000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());CHECK(io.runs==1);
        CHECK(effects.start(a,1000001,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        CHECK(effects.start(b,1000001,io.run(),io.update(),io.stop(),io.destroy(),io.report()));
        io.stopOk=false;
        CHECK(!effects.stop(b,State::stopped,1000002,io.stop(),io.destroy(),io.report()));
        io.stopOk=true;
        effects.tick(1000003,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        effects.tick(1050002,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        effects.tick(2000000,true,io.run(),io.update(),io.stop(),io.destroy(),io.report());
        CHECK(io.runs==3&&effects.allowsOutput(a.epoch)&&p->state.load()==State::stopped);
    }
    std::puts("ffb lifecycle PASS (RC2: slow recovery, fair retries, deferred updates, controlled focus, delayed repeat, generation, concurrent state)");
}
