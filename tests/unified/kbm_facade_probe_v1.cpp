// 1.8: separate SDK v1 translation unit for the keyboard/mouse views.
#define NOMINMAX
#include <windows.h>
#include <v1/GameInput.h>
namespace gi1=GameInput::v1;
template<class T> struct Ref {
    T* p=nullptr;
    ~Ref(){if(p)p->Release();}
    bool query(IUnknown* value){return value&&SUCCEEDED(value->QueryInterface(__uuidof(T),reinterpret_cast<void**>(&p)))&&p;}
};
bool VerifyKeyboardMouseV1(IUnknown* base,IUnknown* keyboardDevice,IUnknown* mouseDevice){
    Ref<gi1::IGameInput> input;Ref<gi1::IGameInputDevice> keyboard,mouse;
    if(!input.query(base)||!keyboard.query(keyboardDevice)||!mouse.query(mouseDevice))return false;
    const gi1::GameInputDeviceInfo* info=nullptr;
    if(FAILED(keyboard.p->GetDeviceInfo(&info))||!info||info->supportedInput!=gi1::GameInputKindKeyboard||!info->keyboardInfo||info->mouseInfo)return false;
    if(FAILED(mouse.p->GetDeviceInfo(&info))||!info||info->supportedInput!=gi1::GameInputKindMouse||!info->mouseInfo||!info->mouseInfo->hasWheelX)return false;
    Ref<gi1::IGameInputReading> k,m;
    if(input.p->GetCurrentReading(gi1::GameInputKindKeyboard,keyboard.p,&k.p)!=S_OK||!k.p)return false;
    if(input.p->GetCurrentReading(gi1::GameInputKindMouse,mouse.p,&m.p)!=S_OK||!m.p)return false;
    gi1::GameInputKeyState keys[3]{};
    if(k.p->GetKeyCount()!=2||k.p->GetKeyState(3,keys)!=2||keys[0].scanCode!=0x1e||keys[1].virtualKey!=0xa3)return false;
    gi1::GameInputMouseState state{};
    if(!m.p->GetMouseState(&state))return false;
    // Relative positions only (GameInputMouseRelativePosition).
    if(static_cast<unsigned>(state.positions)!=2u||state.positionX!=5||state.positionY!=-3||state.wheelY!=120)return false;
    if(state.buttons!=gi1::GameInputMouseLeftButton)return false;
    gi1::GameInputGamepadState pad{};
    return !k.p->GetGamepadState(&pad)&&!k.p->GetMouseState(&state)&&m.p->GetKeyCount()==0;
}
