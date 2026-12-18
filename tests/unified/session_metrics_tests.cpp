#include "../../unified/session_metrics.hpp"
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"session metrics FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
int main(){
    using namespace unified;
    CHECK(logCapMiB(L"16")==16&&logCapMiB(L"1024")==1024&&logCapMiB(L"0")==64&&logCapMiB(L"1025")==64);
    CHECK(heartbeatMs(L"1000")==1000&&heartbeatMs(L"60000")==60000&&heartbeatMs(L"999")==5000&&heartbeatMs(L"garbage")==5000);
    CHECK(saturatingAdd(UINT64_MAX,1)==UINT64_MAX&&elapsed(3,2)==0);
    SessionMetrics m;CHECK(m.poll.averageUs()==0);
    m.recordPoll(100,120,PollOutcome::complete);m.recordPoll(50100,50140,PollOutcome::partial);m.recordPoll(60100,60130,PollOutcome::failed);
    CHECK(m.poll.count==3&&m.complete==1&&m.partial==1&&m.failed==1&&m.poll.averageUs()==30&&m.poll.maxUs==40);
    CHECK(m.gap.averageUs()==30000&&m.gap.maxUs==50000&&m.slowGap==1);
    m.outputQueued=7;m.outputCoalesced=2;m.outputDrained=4;m.outputExpired=1;m.connects=2;m.disconnects=1;
    std::vector<std::string> lines;
    reportSession([&](const char* fmt,auto... args){char text[768]{};const int n=std::snprintf(text,sizeof(text),fmt,args...);CHECK(n>0&&static_cast<std::size_t>(n)<sizeof(text));lines.emplace_back(text);},m,true);
    CHECK(lines.size()==3&&lines[0]=="session_poll samples=3 complete=1 partial=1 failed=1 poll_avg_us=30 poll_max_us=40 interval_avg_us=30000 interval_max_us=50000 interval_ge_50ms=1 clock_regressions=0 final=1");
    CHECK(lines[1]=="session_topology connects=2 disconnects=1 dispatch_busy=0 final=1");
    CHECK(lines[2]=="session_output queued=7 coalesced=2 denied=0 drained=4 expired=1 rejected=0 errors=0 final=1");
    m.recordPoll(500,400,PollOutcome::failed);CHECK(m.clockRegression==1);
    std::puts("Session metrics config, durations and immutable report format PASS");
}
