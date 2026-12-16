// Independent official archived SDK v1 consumer; no implementation headers.
#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include <cstdio>
#include <SDL3/SDL.h>
using namespace GameInput::v1;
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"v1 FAIL line %d: %s\n",__LINE__,#x);return false;}}while(false)
struct V1Observations {
    IGameInput* input{};
    IGameInputDevice* device{};
    unsigned readings{},arrivals{};
    bool good=true;
    static void CALLBACK read(GameInputCallbackToken token,void* ctx,IGameInputReading* r) {
        auto& self=*static_cast<V1Observations*>(ctx);++self.readings;
        IGameInputDevice* d=nullptr;r->GetDevice(&d);
        if(d!=self.device)self.good=false;
        IGameInputReading* current=nullptr;
        if(self.input->GetCurrentReading(GameInputKindGamepad,d,&current)!=S_OK||current!=r)self.good=false;
        if(current)current->Release();if(d)d->Release();
        self.input->StopCallback(token);
    }
    static void CALLBACK topology(GameInputCallbackToken,void* ctx,IGameInputDevice* device,uint64_t,
        GameInputDeviceStatus now,GameInputDeviceStatus previous) {
        auto& self=*static_cast<V1Observations*>(ctx);
        if(device!=self.device||now!=GameInputDeviceConnected||previous!=GameInputDeviceNoStatus)self.good=false;
        ++self.arrivals;
    }
};
bool ProbeV1(IUnknown* legacy,IUnknown* expectedDevice,bool pressed,SDL_Joystick* joy,HRESULT(WINAPI* pump)()) {
    IGameInput* input=nullptr;
    CHECK(legacy->QueryInterface(__uuidof(IGameInput),reinterpret_cast<void**>(&input))==S_OK&&input);
    IUnknown* canonical=nullptr;CHECK(input->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&canonical))==S_OK);
    CHECK(canonical==legacy);canonical->Release();
    IGameInputReading* reading=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&reading)==S_OK&&reading);
    GameInputGamepadState state{};CHECK(reading->GetGamepadState(&state)&&!reading->GetGamepadState(nullptr));
    CHECK(bool(state.buttons&GameInputGamepadA)==pressed);
    IGameInputDevice* device=nullptr;reading->GetDevice(&device);CHECK(device);
    CHECK(device->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&canonical))==S_OK&&canonical==expectedDevice);
    canonical->Release();
    const GameInputDeviceInfo* info=nullptr;CHECK(device->GetDeviceInfo(&info)==S_OK&&info&&info->gamepadInfo);
    CHECK(info->vendorId==0x1234&&info->productId==0x5a04&&info->supportedInput==GameInputKindGamepad);
    IGameInputDevice* found=nullptr;CHECK(input->FindDeviceFromId(&info->deviceId,&found)==S_OK&&found==device);
    found->Release();
    GameInputCallbackToken token=99;CHECK(input->RegisterReadingCallback(nullptr,GameInputKindGamepad,nullptr,nullptr,&token)==E_INVALIDARG&&token==0);
    V1Observations observation{input,device};GameInputCallbackToken deviceToken=0;
    CHECK(input->RegisterDeviceCallback(device,GameInputKindGamepad,GameInputDeviceConnected,GameInputBlockingEnumeration,&observation,V1Observations::topology,&deviceToken)==S_OK);
    CHECK(deviceToken&&observation.arrivals==1&&observation.good);
    CHECK(input->RegisterReadingCallback(device,GameInputKindGamepad,&observation,V1Observations::read,&token)==S_OK&&token);
    CHECK(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,false));
    for(unsigned i=0;i<100&&!observation.readings;++i){CHECK(pump()==S_OK);SDL_Delay(1);}
    CHECK(observation.readings==1&&observation.good);
    IGameInputReading* next=nullptr;CHECK(input->GetNextReading(reading,GameInputKindGamepad,device,&next)==S_OK&&next);
    GameInputGamepadState nextState{};CHECK(next->GetGamepadState(&nextState)&&!(nextState.buttons&GameInputGamepadA));
    IGameInputReading* previous=nullptr;CHECK(input->GetPreviousReading(next,GameInputKindGamepad,device,&previous)==S_OK&&previous==reading);
    previous->Release();next->Release();
    CHECK(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    for(unsigned i=0;i<100;++i){
        CHECK(pump()==S_OK);
        IGameInputReading* r=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,device,&r)==S_OK&&r);
        GameInputGamepadState s{};const bool down=r->GetGamepadState(&s)&&(s.buttons&GameInputGamepadA);r->Release();
        if(down)break;
        CHECK(i<99);SDL_Delay(1);
    }
    CHECK(observation.readings==1&&input->UnregisterCallback(token)&&input->UnregisterCallback(deviceToken));
    std::puts("Official SDK v1 history and callback stop/unregister PASS");
    device->Release();reading->Release();input->Release();
    std::puts("Official SDK v1 virtual reading/identity PASS");
    return true;
}

// Separate v1 view checks on the autonomous owner mode. Shared variables
// are atomic; no reliance on a pump call to trigger a reading callback.
#include <atomic>
#include <thread>
namespace {
struct AutonomousV1 {
    IGameInput* input{};
    IGameInputDevice* expected{};
    DWORD client=GetCurrentThreadId();
    std::atomic<unsigned> calls{0};
    std::atomic<bool> valid{true};
    static void CALLBACK read(GameInputCallbackToken token,void* ctx,IGameInputReading* r){
        auto& self=*static_cast<AutonomousV1*>(ctx);
        if(GetCurrentThreadId()==self.client)self.valid=false;
        IGameInputDevice* d=nullptr;r->GetDevice(&d);
        if(d!=self.expected)self.valid=false;
        IGameInputReading* current=nullptr;
        if(self.input->GetCurrentReading(GameInputKindGamepad,d,&current)!=S_OK||current!=r)self.valid=false;
        if(current)current->Release();if(d)d->Release();
        self.input->StopCallback(token);++self.calls;
    }
};
}
bool ProbeV1Autonomous(IUnknown* legacy,IUnknown* expected,SDL_Joystick* joy){
    IGameInput* input=nullptr;CHECK(legacy->QueryInterface(__uuidof(IGameInput),reinterpret_cast<void**>(&input))==S_OK&&input);
    IGameInputDevice* device=nullptr;CHECK(expected->QueryInterface(__uuidof(IGameInputDevice),reinterpret_cast<void**>(&device))==S_OK&&device);
    AutonomousV1 observation{};observation.input=input;observation.expected=device;
    GameInputCallbackToken token=0;
    CHECK(input->RegisterReadingCallback(device,GameInputKindGamepad,&observation,AutonomousV1::read,&token)==S_OK&&token);
    CHECK(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,true));
    for(unsigned i=0;i<500&&observation.calls==0;++i)SDL_Delay(2);
    CHECK(observation.calls==1&&observation.valid);
    CHECK(input->UnregisterCallback(token));
    CHECK(SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_EAST,false));
    SDL_Delay(40);CHECK(observation.calls==1);
    HRESULT result=E_FAIL;
    std::thread client([&]{
        IGameInputReading* r=nullptr;result=input->GetCurrentReading(GameInputKindGamepad,device,&r);
        if(r)r->Release();
    });
    client.join();CHECK(result==S_OK);
    device->Release();input->Release();
    std::puts("Official SDK v1 autonomous callback/reentrant read PASS");
    return true;
}
