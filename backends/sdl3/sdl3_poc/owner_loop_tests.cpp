#include "owner_loop.hpp"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace gi_sdl;
using namespace std::chrono_literals;
#define CHECK(x) do{if(!(x)){std::cerr<<"owner loop FAIL line "<<__LINE__<<": "<<#x<<"\n";std::abort();}}while(false)
int main(){
    OwnerLoop<8> loop;
    std::atomic<unsigned> ticks{0},finishes{0};
    std::thread::id worker;
    CHECK(loop.invoke([]{return 1;}).status==DispatchStatus::closed);
    CHECK(loop.start(2ms,[&]{worker=std::this_thread::get_id();CHECK(loop.owns());return true;},
        [&]{CHECK(loop.owns()&&std::this_thread::get_id()==worker);++ticks;},
        [&]{CHECK(loop.owns());++finishes;}));
    CHECK(!loop.owns()&&worker!=std::this_thread::get_id());
    for(unsigned i=0;i<200&&ticks==0;++i)std::this_thread::sleep_for(2ms);
    CHECK(ticks>0);
    unsigned count=0;std::atomic<unsigned> failed{0};
    std::vector<std::thread> clients;
    for(unsigned t=0;t<6;++t)clients.emplace_back([&]{
        for(unsigned i=0;i<400;++i){
            auto reply=loop.invoke([&]{
                CHECK(loop.owns()&&std::this_thread::get_id()==worker);
                const auto nested=loop.invoke([&]{return ++count;});
                CHECK(nested.status==DispatchStatus::ok);
                CHECK(!loop.stop());
                return nested.value;
            },true);
            if(reply.status!=DispatchStatus::ok)++failed;
        }
    });
    for(auto& t:clients)t.join();
    CHECK(failed==0&&count==2400);
    bool thrown=false;
    try{loop.invoke([]()->int{throw 7;});}catch(int n){thrown=n==7;}
    CHECK(thrown);
    CHECK(loop.invoke([]{return 42;}).value==42);
    // Force a saturated mailbox: the worker is occupied; enqueue exactly
    // eight callers. The remaining submissions must fail without executing.
    std::promise<void> entered,release;auto releaseFuture=release.get_future();
    std::thread blocker([&]{CHECK(loop.invoke([&]{entered.set_value();releaseFuture.wait();return 0;}).status==DispatchStatus::ok);});
    entered.get_future().wait();
    std::atomic<unsigned> admitted{0},full{0},ran{0};
    std::vector<std::thread> crowded;
    for(unsigned i=0;i<32;++i)crowded.emplace_back([&]{
        ++admitted;
        const auto r=loop.invoke([&]{++ran;return 1;});
        if(r.status==DispatchStatus::full)++full;
        else CHECK(r.status==DispatchStatus::ok);
    });
    for(unsigned i=0;i<2000&&full<24;++i)std::this_thread::sleep_for(1ms);
    CHECK(admitted==32&&full==24);
    release.set_value();blocker.join();
    for(auto& t:crowded)t.join();
    CHECK(ran==8);
    CHECK(loop.stop()&&finishes==1);
    CHECK(loop.invoke([]{return 5;}).status==DispatchStatus::closed);
    CHECK(loop.stop()&&finishes==1);
    OwnerLoop<> bad;
    CHECK(!bad.start(2ms,[]{return false;},[]{},[]{CHECK(false);}));
    CHECK(bad.invoke([]{return 1;}).status==DispatchStatus::closed);
    OwnerLoop<> drain;
    std::promise<void> busy,resume;auto resumed=resume.get_future();
    std::atomic<bool> ended{false};
    CHECK(drain.start(2ms,[]{return true;},[]{},[&]{ended=true;}));
    std::thread active([&]{CHECK(drain.invoke([&]{busy.set_value();resumed.wait();return 0;}).status==DispatchStatus::ok);});
    busy.get_future().wait();
    std::thread closer([&]{CHECK(drain.stop());});
    // Observe admission closing without placing a synchronous request in
    // front of the blocked worker: stop wakes only after active work returns.
    std::this_thread::sleep_for(5ms);CHECK(!ended);
    resume.set_value();active.join();closer.join();
    CHECK(ended&&drain.invoke([]{return 0;}).status==DispatchStatus::closed);
    std::cout<<"SDL owner loop portable PASS (2400 concurrent/reentrant calls, 24 saturated rejections, cooperative shutdown)\n";
}
