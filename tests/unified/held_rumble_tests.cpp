#include "../../unified/xinput_backend.hpp"
#include "../../unified/selection.hpp"
#include <cstdlib>
#include <iostream>
using namespace unified;
using namespace gameinput_backend;
void check(bool value,const char* why){if(!value){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
struct Transport final:XInputTransport {
    std::uint64_t now=1000000;
    std::array<SampleStatus,4> status{SampleStatus::connected,SampleStatus::connected,SampleStatus::disconnected,SampleStatus::disconnected};
    std::array<unsigned,4> writes{};
    std::array<std::uint16_t,4> low{};
    bool fail=false;
    SampleStatus read(unsigned i,XInputSample& x)noexcept override{x={};return status[i];}
    bool outputAvailable()const noexcept override{return true;}
    bool set(unsigned i,std::uint16_t l,std::uint16_t)noexcept override{++writes[i];if(fail)return false;low[i]=l;return true;}
    std::uint64_t micros()noexcept override{return now;}
};
int main(){
    const HeldConfig cfg{true,300,1000};
    check(parseHeldMode(L"Held")&&parseHeldMode(L"HELD")&&parseHeldMode(L" held ")&&
        !parseHeldMode(L"Pulse")&&!parseHeldMode(L"invalid")&&!parseHeldMode(L""),"opt-in mode parsing");
    check(parseBoundedMs(L" 2000 ",100,2000,300)==2000&&parseBoundedMs(L"99",100,2000,300)==300&&
        parseBoundedMs(L"600001",1000,600000,30000)==30000&&parseBoundedMs(L"abc",1000,600000,30000)==30000,"configuration");
    HeldEpisode edge;
    check(edge.request(1000,1000,250,cfg)&&edge.deadline()==251000,"first Pulse window");
    check(!edge.credit(999,2000,cfg)&&!edge.credit(2001,2000,cfg),"pre-command/future credits rejected");
    check(edge.credit(100000,100000,cfg)&&edge.deadline()==400000,"credit extends exact deadline");
    check(edge.request(110000,110000,250,cfg)&&edge.deadline()==400000,"command not liveness");
    check(!edge.credit(399999,400000,cfg)&&!edge.request(400000,400000,250,cfg)&&edge.locked(),"no resurrection at deadline");
    edge.reset();
    check(edge.request(UINT64_MAX-100,UINT64_MAX-100,250,cfg)&&edge.deadline()==UINT64_MAX,"saturating clock");

    Transport m;XInputBackend x(m,cfg);auto first=x.poll();
    const auto a=first.controllers[0].connection,b=first.controllers[1].connection;
    const auto issued=m.now;
    check(x.heldOutput(a,{10,20,0,0},250,issued).main==Output::ok&&m.writes[0]==1,"initial output");
    check(!x.credit(b,m.now)&&m.writes[1]==0,"other lease no credit");
    // Requests at every tick, including changed intensity, cannot renew.
    for(unsigned tick=1;tick<=90;++tick){
        m.now=issued+tick*16000;
        x.poll();
        const auto before=m.writes[0];
        const bool renewed=x.credit(a,m.now);
        check(m.writes[0]==before,"credit never writes XInput motors");
        const auto result=x.heldOutput(a,{static_cast<std::uint16_t>(10+tick%2),20,0,0},250,m.now);
        if(m.now<issued+1000000){check(result.main==Output::ok&&m.low[0]!=0,"active request before cap");}
        else {check(result.main!=Output::ok&&m.low[0]==0&&!renewed,"latched after cap despite changed commands");}
    }
    check(x.heldOutput(a,{},0,m.now).main==Output::ok&&x.heldOutput(a,{30,0,0,0},250,m.now).main==Output::ok,"explicit zero unlocks");
    const auto count=m.writes[0];
    m.now+=10000;x.poll();
    check(x.heldOutput(a,{30,0,0,0},250,m.now).main==Output::ok&&m.writes[0]==count,"unchanged output coalesced");
    m.now+=250000;x.poll();
    check(m.low[0]==0&&!x.credit(a,m.now)&&x.heldOutput(a,{30,0,0,0},250,m.now).main!=Output::ok,"liveness loss latches");
    x.heldOutput(a,{},0,m.now);x.heldOutput(a,{30,0,0,0},250,m.now);
    m.fail=true;
    check(x.heldOutput(a,{},0,m.now).main==Output::error,"stop error");
    check(!x.credit(a,m.now)&&x.heldOutput(b,{1,0,0,0},250,m.now).main!=Output::ok,"failed stop blocks other start");
    m.now+=8000;check(!x.poll().complete,"stop retry fails");
    m.fail=false;m.now+=8000;check(x.poll().complete&&m.low[0]==0,"retry cleans motor");
    check(x.heldOutput(a,{20,0,0,0},250,m.now).main!=Output::ok,"fault remains latched after retry");
    x.heldOutput(a,{},0,m.now);x.heldOutput(a,{20,0,0,0},250,m.now);
    m.status[1]=SampleStatus::unavailable;m.now+=8000;
    check(!x.poll().complete&&m.low[0]==0&&!x.credit(a,m.now),"partial inventory cancels episodes");
    m.status[1]=SampleStatus::connected;m.now+=8000;x.poll();
    check(x.heldOutput(a,{20,0,0,0},250,m.now).main!=Output::ok,"no automatic recovery");
    m.status[0]=SampleStatus::disconnected;m.now+=8000;x.poll();
    m.status[0]=SampleStatus::connected;m.now+=100000;auto replacement=x.poll();
    const auto newA=replacement.controllers[0].connection;
    check(newA.epoch!=a.epoch&&!x.credit(a,m.now)&&x.heldOutput(a,{10,0,0,0},250,m.now).main!=Output::ok,"stale generation never resumes");
    check(x.heldOutput(newA,{10,0,0,0},250,m.now).main==Output::ok&&x.stopOutputs()&&m.low[0]==0,"fresh explicit request and shutdown");
    Transport p;XInputBackend pulse(p);const auto c=pulse.poll().controllers[0].connection;
    pulse.output(c,{50,0,0,0},250);p.now+=100000;pulse.poll();pulse.output(c,{50,0,0,0},250);
    check(p.writes[0]==2&&!pulse.credit(c,p.now),"Pulse preserved, repeated requests continue existing behavior");
    p.now+=250000;pulse.poll();check(p.low[0]==0,"Pulse expiry");
    std::cout<<"Held XInput policy: credit, cap latch, stop failure, uncertainty, generation, Pulse regression PASS\n";
}
