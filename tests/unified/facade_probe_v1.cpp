#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
#include "callback_facade_test.hpp"
#include <atomic>
namespace gi1=GameInput::v1;
// Counts invocations through a function with exactly the SDK callback type,
// without restating its parameter list here.
static std::atomic<unsigned> sinkCalls{0};
template<class F> struct Sink;
template<class... A> struct Sink<void(CALLBACK*)(A...)> {static void CALLBACK call(A...){++sinkCalls;}};
static void CALLBACK gatedV1(gi1::GameInputCallbackToken token,void* context,gi1::IGameInputDevice*,uint64_t,gi1::GameInputDeviceStatus,gi1::GameInputDeviceStatus){
    static_cast<CallbackGate*>(context)->arrive(token);
}
// 1.4: lets the v2 consumer compare its device view with the v1 one, through
// IUnknown only (each translation unit sees a single SDK API version).
bool DescribeV1Device(IUnknown* device,uint16_t& vendor,uint16_t& product,const char*& name){
    gi1::IGameInputDevice* v1=nullptr;const gi1::GameInputDeviceInfo* info=nullptr;
    if(!device||FAILED(device->QueryInterface(__uuidof(gi1::IGameInputDevice),reinterpret_cast<void**>(&v1)))||!v1)return false;
    const bool ok=SUCCEEDED(v1->GetDeviceInfo(&info))&&info;
    if(ok){vendor=info->vendorId;product=info->productId;name=info->displayName;}
    v1->Release();return ok;
}
bool V1InterfaceIid(GUID& iid){iid=__uuidof(gi1::IGameInput);return true;}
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
        // 1.2: system-button registration is accepted, owns a token, never fires.
        gi1::GameInputSystemButtonCallback onSystem=&Sink<gi1::GameInputSystemButtonCallback>::call;
        gi1::GameInputCallbackToken systemToken=0,nullToken=9;
        ok=ok&&input->RegisterSystemButtonCallback(nullptr,static_cast<gi1::GameInputSystemButtons>(1),nullptr,onSystem,&systemToken)==S_OK&&systemToken;
        ok=ok&&input->RegisterSystemButtonCallback(nullptr,static_cast<gi1::GameInputSystemButtons>(1),nullptr,nullptr,&nullToken)==E_INVALIDARG&&nullToken==0;
        gi1::GameInputCallbackToken deviceToken=0;
        ok=ok&&input->RegisterDeviceCallback(nullptr,gi1::GameInputKindKeyboard,gi1::GameInputDeviceConnected,
            gi1::GameInputBlockingEnumeration,nullptr,gatedV1,&deviceToken)==S_OK&&deviceToken;
        ok=ok&&sinkCalls==0&&input->UnregisterCallback(systemToken)&&input->UnregisterCallback(deviceToken);
        if(ok)std::puts("Unified SDK v1 1.2 inert registrations PASS");
    }
    if(a)a->Release();if(b)b->Release();input->Release();return ok;
}
