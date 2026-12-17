// RC3: synchronization gates, active checks even in NDEBUG builds.
#include "../callback_registry.hpp"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <memory>
using namespace std::chrono_literals;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"callback registry FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using Registry=unified::CallbackRegistry<int,4>;
struct Gate {
    std::promise<void> entered,leave;
    std::future<void> arrived=entered.get_future();
    std::shared_future<void> resume=leave.get_future().share();
    void block(){entered.set_value();resume.wait();}
    void await(){CHECK(arrived.wait_for(5s)==std::future_status::ready);}
    void release(){leave.set_value();}
};
static void lifecycle(){
    Registry r;auto a=std::make_shared<int>(0),b=std::make_shared<int>(0);
    unsigned calls=0;
    for(unsigned i=0;i<300;++i){
        auto t=r.add(a,[&](std::uint64_t,const int&){++calls;});
        CHECK(t);r.stop(b,t);CHECK(r.deliver(0)&&calls==i+1);
        r.stop(a,t);CHECK(r.deliver(0)&&calls==i+1);
        CHECK(!r.remove(b,t)&&r.remove(a,t)&&!r.remove(a,t));
    }
    std::vector<std::uint64_t> stopped;
    for(unsigned i=0;i<4;++i){
        auto t=r.add(a,[](std::uint64_t,const int&){});CHECK(t);r.stop(a,t);stopped.push_back(t);
    }
    CHECK(!r.add(a,[](std::uint64_t,const int&){}));
    for(auto t:stopped)CHECK(r.removeWait(a,t));
    std::uint64_t other=0;
    auto first=r.add(a,[&](std::uint64_t self,const int&){
        CHECK(!r.remove(a,self,0)&&!r.removeWait(a,other));
        r.stop(a,UINT64_MAX);r.stop(a,other);
    });
    other=r.add(a,[](std::uint64_t,const int&){CHECK(false);});
    CHECK(first&&other&&r.deliver(0)&&r.deliver(0));
    CHECK(r.remove(a,first)&&r.removeWait(a,other));
    auto throwing=r.add(a,[](std::uint64_t,const int&){throw 1;});
    CHECK(throwing&&!r.deliver(0)&&r.deliver(0)&&r.remove(a,throwing));
    auto canceled=r.add(a,[](std::uint64_t,const int&){CHECK(false);});
    r.stop(a,canceled);CHECK(r.enumerate(canceled,0)&&r.remove(a,canceled));
}
static void waiting(bool forever,std::uint64_t timeout){
    Registry r;auto scope=std::make_shared<int>(0);Gate gate;unsigned calls=0;
    auto t=r.add(scope,[&](std::uint64_t,const int&){++calls;gate.block();});
    CHECK(t);
    auto delivery=std::async(std::launch::async,[&]{return r.deliver(0);});
    gate.await();
    CHECK(!r.remove(scope,t,0));
    CHECK(!r.remove(scope,t,2000));
    std::promise<void> started;auto ready=started.get_future();
    auto waiter=std::async(std::launch::async,[&]{started.set_value();return forever?r.removeWait(scope,t):r.remove(scope,t,timeout);});
    CHECK(ready.wait_for(5s)==std::future_status::ready);
    // Previous facade/registry returned false after one second.
    CHECK(waiter.wait_for(1200ms)==std::future_status::timeout);
    gate.release();
    CHECK(waiter.get()&&delivery.get()&&r.deliver(0)&&calls==1&&!r.remove(scope,t));
}
static void scopeCancellation(){
    Registry r;auto a=std::make_shared<int>(0),b=std::make_shared<int>(0);Gate gate;
    auto marker=std::make_shared<int>(42);std::weak_ptr<int> weak=marker;unsigned survivors=0;
    auto t=r.add(a,[&,marker](std::uint64_t,const int&){CHECK(*marker==42);gate.block();});
    marker.reset();
    CHECK(t&&r.add(a,[](std::uint64_t,const int&){CHECK(false);}));
    auto live=r.add(b,[&](std::uint64_t,const int&){++survivors;});CHECK(live);
    auto delivery=std::async(std::launch::async,[&]{return r.deliver(0);});
    gate.await();
    r.removeScope(a);CHECK(!weak.expired());
    gate.release();
    CHECK(delivery.get()&&weak.expired()&&!r.remove(a,t)&&r.deliver(0)&&survivors==2);
    CHECK(r.remove(b,live));
    for(unsigned i=0;i<4;++i)CHECK(r.add(a,[](std::uint64_t,const int&){}));
    r.clear();CHECK(r.add(a,[](std::uint64_t,const int&){}));
}
int main(){
    lifecycle();waiting(false,5000000);waiting(true,0);waiting(false,UINT64_MAX);scopeCancellation();
    std::puts("Unified RC3 callback lifecycle PASS: stop, timeout, v1 barrier, reentry, scope cancellation, quota");
}
