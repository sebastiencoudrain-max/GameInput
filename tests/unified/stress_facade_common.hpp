#pragma once
#include <windows.h>
#include <atomic>
#include <thread>
#include <chrono>
#include <initializer_list>
#include <array>
#include <cstdint>
struct StressShared {
    HRESULT disconnected,notFound,tooOld,deviceNotFound;
    std::atomic<bool> go{false},closingDone{false},failed{false};
    std::atomic<unsigned> ready{0},postClose{0};
    std::atomic<unsigned long long> v0Reads{0},v1Reads{0};
    static constexpr std::array<unsigned,11> upperUs{{1,2,5,10,20,50,100,250,500,1000,5000}};
    std::array<std::atomic<unsigned long long>,12> durations{};
    StressShared(HRESULT closed,HRESULT noReading,HRESULT old,HRESULT missing):disconnected(closed),notFound(noReading),tooOld(old),deviceNotFound(missing){
        for(auto& bin:durations)bin.store(0,std::memory_order_relaxed);
    }
    void measure(std::uint64_t elapsedUs)noexcept{
        std::size_t bin=0;while(bin<upperUs.size()&&elapsedUs>upperUs[bin])++bin;
        durations[bin].fetch_add(1,std::memory_order_relaxed);
    }
    unsigned percentile(unsigned pct)const noexcept{
        unsigned long long total=0;for(const auto& bin:durations)total+=bin.load(std::memory_order_relaxed);
        if(!total)return 0;
        const auto target=(total*pct+99u)/100u;
        unsigned long long sum=0;for(std::size_t i=0;i<durations.size();++i){sum+=durations[i].load(std::memory_order_relaxed);if(sum>=target)return i<upperUs.size()?upperUs[i]:5001u;}
        return 0;
    }
    bool allowed(HRESULT hr)const noexcept {return hr==S_OK||hr==disconnected||hr==notFound||hr==tooOld||hr==deviceNotFound||hr==E_FAIL;}
};
// Keep a real SDK reading reference while the owner changes generations.
// A successful return must own an object; every failed return must null it.
template<class Reading,class Result> bool checkResult(StressShared& shared,HRESULT hr,Reading* reading,Result& state){
    const bool ok=shared.allowed(hr)&&((hr==S_OK)==(reading!=nullptr))&&(!reading||reading->GetGamepadState(&state));
    if(!ok)shared.failed=true;
    return ok;
}
template<class Input,class Reading,class State,class Kind,class OnReading>
void stressReader(Input* input,Kind gamepad,StressShared& shared,std::atomic<unsigned long long>& successes,OnReading onReading){
    ++shared.ready;
    while(!shared.go)std::this_thread::sleep_for(std::chrono::milliseconds(1));
    Reading* retained=nullptr;unsigned iteration=0;
    while(!shared.closingDone&&!shared.failed){
        Reading* current=nullptr;State state{};
        const auto start=std::chrono::steady_clock::now();
        auto hr=input->GetCurrentReading(gamepad,nullptr,&current);
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-start).count();
        shared.measure(elapsed>=0?static_cast<std::uint64_t>(elapsed):0);
        checkResult(shared,hr,current,state);
        if(current&&hr==S_OK){
            ++successes;
            if((iteration++%16u)==0)onReading(current,shared);
            if(retained){
                for(bool next:{true,false}){
                    Reading* adjacent=nullptr;
                    hr=next?input->GetNextReading(retained,gamepad,nullptr,&adjacent):input->GetPreviousReading(retained,gamepad,nullptr,&adjacent);
                    checkResult(shared,hr,adjacent,state);if(adjacent)adjacent->Release();
                }
                retained->Release();
            }
            retained=current;
        }else if(current)current->Release();
        // Bounded demand across the 8-second fixture; do not starve owner.
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    // Only check after shutdown has returned; admitted in-flight reads may finish.
    if(shared.closingDone){
        Reading* out=nullptr;const auto hr=input->GetCurrentReading(gamepad,nullptr,&out);
        if(hr==shared.disconnected&&!out)++shared.postClose;else shared.failed=true;
        if(out)out->Release();
        if(retained){State state{};if(!retained->GetGamepadState(&state)||!retained->GetTimestamp())shared.failed=true;}
    }
    if(retained)retained->Release();
}
// 1.1 dispatcher contract, shared by the v0 and v1 SDK translation units.
// No queued work: Dispatch returns false whatever the quota; the wait handle
// is a valid, caller-owned, never-signaled event; null outputs are rejected.
template<class Input,class Dispatcher> bool checkDispatcher(Input* input){
    if(input->CreateDispatcher(nullptr)!=E_POINTER)return false;
    Dispatcher* dispatcher=nullptr;
    if(input->CreateDispatcher(&dispatcher)!=S_OK||!dispatcher)return false;
    bool ok=!dispatcher->Dispatch(0)&&!dispatcher->Dispatch(1000)&&!dispatcher->Dispatch(UINT64_MAX);
    ok=ok&&dispatcher->OpenWaitHandle(nullptr)==E_POINTER;
    HANDLE first=nullptr,second=nullptr;
    ok=ok&&dispatcher->OpenWaitHandle(&first)==S_OK&&first&&dispatcher->OpenWaitHandle(&second)==S_OK&&second&&first!=second;
    if(first){ok=ok&&WaitForSingleObject(first,0)==WAIT_TIMEOUT;CloseHandle(first);}
    // The second duplicate stays usable after the dispatcher is released.
    IUnknown* unknown=nullptr;Dispatcher* again=nullptr;
    ok=ok&&dispatcher->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&unknown))==S_OK&&unknown;
    ok=ok&&dispatcher->QueryInterface(__uuidof(Dispatcher),reinterpret_cast<void**>(&again))==S_OK&&again==dispatcher;
    if(again)again->Release();
    if(unknown)unknown->Release();
    ok=ok&&dispatcher->Release()==0;
    if(second){ok=ok&&WaitForSingleObject(second,0)==WAIT_TIMEOUT;CloseHandle(second);}
    return ok;
}
void StressV1(IUnknown* base,StressShared& shared);
