// Real DLL implementation, fake hardware; no background thread.
#include "../dllmain.cpp"
#include <cassert>
#include <thread>
#include <cstdio>
#include <vector>

namespace {
DWORD results[4] = {ERROR_DEVICE_NOT_CONNECTED, ERROR_DEVICE_NOT_CONNECTED,
                    ERROR_DEVICE_NOT_CONNECTED, ERROR_DEVICE_NOT_CONNECTED};
ULONGLONG tick=1000;
ULONGLONG WINAPI Tick(){return tick;}
DWORD WINAPI Poll(DWORD slot,XINPUT_STATE* s){
    assert(slot<4); *s={}; s->dwPacketNumber=7; s->Gamepad.wButtons=XINPUT_GAMEPAD_A; return results[slot];
}
DWORD WINAPI Output(DWORD,XINPUT_VIBRATION*){return ERROR_SUCCESS;}
struct Event { IGameInputDevice* device; GameInputDeviceStatus current,previous; uint64_t stamp; };
struct Context {
    GameInput* input=nullptr;
    std::vector<Event> events;
    bool reenter=false, stop=false;
    unsigned depth=0;
};
void CALLBACK Record(GameInputCallbackToken token,void* raw,IGameInputDevice* device,
    uint64_t stamp,GameInputDeviceStatus current,GameInputDeviceStatus previous)
{
    auto& c=*static_cast<Context*>(raw);
    assert(++c.depth==1);
    c.events.push_back({device,current,previous,stamp});
    if(c.reenter) device->GetDeviceStatus();
    if(c.stop) c.input->StopCallback(token);
    --c.depth;
}
GameInputCallbackToken Subscribe(GameInput& input,Context& c,GameInputEnumerationKind kind,
                                 IGameInputDevice* filter=nullptr){
    c.input=&input; GameInputCallbackToken t=0;
    assert(SUCCEEDED(input.RegisterDeviceCallback(filter,GameInputKindGamepad,GameInputDeviceConnected,
        kind,&c,Record,&t)) && t); return t;
}
void Scan(GameInput& input){
    tick+=100; IGameInputReading* r=nullptr;
    input.GetCurrentReading(GameInputKindGamepad,nullptr,&r);
    if(r)r->Release();
}
struct Gate {
    std::mutex mutex; std::condition_variable cv; bool entered=false, release=false;
    std::vector<GameInputDeviceStatus> states;
};
void CALLBACK BlockFirst(GameInputCallbackToken,void* raw,IGameInputDevice*,uint64_t,
    GameInputDeviceStatus current,GameInputDeviceStatus){
    auto& g=*static_cast<Gate*>(raw); std::unique_lock<std::mutex> lock(g.mutex);
    g.states.push_back(current);
    if(g.states.size()==1){g.entered=true;g.cv.notify_all();g.cv.wait(lock,[&]{return g.release;});}
}
}
int main(){
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0");
    GameInput input(true,Poll,Output,Tick);
    Context all{};all.reenter=true;
    auto token=Subscribe(input,all,GameInputNoEnumeration);
    assert(all.events.empty());
    results[0]=ERROR_SUCCESS;Scan(input);
    assert(all.events.size()==1 && all.events[0].current==GameInputDeviceConnected);
    auto* first=all.events[0].device;
    Scan(input);assert(all.events.size()==1);
    Context filtered{};auto only=Subscribe(input,filtered,GameInputBlockingEnumeration,first);
    assert(filtered.events.size()==1 && filtered.events[0].device==first);
    results[1]=ERROR_SUCCESS;Scan(input);
    assert(all.events.size()==2 && filtered.events.size()==1);
    auto* second=all.events[1].device;assert(second!=first);
    results[0]=ERROR_GEN_FAILURE;first->GetDeviceStatus();
    results[0]=ERROR_SUCCESS;first->GetDeviceStatus();
    assert(all.events.size()==2);
    results[0]=ERROR_DEVICE_NOT_CONNECTED;first->GetDeviceStatus();
    assert(all.events.size()==3 && filtered.events.size()==2);
    assert(all.events.back().current==GameInputDeviceNoStatus && all.events.back().previous==GameInputDeviceConnected);
    results[0]=ERROR_SUCCESS;first->GetDeviceStatus();
    assert(all.events.size()==4 && filtered.events.size()==3 && all.events.back().device==first);
    results[1]=ERROR_DEVICE_NOT_CONNECTED;second->SetRumbleState(nullptr);
    assert(all.events.size()==5 && filtered.events.size()==3);
    Context stopped{};stopped.stop=true;
    auto stop=Subscribe(input,stopped,GameInputNoEnumeration);
    results[2]=ERROR_SUCCESS;Scan(input);results[2]=ERROR_DEVICE_NOT_CONNECTED;Scan(input);
    assert(stopped.events.size()==1);assert(input.UnregisterCallback(stop,0));
    assert(input.UnregisterCallback(only,0));assert(input.UnregisterCallback(token,0));
    const auto count=all.events.size();results[0]=ERROR_DEVICE_NOT_CONNECTED;Scan(input);
    assert(all.events.size()==count);

    // Reentrant/concurrent observations while a callback is busy: queued,
    // not lost. Mutate fake state only after the initial poll has finished.
    Gate gate; GameInputCallbackToken busy=0;
    assert(SUCCEEDED(input.RegisterDeviceCallback(first,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputNoEnumeration,&gate,BlockFirst,&busy)));
    results[0]=ERROR_SUCCESS;
    std::thread delivery([&]{first->GetDeviceStatus();});
    {std::unique_lock<std::mutex> lock(gate.mutex);gate.cv.wait(lock,[&]{return gate.entered;});}
    results[0]=ERROR_DEVICE_NOT_CONNECTED;first->GetDeviceStatus();
    results[0]=ERROR_SUCCESS;first->GetDeviceStatus();
    {std::lock_guard<std::mutex> lock(gate.mutex);assert(gate.states.size()==1);gate.release=true;}
    gate.cv.notify_all();delivery.join();
    assert(gate.states.size()==3 && gate.states[0]==GameInputDeviceConnected &&
        gate.states[1]==GameInputDeviceNoStatus && gate.states[2]==GameInputDeviceConnected);
    assert(input.UnregisterCallback(busy,0));

    // Initial enumeration cannot be overtaken by a disconnect queued while
    // the initial callback is blocked.
    Gate initial;GameInputCallbackToken initialToken=0;
    std::thread enumeration([&]{
        assert(SUCCEEDED(input.RegisterDeviceCallback(first,GameInputKindGamepad,GameInputDeviceConnected,
            GameInputBlockingEnumeration,&initial,BlockFirst,&initialToken)));
    });
    {std::unique_lock<std::mutex> lock(initial.mutex);initial.cv.wait(lock,[&]{return initial.entered;});}
    results[0]=ERROR_DEVICE_NOT_CONNECTED;first->GetDeviceStatus();
    {std::lock_guard<std::mutex> lock(initial.mutex);assert(initial.states.size()==1);initial.release=true;}
    initial.cv.notify_all();enumeration.join();
    assert(initial.states.size()==2 && initial.states[1]==GameInputDeviceNoStatus);
    assert(input.UnregisterCallback(initialToken,0));

    // Overflow fails closed and remains explicitly unregisterable.
    hotplug::DeviceCallbacks queue;
    Context overflow{};GameInputCallbackToken q=0;
    assert(SUCCEEDED(queue.Register(nullptr,&overflow,Record,q,true)));
    for(unsigned i=0;i<=hotplug::DeviceCallbacks::QueueCapacity;++i)
        queue.Enqueue(first,i,GameInputDeviceConnected,GameInputDeviceNoStatus);
    assert(queue.TakeOverflows()==1);queue.FinishInitial(q);queue.Drain();
    assert(overflow.events.empty() && queue.Unregister(q,0));
    std::puts("Dynamic callbacks: connection, loss, recovery, filters, reentry, FIFO, enumeration ordering and overflow passed.");
}
