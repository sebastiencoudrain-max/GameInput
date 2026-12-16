#include "diagnostics.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
using namespace gi_sdl;
static unsigned checks=0;
static void check(bool result,const char* why) {
    ++checks; if(!result){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}
}
int main() {
    Raw raw{};
    check(map(raw).buttons==0,"neutral buttons");
    for(std::size_t i=0;i<raw.buttons.size();++i) {
        Raw one{};one.buttons[i]=true;
        check(map(one).buttons==buttonMap[i],"one-to-one button");
    }
    raw.buttons.fill(true);
    check(map(raw).buttons==0x3fffu,"all 14 buttons");
    for(int n=-32768;n<=32767;++n) {
        const auto v=static_cast<std::int16_t>(n);
        Raw r{};r.lx=r.ly=r.rx=r.ry=r.lt=r.rt=v;const auto s=map(r);
        check(s.leftThumbstickX>=-1.0f&&s.leftThumbstickX<=1.0f&&
              s.leftThumbstickY==-s.leftThumbstickX&&
              s.rightThumbstickX==s.leftThumbstickX&&s.rightThumbstickY==s.leftThumbstickY&&
              s.leftTrigger>=0.0f&&s.leftTrigger<=1.0f&&s.rightTrigger==s.leftTrigger,
              "all axis inputs/trigger bounds and inversion");
    }
    raw.lx=-32768;raw.ly=-32768;raw.rx=32767;raw.ry=32767;raw.lt=-1;raw.rt=32767;
    const auto mapped=map(raw);
    check(mapped.leftThumbstickX==-1.f&&mapped.leftThumbstickY==1.f&&
          mapped.rightThumbstickX==1.f&&mapped.rightThumbstickY==-1.f&&
          mapped.leftTrigger==0.f&&mapped.rightTrigger==1.f,"endpoints");
    check(intensity(0)==0&&intensity(1)==65535&&intensity(-1)==0&&intensity(2)==65535,
          "motor saturation");
    check(intensity(std::numeric_limits<float>::quiet_NaN())==0,"NaN");
    check(intensity(std::numeric_limits<float>::infinity())==65535,"infinity");
    auto m=motors(.1f,.2f,.3f,.4f);
    check(m.low==6554&&m.high==13107&&m.left==19661&&m.right==26214,"four independent channels");
    check(boundedDuration(0)==0&&boundedDuration(200)==200&&boundedDuration(5000)==1000,"duration cap");
    Ledger l;check(!l.connect(0),"invalid instance id");
    check(!l.record(9,mapped,1),"unknown instance");
    check(l.connect(10)&&l.connect(20),"two distinct instances");
    const auto e=l.epoch(10);check(l.connect(10)&&l.epoch(10)==e,"duplicate connect stable");
    auto s=l.record(10,mapped,10);check(s&&s->sequence==1,"first reading");
    check(!l.record(10,mapped,11),"identical state not new");
    auto b=l.record(20,State{},10);check(b&&b->sequence==1&&b->order>s->order,"independent counter");
    auto changed=l.record(10,State{},9);check(changed&&changed->sequence==2&&changed->timestamp==10,"order and monotonic sample");
    check(s->state.buttons==mapped.buttons,"held value unchanged");
    check(l.accepts(10,e)&&!l.accepts(20,e),"epoch bound to instance");
    check(l.disconnect(10)&&!l.disconnect(10)&&!l.latest(10)&&!l.accepts(10,e),"disconnect invalidates");
    check(l.connect(10)&&l.epoch(10)!=e&&!l.accepts(10,e),"new generation");
    check(l.record(10,mapped,20)->sequence==1,"reconnect fresh sequence");
    for(std::uint32_t id=100;id<114;++id)check(l.connect(id),"fill capacity");
    check(l.size()==Ledger::capacity&&!l.connect(999),"bounded device count");
    SessionCoverage coverage;
    State held{};held.buttons=A;held.leftTrigger=.5f;held.leftThumbstickY=.25f;
    check(coverage.observe({1,1,1,1,0,held}),"diagnostic initial observation");
    auto c=coverage.records().at(1);
    check(c.pressed==A&&c.transitions==0&&c.minimum[0]==.5f&&c.maximum[3]==.25f,
          "held baseline is not a transition");
    State next{};next.buttons=B;next.leftThumbstickY=-1.0f;next.rightTrigger=1.0f;
    check(coverage.observe({1,1,2,2,0,next}),"changed snapshot");
    c=coverage.records().at(1);
    check(c.snapshots==2&&c.pressed==(A|B)&&c.transitions==(A|B)&&c.minimum[0]==0&&
          c.maximum[0]==.5f&&c.minimum[3]==-1&&c.maximum[3]==.25f&&c.maximum[1]==1,
          "observed coverage and ranges");
    check(coverage.observe({2,2,1,3,0,State{}}),"second independent pad");
    check(coverage.records().at(2).pressed==0&&coverage.records().at(1).pressed==(A|B),"isolation");
    check(coverage.observe({1,3,1,4,0,State{}})&&coverage.records().at(3).snapshots==1,
          "reconnection creates separate generation");
    check(!coverage.observe({99,3,2,5,0,State{}})&&coverage.truncated(),"epoch collision rejected");
    SessionCoverage capped;
    for(std::uint64_t i=1;i<=SessionCoverage::capacity;++i)
        check(capped.observe({1,i,1,i,0,State{}}),"bounded diagnostic history fill");
    check(!capped.observe({1,129,1,129,0,State{}})&&capped.truncated()&&
          capped.records().size()==SessionCoverage::capacity,"bounded history overflow");
    check(capped.observe({1,1,2,130,0,next}),"known generation still tracked after cap");
    std::cout<<checks<<" core checks passed\n";
}
