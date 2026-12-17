// Production ABI and registry; no new DLL exports.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <thread>
#include <cstdio>

namespace {
DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* state)
{
    assert(slot < 4);
    *state = {};
    state->dwPacketNumber = 1;
    return ERROR_SUCCESS;
}
DWORD WINAPI Output(DWORD, XINPUT_VIBRATION*) { assert(false); return ERROR_GEN_FAILURE; }

struct Context
{
    GameInputEngine* input = nullptr;
    unsigned calls = 0;
    GameInputCallbackToken token = 0;
    IGameInputDevice* device = nullptr;
    bool stopSelf = false;
    bool unregisterSelf = false;
    bool selfResult = true;
};

void CALLBACK OnDevice(GameInputCallbackToken token, void* raw,
    IGameInputDevice* device, uint64_t, GameInputDeviceStatus current, GameInputDeviceStatus previous)
{
    auto& c = *static_cast<Context*>(raw);
    ++c.calls;
    c.token = token;
    c.device = device;
    assert(current == GameInputDeviceConnected && previous == GameInputDeviceNoStatus);
    assert(device->GetDeviceStatus() == GameInputDeviceConnected); // reentrant backend call
    if (c.stopSelf) c.input->StopCallback(token);
    if (c.unregisterSelf) c.selfResult = c.input->UnregisterCallback(token, UINT64_MAX);
}

HRESULT Register(GameInputEngine& input, Context& c, GameInputCallbackToken& token,
    GameInputEnumerationKind kind = GameInputBlockingEnumeration, IGameInputDevice* filter = nullptr)
{
    c.input = &input;
    return input.RegisterDeviceCallback(filter, GameInputKindGamepad, GameInputDeviceConnected,
        kind, &c, OnDevice, &token);
}

struct Gate
{
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false, proceed = false;
};
void CALLBACK Slow(GameInputCallbackToken, void* raw, IGameInputDevice*,
    uint64_t, GameInputDeviceStatus, GameInputDeviceStatus)
{
    auto& g = *static_cast<Gate*>(raw);
    std::unique_lock<std::mutex> lock(g.mutex);
    g.entered = true;
    g.changed.notify_all();
    g.changed.wait(lock, [&]{ return g.proceed; });
}
void CALLBACK Noop(GameInputCallbackToken, void*, IGameInputDevice*,
    uint64_t, GameInputDeviceStatus, GameInputDeviceStatus) {}
void CALLBACK Throws(GameInputCallbackToken, void*, IGameInputDevice*,
    uint64_t, GameInputDeviceStatus, GameInputDeviceStatus) { throw 1; }
}

int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    GameInputEngine input(true, Poll, Output);
    Context c{};
    GameInputCallbackToken token = 0;
    assert(SUCCEEDED(Register(input,c,token)) && token && c.calls==4);
    assert(c.token==token && c.device);
    auto* last = c.device;
    input.StopCallback(token);
    assert(input.UnregisterCallback(token,0));
    assert(!input.UnregisterCallback(token,0));
    input.StopCallback(token); // unknown token is harmless

    Context filtered{};
    GameInputCallbackToken other=0;
    assert(SUCCEEDED(Register(input,filtered,other,GameInputBlockingEnumeration,last)));
    assert(other!=token && filtered.calls==1 && filtered.device==last);
    assert(input.UnregisterCallback(other,0));

    Context stopped{}; stopped.stopSelf=true;
    assert(SUCCEEDED(Register(input,stopped,token)) && stopped.calls==1);
    assert(input.UnregisterCallback(token,0));

    Context self{}; self.unregisterSelf=true;
    assert(SUCCEEDED(Register(input,self,token)) && self.calls==1 && !self.selfResult);
    assert(input.UnregisterCallback(token,0));

    Context async{};
    assert(SUCCEEDED(Register(input,async,token,GameInputAsyncEnumeration)) && async.calls==4);
    assert(input.UnregisterCallback(token,0));
    assert(Register(input,c,token,static_cast<GameInputEnumerationKind>(99))==E_INVALIDARG && !token);

    GameInputCallbackToken active[hotplug::DeviceCallbacks::Capacity]{};
    Context unused{};
    for(auto& t : active)
        assert(SUCCEEDED(Register(input,unused,t,GameInputNoEnumeration)) && t);
    assert(unused.calls==0);
    assert(Register(input,unused,token,GameInputNoEnumeration)==E_OUTOFMEMORY && !token);
    for(auto t:active) assert(input.UnregisterCallback(t,0));
    for(unsigned i=0;i<10000;++i)
    {
        assert(SUCCEEDED(Register(input,unused,token,GameInputNoEnumeration)));
        assert(input.UnregisterCallback(token,0));
    }

    // Directly exercise the actual registry delivery gate with deterministic
    // synchronization. The next milestone will feed dynamic events into it.
    hotplug::DeviceCallbacks registry;
    Gate gate;
    assert(SUCCEEDED(registry.Register(last,&gate,Slow,token)));
    assert(!registry.Invoke(token,nullptr,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
    std::thread delivery([&]{
        assert(registry.Invoke(token,last,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
    });
    {
        std::unique_lock<std::mutex> lock(gate.mutex);
        gate.changed.wait(lock,[&]{return gate.entered;});
    }
    assert(!registry.Unregister(token,0)); // busy, cancels subsequent starts
    assert(!registry.Unregister(token,1000)); // timeout while still blocked
    assert(!registry.Invoke(token,last,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
    std::atomic<bool> waiterStarted{false};
    bool removed=false;
    std::thread waiter([&]{
        waiterStarted.store(true,std::memory_order_release);
        removed=registry.Unregister(token,UINT64_MAX);
    });
    while(!waiterStarted.load(std::memory_order_acquire)) std::this_thread::yield();
    {
        std::lock_guard<std::mutex> lock(gate.mutex);
        gate.proceed=true;
    }
    gate.changed.notify_all();
    delivery.join(); waiter.join();
    assert(removed && !registry.Unregister(token,0));

    assert(SUCCEEDED(registry.Register(nullptr,nullptr,Throws,token)));
    assert(!registry.Invoke(token,last,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
    assert(!registry.Invoke(token,last,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
    assert(registry.Unregister(token,0));

    // Concurrent registry allocation/reclamation; no token reuse.
    std::thread workers[4];
    for(auto& w:workers) w=std::thread([&]{
        for(unsigned i=0;i<10000;++i)
        {
            GameInputCallbackToken t=0;
            assert(SUCCEEDED(registry.Register(nullptr,nullptr,Noop,t)) && t);
            assert(registry.Invoke(t,last,0,GameInputDeviceConnected,GameInputDeviceNoStatus));
            assert(registry.Unregister(t,0));
        }
    });
    for(auto& w:workers) w.join();

    GameInputEngine legacy(false,Poll,Output);
    Context legacyContext{};
    legacyContext.input=&legacy;
    // Legacy callbacks intentionally keep their historical status pair,
    // so use Noop rather than the multi-mode assertion above.
    assert(SUCCEEDED(legacy.RegisterDeviceCallback(nullptr,GameInputKindGamepad,
        GameInputDeviceConnected,GameInputBlockingEnumeration,nullptr,Noop,&token)));
    legacy.StopCallback(token);
    assert(!legacy.UnregisterCallback(token,0));
    std::puts("Callback registry: filters, cancellation, self-unregister, timeout, 64 capacity, 50000 lifecycle cycles passed.");
}
