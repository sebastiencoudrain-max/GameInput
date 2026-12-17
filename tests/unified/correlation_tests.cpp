#include "../../unified/hybrid_backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace unified;
namespace {
unsigned checks=0;
void check(bool v,const char* why){++checks;if(!v){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
State button(std::uint32_t buttons){State s{};s.buttons=buttons;return s;}
NativeKey x1{Mode::xinput,{1,1}},x2{Mode::xinput,{2,2}},s1{Mode::sdl3,{12,1}},s2{Mode::sdl3,{11,2}};
struct Trace {
    Correlator corr{Mode::xinput};
    std::vector<SignalSample> samples{{x1,{}},{x2,{}},{s1,{}},{s2,{}}};
    std::uint64_t t=1000;
    void tick(std::uint64_t step=0){t+=step;corr.observe(samples,true,t);}
    void set(NativeKey key,State s){for(auto& i:samples)if(i.key==key)i.state=s;}
    void paired(std::uint32_t b,std::uint64_t delay=33000){
        set(x1,button(b));tick(400000);
        set(s2,button(b));tick(delay);
        tick(250000);
    }
};
class Fixture final : public InputBackend {
public:
    Ledger ledger;
    std::vector<ControllerValue> inventory;
    bool complete=true,stopOK=true;
    unsigned stops=0,outputs=0;
    void add(std::uint32_t id,bool trigger){
        check(ledger.connect(id),"fixture new generation");
        ledger.record(id,{},1);
        inventory.push_back({{id,ledger.epoch(id)},"identical pad",0x045e,0x028e,0,true,trigger});
    }
    void remove(std::uint32_t id){
        ledger.disconnect(id);
        inventory.erase(std::remove_if(inventory.begin(),inventory.end(),[&](const auto& c){return c.connection.id==id;}),inventory.end());
    }
    void set(std::uint32_t id,State state,std::uint64_t now){ledger.record(id,state,now);}
    BackendBatch poll()override{BackendBatch r;r.complete=complete;r.controllers=inventory;return r;}
    std::optional<Snapshot> latest(Connection c)override{return ledger.accepts(c.id,c.epoch)?ledger.latest(c.id):std::nullopt;}
    RumbleResult output(Connection c,Motors,std::uint32_t)override{
        if(!ledger.accepts(c.id,c.epoch))return {};
        ++outputs;return {Output::ok,Output::ok};
    }
    bool stopOutputs() noexcept override{++stops;return stopOK;}
};
}
int main(){
    check(parseCorrelation(L" Observe ")==CorrelationMode::observe&&parseCorrelation(L"ADAPTIVE")==CorrelationMode::adaptive&&parseCorrelation(L"oops")==CorrelationMode::invalid,"parse modes");
    check(parsePairedOwner(L"capabilities")==PairedOwner::capabilities,"parse policy");
    HybridConfig invalid;invalid.correlation=CorrelationMode::observe;invalid.pairedOwner=PairedOwner::secondary;
    check(!validHybrid(invalid),"routing forbidden in observation");invalid.manual=true;invalid.correlation=CorrelationMode::adaptive;
    check(!validHybrid(invalid),"manual adaptive conflict");
    {
        Trace trace;trace.tick();trace.tick(10000000);
        check(trace.corr.evidence().empty(),"idle never proves identity");
        for(auto b:{A,B,X,Y})trace.paired(b);
        check(trace.corr.evidence().size()==1,"only active pair observed");
        const auto e=trace.corr.evidence()[0];
        check(e.primary==x1&&e.secondary==s2&&e.confirmed()&&e.distinct>=3,"crossed IDs proven provisionally by distinct events");
        trace.set(x1,button(Up));trace.tick(400000);trace.tick(300000);
        check(trace.corr.evidence().empty(),"unmatched input revokes");
        for(auto b:{A,B,X,Y})trace.paired(b);
        check(trace.corr.evidence().size()==1&&trace.corr.evidence()[0].confirmed(),"evidence rebuilt");
        trace.samples.erase(trace.samples.begin()+3);trace.tick(1000);
        check(trace.corr.evidence().empty(),"topology invalidates generation even before counterpart disappears");
        trace.samples.erase(trace.samples.begin());trace.tick(33000);trace.tick(260000);
        check(!trace.corr.hints().empty()&&!trace.corr.hints().back().arrival&&trace.corr.hints().back().delay==33000,"delayed departure hint only");
        check(trace.corr.evidence().empty(),"topology hint never authorizes pair");
    }
    {
        Trace trace;trace.tick();
        for(unsigned i=0;i<20;++i){
            const auto b=i%2?A:B;
            for(auto& s:trace.samples)s.state=button(b);
            trace.tick(400000);trace.tick(300000);
        }
        check(trace.corr.evidence().empty(),"synchronized identical pads abstain");
    }
    {
        Trace trace;trace.tick();
        for(auto b:{A,B,X,Y})trace.paired(b,180000);
        check(trace.corr.evidence().empty(),"outside window cannot match");
    }
    {
        Trace trace;trace.tick();for(unsigned i=0;i<6;++i){trace.paired(A);trace.paired(0);}
        check(std::none_of(trace.corr.evidence().begin(),trace.corr.evidence().end(),[](const auto& e){return e.confirmed();}),"one repetitive signal insufficient diversity");
        trace.corr.observe(trace.samples,false,trace.t+1);
        check(trace.corr.evidence().empty(),"incomplete scan clears");
    }
    {
        Trace trace;trace.tick();for(auto b:{A,B,X,Y})trace.paired(b);
        trace.tick(31000000);
        check(trace.corr.evidence().empty(),"stale confidence expires");
        trace.corr.observe(trace.samples,true,1);
        check(trace.corr.evidence().empty(),"owner clock regression fail closed");
    }
    {
        State a{};a.leftThumbstickX=.9f;State b=a;b.leftThumbstickX=.8f;
        check(signature(a)==signature(b)&&!neutral(a)&&neutral(State{}),"analog quantization");
        State c{};c.leftTrigger=.85f;check(signature(c)!=signature(a),"trigger distinguishable");
    }
    {
        Correlator corr(Mode::sdl3);std::vector<SignalSample> samples{{x1,{}},{s2,{}}};
        std::uint64_t t=10;corr.observe(samples,true,t);
        for(unsigned i=0;i<4;++i){
            State a{},b{};
            if(i==0){a.leftThumbstickX=.9f;b.leftThumbstickX=.8f;}
            if(i==1){a.leftThumbstickY=-.9f;b.leftThumbstickY=-.8f;}
            if(i==2){a.leftTrigger=.9f;b.leftTrigger=.8f;}
            if(i==3){a.rightThumbstickX=-.95f;b.rightThumbstickX=-.85f;}
            samples[0].state=a;t+=410000;corr.observe(samples,true,t);
            samples[1].state=b;t+=57000;corr.observe(samples,true,t);
            t+=250000;corr.observe(samples,true,t);
        }
        check(corr.evidence().size()==1&&corr.evidence()[0].primary==s2&&corr.evidence()[0].secondary==x1&&corr.evidence()[0].confirmed(),"reverse priority analog correlation");
        samples[0].key.connection.epoch=2;t+=1000;corr.observe(samples,true,t);
        check(corr.evidence().empty(),"even same native ID new epoch erases evidence");
        samples.push_back(samples[0]);t+=1000;corr.observe(samples,true,t);
        check(corr.evidence().empty(),"duplicate native key rejected");
    }
    for(auto mode:{CorrelationMode::observe,CorrelationMode::adaptive}){
        Fixture x,s;x.add(1,false);x.add(2,false);s.add(11,true);s.add(12,true);
        HybridConfig cfg;cfg.correlation=mode;cfg.pairedOwner=mode==CorrelationMode::adaptive?PairedOwner::capabilities:PairedOwner::primary;
        HybridBackend h(x,s,cfg);
        std::uint64_t t=1000;
        auto f=h.pollAt(t);check(f.complete&&f.controllers.size()==2,"initial conservative");
        auto old=f.controllers[0].connection;
        for(auto b:{A,B,X,Y}){
            t+=400000;x.set(1,button(b),t);h.pollAt(t);
            t+=33000;s.set(12,button(b),t);h.pollAt(t);
            t+=250000;f=h.pollAt(t);
            check(f.controllers.size()==2,"no duplicate during evidence acquisition");
        }
        check(h.correlation().evidence().size()==1&&h.correlation().evidence()[0].confirmed(),"mixed engine correlation");
        check(h.status().adaptiveCount==0,"no switch while held");
        t+=400000;x.set(1,{},t);h.pollAt(t);
        t+=33000;s.set(12,{},t);h.pollAt(t);
        t+=250000;
        if(mode==CorrelationMode::adaptive)s.stopOK=false;
        f=h.pollAt(t);
        if(mode==CorrelationMode::observe){
            check(f.complete&&h.status().adaptiveCount==0&&h.latest(old).has_value(),"observe never routes differently");
            continue;
        }
        check(!f.complete&&h.status().stopPending,"failed stop blocks new publication");const auto count=x.outputs+s.outputs;
        h.output(old,{1,2,0,0},250);check(x.outputs+s.outputs==count,"failed stop blocks stale start");
        s.stopOK=true;t+=1000;f=h.pollAt(t);
        check(f.complete&&f.controllers.size()==2&&h.status().adaptiveCount==1,"mixed owner committed after stop");
        check(!h.latest(old),"old generation revoked");
        Connection secondary{},primary{};
        for(const auto& c:f.controllers){if(hybridXInput(c.connection.id))primary=c.connection;else secondary=c.connection;}
        check(primary.id&&secondary.id,"one XInput and one SDL owner");
        h.output(secondary,{1,2,3,4},250);check(s.outputs==1&&x.outputs==0,"SDL owns rumble");
        h.output(primary,{1,2,0,0},250);check(s.outputs==1&&x.outputs==1,"XInput owns independent rumble");
        s.complete=false;t+=1000;f=h.pollAt(t);
        check(f.complete&&f.controllers.size()==2&&h.status().adaptiveCount==0&&!h.latest(secondary),"incomplete secondary reverts and rejects old lease");
        for(const auto& c:f.controllers)check(hybridXInput(c.connection.id),"only primary restored");
        s.complete=true;t+=1000;f=h.pollAt(t);
        check(f.complete&&h.status().adaptiveCount==0,"no automatic reuse of invalid evidence");
    }
    {
        Fixture x,s;x.add(1,false);s.add(9,true);
        HybridConfig cfg;cfg.correlation=CorrelationMode::adaptive;cfg.pairedOwner=PairedOwner::secondary;
        HybridBackend h(x,s,cfg);std::uint64_t t=10;h.pollAt(t);
        const auto learn=[&]{
            for(auto b:{A,B,X,Y}){
                t+=420000;x.set(1,button(b),t);h.pollAt(t);
                t+=33000;s.set(9,button(b),t);h.pollAt(t);t+=250000;h.pollAt(t);
            }
            t+=400000;x.set(1,{},t);h.pollAt(t);t+=33000;s.set(9,{},t);h.pollAt(t);t+=250000;return h.pollAt(t);
        };
        auto f=learn();check(f.complete&&f.controllers.size()==1&&h.status().adaptiveCount==1,"explicit secondary preference transfers");
        auto old=f.controllers[0].connection;
        t+=400000;x.set(1,button(Up),t);h.pollAt(t);t+=250000;f=h.pollAt(t);
        check(f.complete&&h.status().adaptiveCount==0&&f.controllers.size()==1&&!h.latest(old)&&hybridXInput(f.controllers[0].connection.id),"contradictory inputs revoke live transfer");
        t+=1000;x.set(1,{},t);h.pollAt(t);t+=300000;h.pollAt(t);
        f=learn();check(f.complete&&h.status().adaptiveCount==1&&f.controllers.size()==1&&f.controllers[0].connection.epoch!=old.epoch,"explicit requalification earns fresh generation");
        old=f.controllers[0].connection;
        x.remove(1);t+=1000;f=h.pollAt(t);
        check(f.complete&&f.controllers.empty()&&!h.latest(old),"lost primary never promotes orphan secondary");
    }
    // Long deterministic stress of fully ambiguous and independently
    // changing signals; only primary inventory exposed in Observe.
    {
        Fixture x,s;for(unsigned i=1;i<=4;++i){x.add(i,false);s.add(i,true);}
        HybridBackend h(x,s,{});std::uint64_t t=1;
        for(unsigned i=0;i<1500;++i){
            t+=10000;for(unsigned j=1;j<=4;++j){
                x.set(j,button(i%2?A:B),t);s.set(j,button(i%2?A:B),t);
            }
            auto f=h.pollAt(t);check(f.complete&&f.controllers.size()==4&&h.status().adaptiveCount==0,"stress no duplicates");
        }
        check(h.correlation().evidence().empty(),"stress ambiguity never confirms");
    }
    std::cout<<checks<<" correlation / adaptive route / stress checks PASS\n";
}
