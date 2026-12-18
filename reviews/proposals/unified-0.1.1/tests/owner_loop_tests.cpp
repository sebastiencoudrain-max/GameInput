// PROPOSITION 0.1.1 — destination prévue : tests/unified/owner_loop_tests.cpp
// Teste SOUS TSAN la mailbox réelle du worker, le snapshot épinglé
// backends/sdl3/sdl3_poc/owner_loop.hpp, sans le modifier.
#include "../backends/sdl3/sdl3_poc/owner_loop.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"owner loop FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(false)
using namespace gi_sdl;
using namespace std::chrono_literals;

int main(){
    {   // Initialiseur en échec : pas de démarrage, invoke refusé.
        OwnerLoop<4> loop;
        CHECK(!loop.start(8ms,[]{return false;},[]{},[]{}));
        CHECK(loop.invoke([]{return 1;}).status==DispatchStatus::closed);
    }
    {   // Appels concurrents : chaque tâche exécutée une fois, sur le propriétaire.
        OwnerLoop<128> loop;
        std::atomic<unsigned> ticks{0},finished{0};
        unsigned counter=0; // seulement touché par le propriétaire
        CHECK(loop.start(1ms,[]{return true;},[&]{++ticks;},[&]{++finished;}));
        std::vector<std::thread> callers;
        std::atomic<unsigned> ok{0},full{0};
        for(unsigned t=0;t<8;++t)callers.emplace_back([&]{
            for(unsigned i=0;i<2000;++i){
                const auto r=loop.invoke([&]{CHECK(loop.owns());return ++counter;});
                (r.status==DispatchStatus::ok?ok:full)++;
            }
        });
        for(auto& c:callers)c.join();
        // Réentrance : invoke depuis le propriétaire s'exécute directement.
        CHECK(loop.invoke([&]{return loop.invoke([]{return 5;}).value;}).value==5);
        const unsigned seen=loop.invoke([&]{return counter;}).value;
        CHECK(seen==ok.load());
        CHECK(loop.stop());
        CHECK(finished==1);
        CHECK(loop.invoke([]{return 1;}).status==DispatchStatus::closed);
    }
    {   // Exception d'une tâche : remontée à l'appelant, la boucle continue.
        OwnerLoop<4> loop;
        CHECK(loop.start(5ms,[]{return true;},[]{},[]{}));
        bool thrown=false;
        try{loop.invoke([]()->int{throw std::runtime_error("x");});}catch(const std::runtime_error&){thrown=true;}
        CHECK(thrown);
        CHECK(loop.invoke([]{return 3;}).value==3);
        CHECK(loop.stop());
    }
    {   // Mailbox pleine et waitForRoom débloqué par stop : jamais de tâche orpheline.
        OwnerLoop<1> loop;
        std::atomic<bool> release{false},entered{false};
        CHECK(loop.start(5ms,[]{return true;},[]{},[]{}));
        std::thread blocker([&]{loop.invoke([&]{entered=true;while(!release)std::this_thread::sleep_for(1ms);return 0;});});
        while(!entered)std::this_thread::sleep_for(1ms);
        std::atomic<int> queuedResult{-1};
        std::thread queued([&]{auto r=loop.invoke([]{return 7;});queuedResult=r.status==DispatchStatus::ok?r.value:-2;});
        std::this_thread::sleep_for(20ms);
        const auto refused=loop.invoke([]{return 8;});
        CHECK(refused.status==DispatchStatus::full);
        std::atomic<int> waiter{-1};
        std::thread room([&]{auto r=loop.invoke([]{return 9;},true);waiter=r.status==DispatchStatus::closed?0:r.value;});
        std::thread stopper([&]{std::this_thread::sleep_for(20ms);loop.stop();});
        std::this_thread::sleep_for(40ms);
        release=true;
        blocker.join();queued.join();room.join();stopper.join();
        CHECK(queuedResult==7);              // tâche acceptée avant stop : exécutée
        CHECK(waiter==0||waiter==9);          // soit refusée (closed), soit exécutée, jamais perdue
    }
    std::puts("owner loop tests OK");
}
