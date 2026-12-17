// Real background monitor with atomic simulated hardware, no physical pad.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <cstdio>
#include <vector>

namespace {
std::atomic<DWORD> result[4];
std::atomic<unsigned> calls{0};
DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* s)
{
    assert(slot < 4);
    ++calls;
    *s = {};
    s->dwPacketNumber = 7;
    return result[slot].load();
}
DWORD WINAPI Output(DWORD,XINPUT_VIBRATION*) { assert(false); return ERROR_GEN_FAILURE; }
struct Context
{
    std::mutex mutex;
    std::condition_variable cv;
    std::vector<GameInputDeviceStatus> states;
    std::vector<DWORD> threads;
};
void CALLBACK Record(GameInputCallbackToken,void* raw,IGameInputDevice*,uint64_t,
    GameInputDeviceStatus current,GameInputDeviceStatus)
{
    auto& c=*static_cast<Context*>(raw);
    std::lock_guard<std::mutex> lock(c.mutex);
    c.states.push_back(current);
    c.threads.push_back(GetCurrentThreadId());
    c.cv.notify_all();
}
void Wait(Context& c,unsigned expected,GameInputDeviceStatus state)
{
    std::unique_lock<std::mutex> lock(c.mutex);
    assert(c.cv.wait_for(lock,std::chrono::seconds(5),[&]{return c.states.size()>=expected;}));
    assert(c.states.size()==expected && c.states.back()==state);
    assert(c.threads.back()!=GetCurrentThreadId()); // autonomous, not an API call
}
GameInputCallbackToken Subscribe(GameInputEngine& input,Context& c)
{
    GameInputCallbackToken token=0;
    assert(SUCCEEDED(input.RegisterDeviceCallback(nullptr,GameInputKindGamepad,
        GameInputDeviceConnected,GameInputNoEnumeration,&c,Record,&token)));
    assert(token);
    return token;
}
void CheckIdle()
{
    Sleep(150); // allow any already-running probe to finish
    const auto before=calls.load();
    Sleep(200);
    assert(calls.load()==before);
}
}
int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    for(auto& r:result)r.store(ERROR_DEVICE_NOT_CONNECTED);
    Context context;
    {
        GameInputEngine input(true,Poll,Output,GetTickCount64,true,20);
        CheckIdle(); // no subscription, no monitor thread or polling
        auto token=Subscribe(input,context);
        result[0]=ERROR_SUCCESS;
        Wait(context,1,GameInputDeviceConnected);
        result[0]=ERROR_GEN_FAILURE;
        Sleep(100);
        result[0]=ERROR_SUCCESS;
        Sleep(100);
        {std::lock_guard<std::mutex> lock(context.mutex);assert(context.states.size()==1);}
        result[0]=ERROR_DEVICE_NOT_CONNECTED;
        Wait(context,2,GameInputDeviceNoStatus);
        result[0]=ERROR_SUCCESS;
        Wait(context,3,GameInputDeviceConnected);
        input.StopCallback(token);
        CheckIdle();
        assert(input.UnregisterCallback(token,1000000));
        result[0]=ERROR_DEVICE_NOT_CONNECTED;
        Context again;
        token=Subscribe(input,again);
        result[1]=ERROR_SUCCESS;
        Wait(again,1,GameInputDeviceConnected); // parked monitor wakes again
        assert(input.UnregisterCallback(token,1000000));
        CheckIdle();
    } // explicit owner joins before freeing backend
    CheckIdle();

    // Default mode remains call-driven, including multi without HOTPLUG.
    {
        GameInputEngine input(true,Poll,Output);
        Context off;
        auto token=Subscribe(input,off);
        result[2]=ERROR_SUCCESS;
        CheckIdle();
        {std::lock_guard<std::mutex> lock(off.mutex);assert(off.states.empty());}
        assert(input.UnregisterCallback(token,0));
    }
    std::puts("Autonomous idle discovery, reconnect, temporary errors, parked/woken monitor and joined teardown passed.");
}
