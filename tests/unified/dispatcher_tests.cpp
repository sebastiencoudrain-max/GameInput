// GameInput unified 1.1: portable dispatcher evidence counters and report line.
#include "../../unified/dispatcher_state.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"dispatcher FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified;

namespace {
std::vector<std::string> lines;
void emit(const char* fmt,...) {
    char buffer[512]{};
    va_list args;va_start(args,fmt);const int n=std::vsnprintf(buffer,sizeof(buffer),fmt,args);va_end(args);
    CHECK(n>0&&static_cast<std::size_t>(n)<sizeof(buffer));
    lines.emplace_back(buffer);
}
}

int main(){
    {   // Unused: never reported, not even at final.
        DispatcherStats stats;lines.clear();
        stats.report(emit,false);stats.report(emit,true);
        CHECK(lines.empty());
        stats.dispatched();stats.waitHandle(true); // without creation: still silent
        stats.report(emit,true);
        CHECK(lines.empty());
    }
    {   // Ordinals per API version, exact golden line, change-only reporting.
        DispatcherStats stats;lines.clear();
        CHECK(stats.created(DispatcherApi::v0)==1);
        CHECK(stats.created(DispatcherApi::v0)==2);
        CHECK(stats.created(DispatcherApi::v1)==1);
        stats.dispatched();stats.dispatched();stats.dispatched();
        stats.waitHandle(true);stats.waitHandle(false);
        stats.report(emit,false);
        CHECK(lines.size()==1);
        CHECK(lines[0]=="dispatcher created_v0=2 created_v1=1 create_failures=0 dispatch_calls=3 wait_handles=1 wait_failures=1 queued_work=0 callbacks=owner_thread final=0");
        stats.report(emit,false);                       // unchanged: silent
        CHECK(lines.size()==1);
        stats.dispatched();stats.report(emit,false);    // changed: one more line
        CHECK(lines.size()==2&&lines[1].find("dispatch_calls=4")!=std::string::npos);
        stats.report(emit,true);                        // final always closes the session
        CHECK(lines.size()==3&&lines[2].find("final=1")!=std::string::npos);
    }
    {   // A failed creation alone is evidence worth reporting.
        DispatcherStats stats;lines.clear();
        stats.createFailed();stats.report(emit,true);
        CHECK(lines.size()==1&&lines[0].find("created_v0=0 created_v1=0 create_failures=1")!=std::string::npos);
    }
    {   // Concurrent game threads: exact totals, no data race (TSan in CI).
        DispatcherStats stats;lines.clear();
        std::vector<std::thread> threads;
        for(unsigned t=0;t<8;++t)threads.emplace_back([&,t]{
            stats.created(t%2?DispatcherApi::v1:DispatcherApi::v0);
            for(unsigned i=0;i<5000;++i){stats.dispatched();if(i%100==0)stats.waitHandle(i%200==0);}
        });
        // Owner reports while game threads are active.
        for(unsigned i=0;i<50;++i){stats.report(emit,false);std::this_thread::yield();}
        for(auto& thread:threads)thread.join();
        const auto s=stats.snapshot();
        CHECK(s.createdV0==4&&s.createdV1==4&&s.dispatchCalls==40000&&s.waitHandles==200&&s.waitFailures==200&&s.createFailures==0);
        lines.clear();stats.report(emit,true);
        CHECK(lines.size()==1&&lines[0]=="dispatcher created_v0=4 created_v1=4 create_failures=0 dispatch_calls=40000 wait_handles=200 wait_failures=200 queued_work=0 callbacks=owner_thread final=1");
    }
    std::puts("dispatcher tests OK");
}
