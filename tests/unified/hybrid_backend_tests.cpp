#include "../../unified/hybrid_backend.hpp"
#include <cstdlib>
#include <iostream>
using namespace unified;
namespace {
unsigned checks=0;
void check(bool v,const char* why){++checks;if(!v){std::cerr<<"FAIL "<<why<<"\n";std::exit(1);}}
class Fixture final : public InputBackend {
public:
    Ledger ledger;
    std::vector<ControllerValue> inventory;
    bool complete=true,stopOK=true,outputOK=true;
    unsigned polls=0,stops=0,outputs=0;
    Connection lastOutput{};
    void add(std::uint32_t id,std::uint32_t buttons){
        check(ledger.connect(id),"fixture new generation");
        State state{};state.buttons=buttons;
        ledger.record(id,state,100);
        inventory.push_back({{id,ledger.epoch(id)},"identical pad",0x045e,0x028e,0,true,true});
    }
    void remove(std::uint32_t id){
        ledger.disconnect(id);
        inventory.erase(std::remove_if(inventory.begin(),inventory.end(),[&](const auto& c){return c.connection.id==id;}),inventory.end());
    }
    BackendBatch poll()override{++polls;BackendBatch result;result.complete=complete;result.controllers=inventory;return result;}
    std::optional<Snapshot> latest(Connection c)override{return ledger.accepts(c.id,c.epoch)?ledger.latest(c.id):std::nullopt;}
    RumbleResult output(Connection c,Motors,std::uint32_t)override{
        if(!ledger.accepts(c.id,c.epoch))return {};
        lastOutput=c;++outputs;return outputOK?RumbleResult{Output::ok,Output::ok}:RumbleResult{Output::error,Output::skipped};
    }
    bool stopOutputs() noexcept override{++stops;return stopOK;}
};
}
int main(){
    std::vector<std::uint32_t> ids;
    check(parseIds(L"1, 4294967295",ids)&&ids.size()==2,"IDs parsed");
    for(auto invalid:{L"1,1",L"0",L"4294967296",L"1,",L",1",L"-1",L"1,,2",L"1x"})
        check(!parseIds(invalid,ids),"invalid ID rejected");
    check(parseIds(L"none",ids)&&ids.empty(),"none");
    Fixture x,s;x.add(1,1);x.add(2,2);s.add(1,4);s.add(2,8);
    {
        HybridBackend h(x,s,{});InputSession input(h);
        auto f=input.poll();
        check(f.access==Access::ok&&f.batch.controllers.size()==2&&h.status().secondaryCount==2,"ambiguous models not duplicated");
        check(x.polls==1&&s.polls==1,"both polled");
        auto a=f.batch.controllers[0].connection,b=f.batch.controllers[1].connection;
        check(!(a==b)&&hybridXInput(a.id)&&hybridXInput(b.id),"identical primary devices kept");
        check(input.read(input.lease(b)).snapshot->state.buttons==2,"primary state");
        check(input.output(input.lease(a),{1,2,0,0},250).access==Access::ok&&x.outputs==1&&s.outputs==0,"one owner only");
        s.complete=false;check(input.poll().access==Access::ok,"incomplete hidden secondary does not interrupt primary");
        check(input.close()==Access::ok&&x.stops==1&&s.stops==1,"close both");
    }
    s.complete=true;
    for(auto primary:{Mode::xinput,Mode::sdl3}){
        HybridConfig cfg;cfg.primary=primary;
        auto& owner=primary==Mode::xinput?x:s;
        HybridBackend h(x,s,cfg);InputSession input(h);
        auto f=input.poll();auto a=input.lease(f.batch.controllers[0].connection);
        auto b=input.lease(f.batch.controllers[1].connection);
        owner.outputOK=false;owner.stopOK=false;
        check(input.output(a,{},0).access==Access::outputError,"hybrid failed stop surfaced");
        const auto writes=owner.outputs;
        check(input.output(b,{1,2,0,0},250).access==Access::outputError&&owner.outputs==writes,"hybrid same-frame start blocked");
        check(input.poll().access==Access::incomplete&&h.status().stopPending,"hybrid stop barrier persists on failure");
        check(input.read(b).access==Access::incomplete,"global barrier marks other lease incomplete");
        check(!h.partialLatest(b.connection,[&](Connection native){return owner.latest(native);}),"no partial publication during motor stop barrier");
        owner.stopOK=true;owner.outputOK=true;
        check(input.poll().access==Access::ok&&!h.status().stopPending,"hybrid stop barrier clears on success");
        check(input.read(b).access==Access::ok&&input.output(b,{1,2,0,0},250).access==Access::ok&&owner.outputs==writes+1,"hybrid read and start re-admitted");
        check(input.close()==Access::ok,"hybrid retry close");
    }
    {
        HybridConfig cfg;cfg.primary=Mode::sdl3;
        HybridBackend h(x,s,cfg);auto f=h.poll();
        check(f.complete&&f.controllers.size()==2&&!hybridXInput(f.controllers[0].connection.id),"reverse primary");
        check(h.latest(f.controllers[1].connection)->state.buttons==8,"SDL route");
    }
    {
        HybridConfig cfg;cfg.manual=true;cfg.excludePrimary={2};cfg.includeSecondary={2};
        HybridBackend h(x,s,cfg);InputSession input(h);
        auto f=input.poll();
        check(f.access==Access::ok&&f.batch.controllers.size()==2&&h.status().partition==Partition::active,"explicit mixed partition");
        auto a=f.batch.controllers[0].connection,b=f.batch.controllers[1].connection;
        check(a.epoch!=b.epoch&&a.id!=b.id&&hybridXInput(a.id)&&!hybridXInput(b.id),"global logical identities");
        check(input.read(input.lease(a)).snapshot->state.buttons==1&&input.read(input.lease(b)).snapshot->state.buttons==8,"independent values");
        auto old=input.lease(b);auto countX=x.outputs,countS=s.outputs;
        check(input.output(input.lease(a),{1,2,0,0},250).access==Access::ok&&x.outputs==countX+1&&s.outputs==countS,"X only");
        check(input.output(old,{1,2,3,4},250).access==Access::ok&&s.outputs==countS+1&&s.lastOutput.id==2,"SDL only exact native ID");
        s.stopOK=false;s.remove(2);
        auto pending=input.poll();
        check(pending.access==Access::incomplete&&h.status().partition==Partition::revoked&&h.status().stopPending,"topology revokes and stop failure blocks");
        check(input.output(old,{1,0,0,0},250).access==Access::incomplete,"no new start pending stop");
        s.stopOK=true;auto restored=input.poll();
        check(restored.access==Access::ok&&restored.batch.controllers.size()==2&&!h.status().stopPending,"primary restored after stop");
        check(input.read(old).access==Access::stale,"old secondary lease rejected");
        s.add(2,16);check(input.poll().access==Access::ok&&h.status().partition==Partition::revoked,"no automatic reactivation");
        check(input.close()==Access::ok,"mixed close");
    }
    {
        HybridConfig cfg;cfg.manual=true;cfg.includeSecondary={99};
        HybridBackend h(x,s,cfg);
        check(h.poll().controllers.size()==2&&h.status().partition==Partition::rejected,"unavailable ID never admitted");
    }
    {
        HybridConfig cfg;cfg.manual=true;cfg.excludePrimary={1};cfg.includeSecondary={1};
        HybridBackend h(x,s,cfg);check(h.poll().complete&&h.status().partition==Partition::active,"manual init");
        s.complete=false;check(h.poll().complete&&h.status().partition==Partition::revoked,"incomplete secondary revokes manual");
    }
    x.remove(1);x.remove(2);
    HybridBackend h(x,s,{});
    check(h.poll().controllers.empty()&&h.status().secondaryCount==2,"no guessing when primary empty");
    std::cout<<checks<<" hybrid partition / routing checks PASS\n";
}
