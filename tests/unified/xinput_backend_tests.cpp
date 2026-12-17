#include "../../unified/xinput_backend.hpp"
#include "../../unified/hybrid_backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace gameinput_backend;
using namespace unified;
namespace {
unsigned checks=0;
void check(bool b,const char* why){++checks;if(!b){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
struct Mock final:XInputTransport {
    std::array<SampleStatus,4> status{SampleStatus::connected,SampleStatus::connected,
        SampleStatus::disconnected,SampleStatus::disconnected};
    std::array<XInputSample,4> samples{};
    std::array<Motors,4> motors{};
    std::array<unsigned,4> writes{},reads{};
    std::uint64_t now=100;bool fail=false,available=true;
    SampleStatus read(unsigned i,XInputSample& out)noexcept override{++reads[i];out=samples[i];return status[i];}
    bool outputAvailable()const noexcept override{return available;}
    bool set(unsigned i,std::uint16_t l,std::uint16_t h)noexcept override{
        ++writes[i];if(fail)return false;motors[i]={l,h,0,0};return true;
    }
    std::uint64_t micros()noexcept override{return now;}
};
void probeSchedule(){
    for(unsigned connected:{0u,1u,3u,4u}){
        Mock m;for(unsigned i=0;i<4;++i)m.status[i]=i<connected?SampleStatus::connected:SampleStatus::disconnected;
        XInputBackend x(m);
        for(unsigned tick=0;tick<125;++tick){m.now=100+tick*8000u;check(x.poll().complete,"complete with known empty slots");}
        for(unsigned i=0;i<4;++i)check(m.reads[i]==(i<connected?125u:10u),"100ms idle-only throttle");
    }
    Mock m;XInputBackend x(m);auto first=x.poll();const auto old=first.controllers[0].connection;
    m.status[0]=SampleStatus::unavailable;m.now+=8000;
    check(!x.poll().complete&&!x.confirmedLatest(old),"error is not a fresh sample");
    m.now+=8000;x.poll();check(m.reads[0]==3,"unavailable retried immediately");
    m.status[0]=SampleStatus::connected;m.now+=8000;x.poll();
    check(x.confirmedLatest(old).has_value(),"same lease freshly verified, unchanged sample");
    m.status[0]=SampleStatus::disconnected;m.now+=8000;x.poll();const auto count=m.reads[0];
    m.status[0]=SampleStatus::connected;m.now+=99000;
    check(x.poll().arrivals.empty()&&m.reads[0]==count,"empty slot does not probe early");
    m.now+=1000;auto p=x.poll();
    check(p.arrivals.size()==1&&p.arrivals[0].epoch!=old.epoch&&!x.confirmedLatest(old),"bounded reconnect/new epoch");
}
void stopPriority(){
    Mock m;XInputBackend x(m);InputSession input(x);
    auto initial=input.poll();auto a=input.lease(initial.batch.controllers[0].connection);
    auto b=input.lease(initial.batch.controllers[1].connection);
    check(input.output(a,{100,100,0,0},1000).access==Access::ok,"start with long pulse");
    m.fail=true;
    check(input.output(a,{},0).access==Access::outputError,"explicit stop failure reported");
    const auto writes=m.writes;
    check(input.output(b,{20,20,0,0},100).access==Access::outputError&&m.writes==writes,"failed stop blocks same-frame start on another slot");
    m.now+=8000;
    check(input.poll().access==Access::incomplete&&m.writes[0]==writes[0]+1,"stop retried next poll before original expiry");
    check(!x.confirmedLatest(a.connection)&&!x.confirmedLatest(b.connection),"stop barrier blocks partial reads");
    m.now+=8000;m.fail=false;
    check(input.poll().access==Access::ok&&m.motors[0].low==0,"successful retry restores scan");
    check(input.output(b,{20,20,0,0},100).access==Access::ok,"new start only after barrier cleared");
    m.fail=true;
    check(input.output(a,{10,10,0,0},1000).access==Access::outputError,"failed start reported");
    const auto failedStartWrites=m.writes;
    check(input.output(b,{40,40,0,0},100).access==Access::outputError&&m.writes==failedStartWrites,"uncertain start also blocks subsequent starts");
    m.fail=false;m.now+=8000;
    check(input.poll().access==Access::ok&&m.writes[0]==failedStartWrites[0]+1&&m.motors[0].low==0,"failed start cleaned up before expiry");
    check(input.close()==Access::ok,"stop priority close");
}
void partialRoutes(){
    Mock primary,secondary;
    XInputBackend x(primary),s(secondary);
    HybridBackend h(x,s,{});InputSession input(h);
    auto initial=input.poll();check(initial.access==Access::ok&&initial.batch.controllers.size()==2,"partial baseline");
    const auto a=initial.batch.controllers[0].connection,b=initial.batch.controllers[1].connection;
    auto read=[&](Connection c){return h.partialLatest(c,[&](Connection native){return x.confirmedLatest(native);});};
    primary.samples[0].buttons=0x1000;primary.status[1]=SampleStatus::unavailable;primary.now+=8000;
    auto frame=input.poll();check(frame.access==Access::incomplete&&frame.batch.arrivals.empty()&&frame.batch.departures.empty(),"partial does not commit topology");
    const auto healthy=read(a);check(healthy&&healthy->state.buttons==buttonMap[2],"healthy primary route publishes fresh change");
    check(!read(b),"unavailable primary does not return cached buttons");
    check(input.output(input.lease(a),{1,1,0,0},250).access==Access::incomplete,"partial never admits starts");
    primary.now+=8000;input.poll();check(read(a)->order==healthy->order,"held input freshly confirmed without fake journal event");
    primary.status[0]=SampleStatus::disconnected;primary.now+=8000;
    frame=input.poll();check(frame.batch.departures.empty()&&!read(a),"old lease not readable after observed departure");
    primary.status[0]=SampleStatus::connected;primary.now+=100000;
    frame=input.poll();check(frame.batch.arrivals.empty()&&!read(a),"replacement withheld while other slot unavailable");
    primary.status[1]=SampleStatus::connected;primary.now+=8000;
    frame=input.poll();check(frame.access==Access::ok&&frame.batch.departures.size()==1&&frame.batch.arrivals.size()==1,"recovery reconciles topology exactly once");
    check(!h.latest(a)&&h.latest(b),"old route never resurrected");
    check(input.close()==Access::ok,"partial close");
    // Adaptive & manual ownership retain their global stop/revocation barrier.
    HybridConfig adaptive;adaptive.correlation=CorrelationMode::adaptive;
    HybridBackend strict(x,s,adaptive);auto base=strict.poll();
    primary.status[1]=SampleStatus::unavailable;primary.now+=8000;strict.poll();
    check(!strict.partialLatest(base.controllers[0].connection,[&](Connection native){return x.confirmedLatest(native);}),"adaptive partial forbidden");
}
}
int main(){
    for(unsigned mask=0;mask<=65535;++mask){
        XInputSample sample{};sample.buttons=static_cast<std::uint16_t>(mask);
        std::uint32_t expected=0;
        for(unsigned i=0;i<xinputButtons.size();++i)
            if(mask&xinputButtons[i])expected|=buttonMap[i];
        check(convert(sample).buttons==expected,"all native button masks");
    }
    XInputSample sample{};sample.lx=-32768;sample.ly=32767;sample.rx=32767;sample.ry=-32768;
    sample.lt=255;sample.rt=128;auto v=convert(sample);
    check(v.leftThumbstickX==-1&&v.leftThumbstickY==1&&v.rightThumbstickX==1&&v.rightThumbstickY==-1,
        "XInput orientation and endpoints");
    check(v.leftTrigger==1&&v.rightTrigger==static_cast<float>(128.0/255.0),"8 bit triggers");
    Mock m;m.samples[0]=sample;XInputBackend x(m);InputSession s(x);
    auto p=s.poll();check(p.access==Access::ok&&p.batch.controllers.size()==2&&p.batch.arrivals.size()==2,"first scan");
    auto a=p.batch.controllers[0].connection,b=p.batch.controllers[1].connection;
    auto la=s.lease(a),lb=s.lease(b);check(a.id==1&&b.id==2&&a.epoch!=b.epoch,"distinct logical slots");
    check(p.batch.controllers[0].vendor==0&&p.batch.controllers[0].product==0&&!p.batch.controllers[0].triggerRumble,
        "no invented identity or trigger capability");
    auto old=s.read(la);check(old.snapshot&&old.snapshot->state.leftTrigger==1,"read by lease");
    check(s.poll().batch.changes.empty(),"unchanged sample quiet");
    m.samples[0].buttons=0x1000;m.now=101;p=s.poll();
    check(p.batch.changes.size()==1&&p.batch.changes[0].sequence==2&&old.snapshot->state.buttons==0,"immutable sample");
    check(s.read(lb).snapshot->state.buttons==0,"slot isolation");
    auto out=s.output(la,{100,200,300,400},5000);
    check(out.access==Access::ok&&out.result.main==Output::ok&&out.result.trigger==Output::unsupported,"two channels explicit");
    check(m.motors[0].low==100&&m.motors[0].high==200&&m.writes[1]==0,"no mixing or cross routing");
    m.now=1000100;s.poll();check(m.motors[0].low==100,"not expired early");
    m.now=1000101;s.poll();check(m.motors[0].low==0&&m.writes[0]==2,"duration capped, stopped on poll");
    s.output(la,{10,20,0,0},10);m.status[1]=SampleStatus::unavailable;
    p=s.poll();check(p.access==Access::incomplete&&p.batch.departures.empty()&&s.read(lb).snapshot.has_value(),"transient inventory retains lease");
    check(x.confirmedLatest(a).has_value()&&!x.confirmedLatest(b),"exclusive confirmed sample independent of cached lease");
    check(s.output(lb,{5,0,0,0},100).access==Access::incomplete&&m.writes[1]==0,"block starts during incomplete scan");
    check(s.output(la,{},0).access==Access::ok&&m.motors[0].low==0,"explicit stop in partial scan");
    m.status[1]=SampleStatus::connected;s.poll();check(s.read(lb).access==Access::ok,"recover same confirmed lease");
    m.status[0]=SampleStatus::disconnected;p=s.poll();
    check(p.batch.departures.size()==1&&p.batch.departures[0]==a&&s.read(la).access==Access::stale,"confirmed disconnect");
    m.status[0]=SampleStatus::connected;m.now+=100000;p=s.poll();auto fresh=s.lease(p.batch.arrivals[0]);
    check(fresh.connection.id==a.id&&fresh.connection.epoch!=a.epoch&&s.read(fresh).snapshot->sequence==1,"reconnect new epoch");
    const auto writes=m.writes[0];check(s.output(la,{1,0,0,0},100).access==Access::stale&&m.writes[0]==writes,"stale output rejected");
    Mock second;XInputBackend y(second);InputSession s2(y);s2.poll();
    check(s2.read(fresh).access==Access::stale,"cross-session lease rejected");
    m.available=false;out=s.output(fresh,{10,0,0,0},1);
    check(out.result.main==Output::unsupported,"no setter capability");
    m.available=true;m.fail=true;out=s.output(fresh,{10,0,0,0},1);
    check(out.access==Access::outputError,"failed start reported");
    m.now+=1000;check(s.poll().access==Access::incomplete,"failed timeout stop reported");
    check(!x.confirmedLatest(fresh.connection),"stop failure blocks partial publication");
    m.fail=false;check(s.poll().access==Access::ok,"stop retried");
    s.output(fresh,{99,0,0,0},100);const auto before=m.writes[1];
    check(s.close()==Access::ok&&m.motors[0].low==0&&m.writes[1]==before,"close only owned outputs");
    check(s.close()==Access::closed&&s2.close()==Access::ok,"terminal close");
    probeSchedule();partialRoutes();stopPriority();
    std::cout<<checks<<" unified XInput backend checks passed\n";
}
