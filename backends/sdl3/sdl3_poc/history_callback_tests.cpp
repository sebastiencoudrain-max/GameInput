#include "history.hpp"
#include "callback_registry.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>

using namespace gi_sdl;
unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::cerr<<"FAIL line "<<__LINE__<<": "<<#x<<"\n";std::exit(1);}}while(false)
int main(){
    History<int,4> history;
    const auto sample=[](std::uint64_t order,std::uint64_t epoch){return Snapshot{1,epoch,order,order,order*10,{}};};
    CHECK(history.append(sample(1,1),10));
    CHECK(history.append(sample(2,2),20));
    CHECK(history.append(sample(3,1),30));
    CHECK(history.append(sample(4,3),40));
    CHECK(!history.append(sample(4,3),99));
    CHECK(!history.append(sample(0,3),99));
    CHECK(history.adjacent(1,0,true)->value==20);
    CHECK(history.adjacent(1,1,true)->value==30);
    CHECK(history.adjacent(4,1,false)->value==30);
    CHECK(history.adjacent(4,2,false)->value==20);
    CHECK(!history.adjacent(4,4,false));
    CHECK(!history.adjacent(4,0,true));
    CHECK(!history.adjacent(1,0,false));
    CHECK(history.atOrBefore(39,1)->value==30);
    CHECK(!history.atOrBefore(19,2));
    CHECK(history.atOrBefore(100,3)->value==40);
    CHECK(history.append(sample(5,1),50));
    CHECK(history.entries().size()==4);
    CHECK(!history.byOrder(1)&&!history.adjacent(1,0,true));
    CHECK(history.byOrder(5)->value==50);
    CHECK(history.atOrBefore(50,1)->value==50);
    history.clear();CHECK(history.entries().empty());
    CallbackRegistry<int,3> callbacks;
    auto first=std::make_shared<int>(0),second=std::make_shared<int>(0);
    unsigned delivered=0;std::uint64_t b=0;
    auto a=callbacks.add(first,[&](std::uint64_t token,int e){
        CHECK(e==7);++delivered;
        CHECK(callbacks.busy());
        CHECK(!callbacks.deliver(9));
        CHECK(!callbacks.add(first,[](std::uint64_t,int){}));
        CHECK(!callbacks.remove(second,token));
        CHECK(!callbacks.remove(first,UINT64_MAX)); // self cancellation
        CHECK(callbacks.remove(second,b)); // suppress later callback
    });
    b=callbacks.add(second,[&](std::uint64_t,int){CHECK(false);});
    CHECK(a&&b&&a!=b);
    CHECK(callbacks.deliver(7)&&delivered==1);
    CHECK(callbacks.remove(first,a));
    CHECK(!callbacks.remove(second,b));
    CHECK(callbacks.deliver(7)&&delivered==1);
    auto c=callbacks.add(first,[&](std::uint64_t,int){++delivered;});
    CHECK(callbacks.enumerate(c,0)&&delivered==2);
    callbacks.stop(first,c);CHECK(callbacks.deliver(7)&&delivered==2);
    auto d=callbacks.add(second,[](std::uint64_t,int){throw 1;});
    CHECK(d&&!callbacks.deliver(7));CHECK(callbacks.deliver(7));
    auto e=callbacks.add(second,[&](std::uint64_t,int){++delivered;});
    CHECK(e&&!callbacks.add(first,[](std::uint64_t,int){}));
    second.reset();CHECK(callbacks.deliver(7)&&delivered==2);
    CHECK(callbacks.add(first,[](std::uint64_t,int){}));
    callbacks.clear();CHECK(callbacks.deliver(7)&&delivered==2);
    auto third=std::make_shared<int>(0);
    CHECK(callbacks.add(first,[&](std::uint64_t,int){callbacks.removeScope(first);++delivered;}));
    CHECK(callbacks.add(first,[&](std::uint64_t,int){CHECK(false);}));
    CHECK(callbacks.add(third,[&](std::uint64_t,int){++delivered;}));
    CHECK(callbacks.deliver(0)&&delivered==4);
    CHECK(callbacks.deliver(0)&&delivered==5);
    callbacks.removeScope(third);CHECK(callbacks.deliver(0)&&delivered==5);
    // Retained values remain valid after eviction, clear, and owner release.
    History<std::shared_ptr<const int>,2> owned;
    auto retained=std::make_shared<const int>(42);
    CHECK(owned.append(sample(1,1),retained));CHECK(owned.append(sample(2,1),std::make_shared<const int>(43)));
    CHECK(owned.append(sample(3,1),std::make_shared<const int>(44)));
    owned.clear();CHECK(*retained==42&&retained.use_count()==1);
    std::cout<<"SDL history/callback portable PASS ("<<checks<<" checks)\n";
}
