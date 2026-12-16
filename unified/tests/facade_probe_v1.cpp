#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
namespace gi1=GameInput::v1;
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
    }
    if(a)a->Release();if(b)b->Release();input->Release();return ok;
}
