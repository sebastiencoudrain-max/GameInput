#include "backend_contract.hpp"
#include <cstdlib>
#include <iostream>

using namespace gi_sdl;
namespace {
unsigned checks=0;
void check(bool value,const char* why) {
    ++checks;if(!value){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}
}
class Fake final : public InputBackend {
public:
    Ledger ledger;
    bool complete=true,stopOk=true,failOutput=false;
    unsigned polls=0,reads=0,outputs=0,stops=0;
    Connection target{};
    Motors last{};std::uint32_t duration{};
    BackendBatch poll()override {
        ++polls;
        BackendBatch b;b.complete=complete;return b;
    }
    std::optional<Snapshot> latest(Connection c)override {
        ++reads;
        return ledger.accepts(c.id,c.epoch)?ledger.latest(c.id):std::nullopt;
    }
    RumbleResult output(Connection c,Motors m,std::uint32_t ms)override {
        ++outputs;target=c;last=m;duration=ms;
        return {failOutput?Output::error:Output::ok,Output::unsupported};
    }
    bool stopOutputs()noexcept override{++stops;return stopOk;}
};
}
int main() {
    Fake f;
    check(f.ledger.connect(1)&&f.ledger.connect(2),"two devices");
    const Connection a{1,f.ledger.epoch(1)},b{2,f.ledger.epoch(2)};
    State pressed{};pressed.buttons=A;
    f.ledger.record(1,pressed,1);f.ledger.record(2,{},2);
    InputSession s(f);
    const auto la=s.lease(a),lb=s.lease(b);
    check(s.read(la).access==Access::incomplete,"unpolled cached value explicitly incomplete");
    check(s.output(la,motors(.2f,0,0,0),100).access==Access::incomplete&&f.outputs==0,
          "no nonzero output before complete poll");
    check(s.poll().access==Access::ok&&f.polls==1,"owner poll");
    const auto retained=s.read(la);check(retained.snapshot&&retained.snapshot->state.buttons==A,"read by lease");
    check(s.read(lb).snapshot->state.buttons==0,"separate device");
    f.ledger.record(1,{},3);
    check(retained.snapshot->state.buttons==A&&s.read(la).snapshot->state.buttons==0,"immutable value");
    auto out=s.output(la,motors(.1f,.2f,.3f,.4f),5000);
    check(out.access==Access::ok&&out.result.main==Output::ok&&out.result.trigger==Output::unsupported,
          "preserve independent capabilities");
    check(f.target==a&&f.duration==1000&&f.last.left==19661,"bounded explicit routing");
    check(s.output(lb,motors(1,1,1,1),0).access==Access::ok&&f.target==b&&
          f.last.low==0&&f.last.high==0&&f.last.left==0&&f.last.right==0,"duration zero commands stop");
    f.complete=false;check(s.poll().access==Access::incomplete,"partial scan");
    check(s.read(la).access==Access::incomplete&&s.read(la).snapshot.has_value(),"retain partial read");
    const auto n=f.outputs;
    check(s.output(la,motors(.1f,0,0,0),100).access==Access::incomplete&&f.outputs==n,"block start");
    check(s.output(la,{},0).access==Access::ok&&f.outputs==n+1,"allow explicit stop");
    f.complete=true;s.poll();f.failOutput=true;
    check(s.output(la,motors(.1f,0,0,0),100).access==Access::outputError,"output error surfaced");
    f.failOutput=false;
    f.ledger.disconnect(1);f.ledger.connect(1);f.ledger.record(1,{},4);
    check(s.read(la).access==Access::stale&&!s.read(la).snapshot,"reconnect rejects old generation");
    check(s.output(la,motors(.1f,0,0,0),100).access==Access::stale,"stale output rejected");
    const auto fresh=s.lease({1,f.ledger.epoch(1)});
    check(s.read(fresh).access==Access::ok&&s.read(fresh).snapshot->sequence==1,"reconnect fresh sequence");
    Fake other;other.ledger.connect(1);other.ledger.record(1,{},1);
    InputSession another(other);another.poll();
    check(another.read(la).access==Access::stale&&other.reads==0,"foreign session lease rejected");
    const auto counts=f.polls+f.reads+f.outputs+f.stops;
    bool rejected=false;
    std::thread foreign([&]{
        rejected=s.poll().access==Access::wrongThread&&s.read(fresh).access==Access::wrongThread&&
            s.output(fresh,motors(.1f,0,0,0),10).access==Access::wrongThread&&s.close()==Access::wrongThread;
    });
    foreign.join();
    check(rejected&&counts==f.polls+f.reads+f.outputs+f.stops,"foreign thread rejected before backend");
    check(s.close()==Access::ok&&f.stops==1,"explicit close stops only owned outputs");
    check(s.close()==Access::closed&&s.poll().access==Access::closed&&s.read(fresh).access==Access::closed&&
          s.output(fresh,{},0).access==Access::closed&&f.stops==1,"closed is final and idempotent");
    other.stopOk=false;
    check(another.close()==Access::outputError&&other.stops==1,"stop failure propagated");
    std::cout<<checks<<" backend contract checks passed\n";
}
