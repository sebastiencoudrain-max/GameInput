#pragma once
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <future>
// Independent SDK probes use the public callback ABI, not registry internals.
struct CallbackGate {
    std::promise<std::uint64_t> entered;
    std::promise<void> release;
    std::shared_future<void> resume=release.get_future().share();
    std::atomic<unsigned> calls{0};
    void arrive(std::uint64_t token){
        if(++calls==1){entered.set_value(token);resume.wait();}
    }
};
template<class Register,class CancelFirst,class Unregister>
bool verifyCallbackBarrier(Register reg,CancelFirst cancel,Unregister unreg){
    using namespace std::chrono_literals;
    CallbackGate gate;auto entered=gate.entered.get_future();
    std::uint64_t registered=0;
    auto registration=std::async(std::launch::async,[&]{return reg(gate,registered);});
    if(entered.wait_for(5s)!=std::future_status::ready){
        std::fputs("Callback did not enter\n",stderr);std::exit(1);
    }
    const auto token=entered.get();
    const bool cancelOk=cancel(token);
    std::promise<void> started;auto ready=started.get_future();
    auto waiter=std::async(std::launch::async,[&]{started.set_value();return unreg(token);});
    ready.wait();
    const bool stayed=waiter.wait_for(1200ms)==std::future_status::timeout;
    gate.release.set_value();
    const bool removed=waiter.get();
    const bool registeredOk=registration.get();
    return token&&registeredOk&&registered==token&&cancelOk&&stayed&&removed&&gate.calls==1&&!unreg(token);
}
