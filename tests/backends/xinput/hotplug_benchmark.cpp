// Compare the actual 1.3.0 implementation's modes in one process.
// No DLL injection, controller writes, timer-resolution changes or game input.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include "../../../tools/test_center/latency_metrics.h"
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <cstdlib>
#include <chrono>
#include <array>

namespace {
using Clock = std::chrono::steady_clock;
using Micros = std::chrono::duration<double, std::micro>;
using Millis = std::chrono::milliseconds;

struct alignas(64) Counts {
    std::array<std::atomic<unsigned>,4> slots{};
};
Counts foreground, background;
DWORD mainThread=0;
bool realBackend=false;
std::atomic<DWORD> packet{1};

DWORD WINAPI CountedPoll(DWORD slot, XINPUT_STATE* sample)
{
    assert(slot<4);
    auto& count=GetCurrentThreadId()==mainThread?foreground:background;
    count.slots[slot].fetch_add(1,std::memory_order_relaxed);
    if(realBackend)return XInputGetState(slot,sample);
    *sample={};
    if(slot!=0)return ERROR_DEVICE_NOT_CONNECTED;
    sample->dwPacketNumber=packet.load(std::memory_order_relaxed);
    sample->Gamepad.wButtons=(sample->dwPacketNumber&1)?XINPUT_GAMEPAD_A:0;
    return ERROR_SUCCESS;
}
DWORD WINAPI NoOutput(DWORD,XINPUT_VIBRATION*)
{
    assert(false && "benchmark must never write to controllers");
    return ERROR_ACCESS_DENIED;
}

struct CountsSnapshot {
    std::array<unsigned,4> fg{},bg{};
};
CountsSnapshot CaptureCounts()
{
    CountsSnapshot c;
    for(unsigned i=0;i<4;++i){
        c.fg[i]=foreground.slots[i].load(std::memory_order_relaxed);
        c.bg[i]=background.slots[i].load(std::memory_order_relaxed);
    }
    return c;
}
uint64_t Ticks(FILETIME t)
{
    ULARGE_INTEGER u{};
    u.LowPart=t.dwLowDateTime;u.HighPart=t.dwHighDateTime;
    return u.QuadPart;
}
uint64_t ProcessCpu()
{
    FILETIME creation{},exit{},kernel{},user{};
    if(!GetProcessTimes(GetCurrentProcess(),&creation,&exit,&kernel,&user)){
        std::fputs("GetProcessTimes failed\n",stderr);
        std::exit(1);
    }
    return Ticks(kernel)+Ticks(user);
}
struct Window {
    CountsSnapshot counts=CaptureCounts();
    uint64_t cpu=ProcessCpu();
    Clock::time_point start=Clock::now();
};
void Report(const char* label,const Window& before,
            const latency::Measurements* samples=nullptr)
{
    const auto end=Clock::now();
    const auto cpu=ProcessCpu();
    const auto after=CaptureCounts();
    const double seconds=std::chrono::duration<double>(end-before.start).count();
    const double cpuMs=double(cpu-before.cpu)/10000.0;
    unsigned fg[4]{},bg[4]{},fgTotal=0,bgTotal=0;
    for(unsigned i=0;i<4;++i){
        fg[i]=after.fg[i]-before.counts.fg[i];fgTotal+=fg[i];
        bg[i]=after.bg[i]-before.counts.bg[i];bgTotal+=bg[i];
    }
    std::printf("\n%s\n",label);
    std::printf("  wall=%.3f s  process CPU=%.3f ms  one-logical-core equivalent=%.4f %%\n",
        seconds,cpuMs,100*cpuMs/(1000*seconds));
    std::printf("  foreground=%u (%u/%u/%u/%u)  worker=%u (%u/%u/%u/%u)  worker polls/s=%.2f\n",
        fgTotal,fg[0],fg[1],fg[2],fg[3],bgTotal,bg[0],bg[1],bg[2],bg[3],bgTotal/seconds);
    if(samples){
        std::printf("  achieved reads/s=%.2f\n",(samples->success.size()+samples->unsuccessful.size())/seconds);
        latency::PrintDistribution("successful",samples->success);
        latency::PrintDistribution("unsuccessful",samples->unsuccessful);
        assert(!samples->success.empty() && samples->unsuccessful.empty());
    }
}

struct Subscription {
    std::atomic<IGameInputDevice*> device{nullptr};
};
void CALLBACK Record(GameInputCallbackToken,void* context,IGameInputDevice* d,
    uint64_t,GameInputDeviceStatus current,GameInputDeviceStatus)
{
    // Only the synchronous initial enumeration is used to select a device.
    // Later notifications do not mutate this pointer (all mock states fixed).
    // For real idle tests the callback context is null.
    if(context && (current & GameInputDeviceConnected)){
        IGameInputDevice* expected=nullptr;
        static_cast<Subscription*>(context)->device.compare_exchange_strong(expected,d);
    }
}
void CALLBACK Noop(GameInputCallbackToken,void*,IGameInputDevice*,uint64_t,
    GameInputDeviceStatus,GameInputDeviceStatus){}
GameInputCallbackToken Subscribe(GameInputEngine& input, bool enumerate, Subscription* c)
{
    GameInputCallbackToken token=0;
    assert(SUCCEEDED(input.RegisterDeviceCallback(nullptr,GameInputKindGamepad,
        GameInputDeviceConnected,enumerate?GameInputBlockingEnumeration:GameInputNoEnumeration,
        c,enumerate?Record:Noop,&token)) && token);
    return token;
}
bool Read(GameInputEngine& input,IGameInputDevice* device)
{
    IGameInputReading* r=nullptr;
    const auto hr=input.GetCurrentReading(GameInputKindGamepad,device,&r);
    bool ok=false;
    if(SUCCEEDED(hr)&&r){
        GameInputGamepadState state{};
        ok=r->GetGamepadState(&state) && r->GetSequenceNumber(GameInputKindGamepad)>0;
    }
    if(r)r->Release();
    return ok;
}
void Idle(const char* label, unsigned seconds)
{
    const Window before;
    std::this_thread::sleep_until(before.start+std::chrono::seconds(seconds));
    Report(label,before);
}
void Paced(const char* label,GameInputEngine& input,IGameInputDevice* device,unsigned seconds)
{
    // Keep the mock driver identical for every mode. Change the packet on
    // each foreground read. No catch-up bursts or spin loops.
    for(unsigned i=0;i<128;++i){++packet;assert(Read(input,device));}
    latency::Measurements samples;
    samples.success.reserve(seconds*250+16);
    samples.unsuccessful.reserve(seconds*250+16);
    const Window before;
    const auto end=before.start+std::chrono::seconds(seconds);
    while(Clock::now()<end){
        ++packet;
        const auto start=Clock::now();
        const bool ok=Read(input,device);
        const auto done=Clock::now();
        (ok?samples.success:samples.unsuccessful).push_back(Micros(done-start).count());
        const auto wake=(std::min)(end,done+Millis(4));
        std::this_thread::sleep_until(wake);
    }
    Report(label,before,&samples);
}
void Run(const char* label,bool multi,bool autonomous,bool actual,unsigned seconds)
{
    realBackend=actual;
    // Explicit owner: its monitor is joined before the next scenario.
    // The production opt-in DLL uses a pinned process-lifetime singleton.
    Subscription c;
    GameInputEngine input(multi,CountedPoll,NoOutput,GetTickCount64,autonomous,100);
    const auto token=Subscribe(input,!actual,actual?nullptr:&c);
    std::printf("\n=== %s | %s backend ===\n",label,actual?"real XInput (read-only)":"mock: 1 connected / 3 empty");
    Sleep(200); // settle initial enumeration and monitor startup
    Idle("Idle, subscription registered, no foreground reads",seconds);
    if(!actual){
        auto* device=c.device.load();
        assert(device);
        Paced("Paced filtered reads (target up to 250/s)",input,device,seconds);
        if(multi)Paced("Paced unfiltered reads (target up to 250/s)",input,nullptr,seconds);
    }
    input.StopCallback(token);
    const bool removed=input.UnregisterCallback(token,1000000);
    assert(removed==multi);
    Sleep(250); // exclude any last in-flight scan
    Idle("Idle, after cancellation",seconds);
}
}

int wmain(int argc,wchar_t** argv)
{
    unsigned seconds=5;
    if(argc==3 && std::wcscmp(argv[1],L"--seconds")==0){
        wchar_t* end=nullptr;
        const auto n=std::wcstoul(argv[2],&end,10);
        if(!end || *end || n<1 || n>60)return 2;
        seconds=static_cast<unsigned>(n);
    }else if(argc!=1){
        std::fputs("Usage: hotplug_benchmark.exe [--seconds 1..60]\n",stderr);
        return 2;
    }
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    mainThread=GetCurrentThreadId();
    for(unsigned i=0;i<4;++i){foreground.slots[i].store(0);background.slots[i].store(0);}
    std::puts("GameInput2XInput hotplug benchmark: three modes in the same process.");
    std::puts("CPU = process kernel+user time (not only the monitor), normalized to one logical core.");
    std::puts("Counters instrument the backend; timing includes counter overhead and OS scheduling.");
    std::puts("Small CPU values can be below timer/accounting granularity; no hard performance threshold.");
    std::puts("Real XInput phases are idle read-only scans, hardware not required. No physical input lag measured.");
    Run("Legacy",false,false,false,seconds);
    Run("Multi call-driven",true,false,false,seconds);
    Run("Multi autonomous",true,true,false,seconds);
    Run("Legacy",false,false,true,seconds);
    Run("Multi call-driven",true,false,true,seconds);
    Run("Multi autonomous",true,true,true,seconds);
    std::puts("\nAll benchmark correctness checks passed.");
    return 0;
}
