// Exercise the actual portable publication and selection primitives.
#include "../../unified/published_state.hpp"
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"published state FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)

using namespace gi_sdl;
using namespace unified;

struct FakeDevice {std::uint64_t epoch;};
struct FakeReading {
    std::shared_ptr<FakeDevice> device; // la lecture garde son périphérique vivant (Reading::device_.AddRef)
    Snapshot value;
    std::uint64_t lastConfirmed;
    const Snapshot& snapshot()const noexcept{return value;}
    bool permitsTemporal(std::uint64_t t)const noexcept{return t<=lastConfirmed;}
};
using DevicePtr=std::shared_ptr<FakeDevice>;
using ReadingPtr=std::shared_ptr<FakeReading>;
struct Extra {std::map<std::uint64_t,std::uint64_t> pending;}; // représente pendingMotors/credits
using Published=PublishedState<DevicePtr,ReadingPtr,Extra>;
using Data=Published::Data;

// Valeurs HRESULT réelles, mais en entiers portables.
constexpr std::int32_t okHr=0,failHr=static_cast<std::int32_t>(0x80004005u),
    disconnectedHr=static_cast<std::int32_t>(0x838A0001u),notFoundHr=static_cast<std::int32_t>(0x838A0002u),
    readingNotFoundHr=static_cast<std::int32_t>(0x838A0003u),tooOldHr=static_cast<std::int32_t>(0x838A0004u);
constexpr ReadStatus status{disconnectedHr,readingNotFoundHr,tooOldHr,notFoundHr,disconnectedHr,failHr};

const FakeDevice* deviceOf(const ReadingPtr& r)noexcept{return r->device.get();}
const FakeReading* identity(const ReadingPtr& r)noexcept{return r.get();}

// Publication propriétaire : même ordre que Runtime::refresh 0.1.0 (l. 541-600).
struct Owner {
    Published& state;Ledger ledger{};std::uint64_t clock=1000;
    explicit Owner(Published& s):state(s){}
    void connect(std::uint32_t id){
        CHECK(ledger.connect(id));
        const auto epoch=ledger.epoch(id);
        state.locked([&](Data& d){d.devices.emplace(epoch,std::make_shared<FakeDevice>(FakeDevice{epoch}));return 0;});
    }
    void disconnect(std::uint32_t id){
        const auto epoch=ledger.epoch(id);CHECK(ledger.disconnect(id));
        state.locked([&](Data& d){d.devices.erase(epoch);d.latest.erase(epoch);d.extra.pending.erase(epoch);
            d.readable.erase(std::remove(d.readable.begin(),d.readable.end(),epoch),d.readable.end());return 0;});
    }
    void frame(std::uint32_t id,std::uint16_t buttons){
        ++clock;
        gi_sdl::State s{};s.buttons=buttons;
        const auto sample=ledger.record(id,s,clock);
        state.locked([&](Data& d){
            d.readable.clear();
            for(const auto& item:d.devices)d.readable.push_back(item.first);
            if(sample){
                auto r=std::make_shared<FakeReading>(FakeReading{d.devices.at(sample->epoch),*sample,clock});
                d.latest[sample->epoch]=r;d.history.append(*sample,r);
            }
            state.markFrame(clock);return 0;
        });
    }
};

void functional(){
    Published state;Owner owner{state};
    auto now=[&]{return owner.clock;};
    // Aucune trame publiée : périmé, compté comme en 0.1.0.
    CHECK(state.read(status,now,[](Data&){return okHr;})==failHr);
    CHECK(state.counters.staleFrame==1&&state.counters.errors==1);
    owner.connect(1);owner.connect(2);
    owner.frame(1,1);owner.frame(2,1);owner.frame(1,2);
    const auto e1=owner.ledger.epoch(1),e2=owner.ledger.epoch(2);
    // Classement des résultats.
    CHECK(state.read(status,now,[](Data&){return okHr;})==okHr&&state.counters.reads==1);
    state.read(status,now,[](Data&){return readingNotFoundHr;});CHECK(state.counters.noReading==1);
    state.read(status,now,[](Data&){return tooOldHr;});CHECK(state.counters.oldReference==1);
    state.read(status,now,[](Data&){return notFoundHr;});
    state.read(status,now,[](Data&){return disconnectedHr;});CHECK(state.counters.missingDevice==2);
    state.read(status,now,[](Data&){return static_cast<std::int32_t>(0x80070057u);});CHECK(state.counters.other==1);
    CHECK(state.counters.errors==1+4);
    // Fraîcheur : 500 ms exactement acceptée, au-delà refusée.
    const auto saved=owner.clock;owner.clock+=Published::staleUs;
    CHECK(state.read(status,now,[](Data&){return okHr;})==okHr);
    owner.clock+=1;CHECK(state.read(status,now,[](Data&){return okHr;})==failHr);
    owner.clock=saved;
    // Sélection courante : plus grand ordre parmi les lisibles, filtre d'époque.
    state.read(status,now,[&](Data& d){
        const auto* any=selectCurrent(d,0);CHECK(any&&(*any)->value.epoch==e1&&(*any)->value.sequence==2);
        const auto* two=selectCurrent(d,e2);CHECK(two&&(*two)->value.epoch==e2);
        d.readable.erase(std::remove(d.readable.begin(),d.readable.end(),e1),d.readable.end());
        const auto* fallback=selectCurrent(d,0);CHECK(fallback&&(*fallback)->value.epoch==e2);
        CHECK(!selectCurrent(d,e1));
        return okHr;});
    // Identité d'époque : présent, seulement historique, inconnu, nul.
    ReadingPtr held;DevicePtr gone;
    state.read(status,now,[&](Data& d){held=d.latest.at(e2);gone=d.devices.at(e2);return okHr;});
    owner.disconnect(2);
    state.read(status,now,[&](Data& d){
        CHECK(epochFor(d,static_cast<const FakeDevice*>(nullptr),true,deviceOf)==0);
        CHECK(epochFor(d,gone.get(),false,deviceOf)==unknownEpoch);
        CHECK(epochFor(d,gone.get(),true,deviceOf)==e2);
        FakeDevice stranger{99};CHECK(epochFor(d,&stranger,true,deviceOf)==unknownEpoch);
        // Adjacent depuis une génération retirée : rien d'inventé, compteur seulement si demandé.
        const auto r=selectAdjacent(d,held.get(),e2,true,false,identity);
        CHECK(r.reason==AdjacentReason::retained_end);
        CHECK(d.nextCounts[static_cast<std::size_t>(AdjacentReason::retained_end)]==0);
        selectAdjacent(d,held.get(),e2,true,true,identity);
        CHECK(d.nextCounts[static_cast<std::size_t>(AdjacentReason::retained_end)]==1);
        const auto back=selectAdjacent(d,held.get(),0,false,true,identity);
        CHECK(back.value&&(*back.value)->value.epoch==e1);
        // Temporel : jamais au-delà de la dernière observation confirmée.
        CHECK(selectTemporal(d,held->lastConfirmed,e2));
        CHECK(!selectTemporal(d,held->lastConfirmed+1,e2));
        return okHr;});
    // Éviction : la référence conservée reste valide mais devient trop ancienne.
    for(unsigned i=0;i<600;++i)owner.frame(1,static_cast<std::uint16_t>(i&1?4:8));
    state.read(status,now,[&](Data& d){
        CHECK(d.history.entries().size()==512);
        CHECK(selectAdjacent(d,held.get(),e2,true,true,identity).reason==AdjacentReason::unknown_reference);
        return okHr;});
    CHECK(held->value.epoch==e2&&held->device==gone); // aucun accès libéré
    // Fermeture : plus aucune lecture, compteurs inchangés.
    const auto reads=state.counters.reads.load();
    state.close();
    CHECK(state.read(status,now,[](Data&){return okHr;})==disconnectedHr&&state.counters.reads==reads);
}

void stress(){
    Published state;Owner owner{state};
    std::atomic<std::uint64_t> clock{1000};
    owner.connect(1);owner.connect(2);owner.frame(1,1);owner.frame(2,1);
    clock=owner.clock;
    // Fixed rounds ensure readers contend with publication/reporting without
    // an unbounded reader loop starving the owner under slower sanitizers.
    constexpr unsigned rounds=128, readsPerRound=16, writersPerRound=32;
    std::atomic<unsigned> phase{0},completed{0};
    std::atomic<bool> closedReady{false};
    std::atomic<std::uint64_t> served{0},refused{0};
    auto now=[&]{return clock.load();};
    const auto await=[&](auto predicate){
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
        while(!predicate()&&std::chrono::steady_clock::now()<deadline)
            std::this_thread::sleep_for(std::chrono::microseconds(50));
        CHECK(predicate());
    };
    std::vector<std::thread> readers;
    for(unsigned t=0;t<4;++t)readers.emplace_back([&,t]{
        ReadingPtr reference;
        auto readOnce=[&]{
            const auto hr=state.read(status,now,[&](Data& d)->std::int32_t{
                const auto* current=selectCurrent(d,0);
                if(!current)return readingNotFoundHr;
                if(reference){
                    const auto epoch=epochFor(d,reference->device.get(),true,deviceOf);
                    if(epoch!=unknownEpoch)selectAdjacent(d,reference.get(),t%2?epoch:0,t<2,true,identity);
                    selectTemporal(d,reference->value.timestamp,reference->value.epoch);
                }
                reference=*current;
                if(t==3)d.extra.pending[reference->value.epoch]=reference->value.order;
                return okHr;
            });
            if(reference&&reference->value.order==0)std::abort();
            if(hr>=0)++served;
        };
        for(unsigned round=1;round<=rounds+1;++round){
            await([&]{return phase.load()>=round;});
            for(unsigned i=0;i<readsPerRound;++i)readOnce();
            ++completed;
        }
        await([&]{return closedReady.load();});
        // Each reader explicitly proves rejection after close, not merely a
        // stale/no-reading result earlier in the contention test.
        CHECK(state.read(status,now,[](Data&){return okHr;})==disconnectedHr);
        ++refused;
    });
    for(unsigned round=1;round<=rounds;++round){
        phase=round;
        for(unsigned j=0;j<writersPerRound;++j){
            const unsigned i=(round-1)*writersPerRound+j;
            if(i%97==0){owner.disconnect(2);owner.connect(2);}
            clock=owner.clock+1;
            owner.frame(i%3?1:2,static_cast<std::uint16_t>(i&0xff));
            if(i%16==0){
                const auto view=state.ownerView();
                std::size_t retained=0;
                for(const auto& item:view.latest)
                    retained+=std::count_if(view.history.entries().begin(),view.history.entries().end(),
                        [&](const auto& e){return e.snapshot.epoch==item.first;});
                CHECK(retained<=512);
            }
            if(i%50==0){Extra drained;state.locked([&](Data& d){drained.pending.swap(d.extra.pending);return 0;});}
        }
        await([&]{return completed.load()==round*4;});
    }
    CHECK(served>0);
    phase=rounds+1;
    state.close();
    state.locked([](Data& d){d.latest.clear();d.readable.clear();d.history.clear();d.devices.clear();d.extra.pending.clear();return 0;});
    closedReady=true;
    for(auto& r:readers)r.join();
    CHECK(completed==(rounds+1)*4&&refused==4);
    CHECK(state.read(status,now,[](Data&){return okHr;})==disconnectedHr);
}

int main(){
    functional();
    stress();
    std::puts("published state tests OK");
}
