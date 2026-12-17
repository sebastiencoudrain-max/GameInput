#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include "callback_facade_test.hpp"
namespace gi1=GameInput::v1;
static void CALLBACK gatedV1(gi1::GameInputCallbackToken token,void* context,gi1::IGameInputDevice*,uint64_t,gi1::GameInputDeviceStatus,gi1::GameInputDeviceStatus){
    static_cast<CallbackGate*>(context)->arrive(token);
}
bool VerifyV1(IUnknown* base,bool fixture){
    gi1::IGameInput* input=nullptr;
    if(FAILED(base->QueryInterface(__uuidof(gi1::IGameInput),reinterpret_cast<void**>(&input)))||!input)return false;
    IUnknown* a=nullptr;IUnknown* b=nullptr;
    bool ok=SUCCEEDED(base->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&a)))&&
        SUCCEEDED(input->QueryInterface(__uuidof(IUnknown),reinterpret_cast<void**>(&b)))&&a==b&&input->GetCurrentTimestamp()>0;
    if(fixture){
        gi1::IGameInputReading* r=nullptr;gi1::GameInputGamepadState state{};
        ok=ok&&input->GetCurrentReading(gi1::GameInputKindGamepad,nullptr,&r)==S_OK&&r&&
            r->GetGamepadState(&state)&&state.buttons==gi1::GameInputGamepadB&&state.leftTrigger==1&&state.leftThumbstickX==-1;
        if(r)r->Release();
        const bool barrier=verifyCallbackBarrier([&](CallbackGate& gate,std::uint64_t& token){
            gi1::GameInputCallbackToken t=0;
            const auto result=input->RegisterDeviceCallback(nullptr,gi1::GameInputKindGamepad,gi1::GameInputDeviceConnected,
                gi1::GameInputBlockingEnumeration,&gate,gatedV1,&t);
            token=t;return result==S_OK;
        },[&](std::uint64_t t){input->StopCallback(t);return true;},
          [&](std::uint64_t t){return input->UnregisterCallback(t);});
        if(barrier)std::puts("Unified SDK v1 callback completion barrier PASS");
        ok=ok&&barrier;
    }
    if(a)a->Release();if(b)b->Release();input->Release();return ok;
}
