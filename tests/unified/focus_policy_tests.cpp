// GameInput unified 1.3: SetFocusPolicy decision (portable part).
#include "../../unified/focus_policy.hpp"
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"focus policy FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace unified;
namespace {
std::vector<std::string> lines;
void emit(const char* fmt,...) {
    char buffer[512]{};
    va_list args;va_start(args,fmt);const int n=std::vsnprintf(buffer,sizeof(buffer),fmt,args);va_end(args);
    CHECK(n>0&&static_cast<std::size_t>(n)<sizeof(buffer));
    lines.emplace_back(buffer);
}
constexpr auto fg=Foreground::foreground;
constexpr auto bg=Foreground::background;
constexpr auto unknown=Foreground::unknown;
}

int main(){
    {   // Pure decision table.
        using G=FocusGate;
        CHECK(!G::wantsSuppression(FocusMode::honor,false,0,true,bg));            // never requested: 1.2 behaviour
        CHECK(G::wantsSuppression(FocusMode::honor,true,0,true,bg));              // default policy: no background input
        CHECK(G::wantsSuppression(FocusMode::honor,true,focus_flags::disableBackgroundInput,true,bg));
        CHECK(!G::wantsSuppression(FocusMode::honor,true,focus_flags::enableBackgroundInput,true,bg));
        CHECK(!G::wantsSuppression(FocusMode::honor,true,0x41u,true,bg));         // Enable wins over Disable
        CHECK(G::wantsSuppression(FocusMode::honor,true,0x2u|0x8u|0x20u,true,bg)); // exclusive/system flags only
        CHECK(!G::wantsSuppression(FocusMode::ignore,true,0,true,bg));           // INI escape hatch
        CHECK(!G::wantsSuppression(FocusMode::honor,true,0,false,bg));           // never seen in foreground
        CHECK(!G::wantsSuppression(FocusMode::honor,true,0,true,fg));
        CHECK(!G::wantsSuppression(FocusMode::honor,true,0,true,unknown));       // fail-open
    }
    {   // No request: no change, no report line, whatever the focus says.
        FocusGate g(FocusMode::honor);lines.clear();
        CHECK(g.update(fg,10)==FocusChange::none&&g.update(bg,20)==FocusChange::none&&!g.suppressed());
        g.report(emit,30,true);CHECK(lines.empty());
    }
    {   // Background before ever being in front: nothing suppressed (broken focus query guard).
        FocusGate g(FocusMode::honor);CHECK(g.request(0)==1);
        for(unsigned i=0;i<10;++i)CHECK(g.update(bg,i)==FocusChange::none);
        CHECK(!g.suppressed()&&!g.seenForeground());
        CHECK(g.update(unknown,20)==FocusChange::none);
    }
    {   // Normal cycle with durations and exact report lines.
        FocusGate g(FocusMode::honor);lines.clear();
        g.request(focus_flags::disableBackgroundInput);
        CHECK(g.update(fg,1000000)==FocusChange::none);
        g.report(emit,1000000,false);
        CHECK(lines.size()==1&&lines[0]=="focus policy=0x00000001 requests=1 mode=honor seen_foreground=1 background=0 background_transitions=0 background_ms=0 final=0");
        CHECK(g.update(bg,2000000)==FocusChange::entered&&g.suppressed());
        CHECK(g.update(bg,2008000)==FocusChange::none);
        g.report(emit,2500000,false);
        CHECK(lines.size()==2&&lines[1]=="focus policy=0x00000001 requests=1 mode=honor seen_foreground=1 background=1 background_transitions=1 background_ms=500 final=0");
        g.report(emit,2600000,false);CHECK(lines.size()==2);    // unchanged: silent
        CHECK(g.update(unknown,3000000)==FocusChange::left&&!g.suppressed()); // fail-open on unknown
        CHECK(g.update(bg,4000000)==FocusChange::entered);
        CHECK(g.update(fg,4250000)==FocusChange::left);
        g.report(emit,5000000,true);
        CHECK(lines.size()==3&&lines[2]=="focus policy=0x00000001 requests=1 mode=honor seen_foreground=1 background=0 background_transitions=2 background_ms=1250 final=1");
    }
    {   // Policy changed at run time: Enable releases suppression at the next poll.
        FocusGate g(FocusMode::honor);g.request(0);
        CHECK(g.update(fg,1)==FocusChange::none&&g.update(bg,2)==FocusChange::entered);
        CHECK(g.request(focus_flags::enableBackgroundInput)==2);
        CHECK(g.update(bg,3)==FocusChange::left&&!g.suppressed());
        g.request(0);CHECK(g.update(bg,4)==FocusChange::entered);
    }
    {   // Ignore mode: reported (evidence), never suppresses.
        FocusGate g(FocusMode::ignore);lines.clear();g.request(0);
        CHECK(g.update(fg,1)==FocusChange::none&&g.update(bg,2)==FocusChange::none&&!g.suppressed());
        g.report(emit,3,true);
        CHECK(lines.size()==1&&lines[0].find("mode=ignore")!=std::string::npos&&lines[0].find("background=0")!=std::string::npos);
    }
    {   // Concurrent requests from game threads while the owner polls (TSan in CI).
        FocusGate g(FocusMode::honor);
        std::vector<std::thread> threads;
        for(unsigned t=0;t<4;++t)threads.emplace_back([&,t]{for(unsigned i=0;i<2000;++i)g.request(t%2?focus_flags::enableBackgroundInput:0u);});
        for(unsigned i=0;i<4000;++i)g.update(i%3?bg:fg,i);
        for(auto& thread:threads)thread.join();
        lines.clear();g.report(emit,5000,true);
        CHECK(lines.size()==1&&lines[0].find("requests=8000")!=std::string::npos);
    }
    std::puts("focus policy tests OK");
}
