// 1.5: independent archived SDK v1 consumer with an actual SDL virtual racing
// wheel (not an SDL gamepad). Shares the probe's SDL instance (ShareSDL=true).
#define NOMINMAX
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <v1/GameInput.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <vector>
namespace gi=GameInput::v1;
using Factory=HRESULT(WINAPI*)(IUnknown**);
using Command=HRESULT(WINAPI*)();
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"joystick probe FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
constexpr HRESULT readingNotFound=static_cast<HRESULT>(0x838a0003L);
struct Collected {
    std::vector<gi::IGameInputDevice*> devices;
    ~Collected(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(gi::GameInputCallbackToken,void* context,gi::IGameInputDevice* device,
        uint64_t,gi::GameInputDeviceStatus now,gi::GameInputDeviceStatus){
        if(device&&(now&gi::GameInputDeviceConnected)){device->AddRef();static_cast<Collected*>(context)->devices.push_back(device);}
    }
};
bool collect(gi::IGameInput* input,gi::GameInputKind kind,Collected& out){
    gi::GameInputCallbackToken token=0;
    return input->RegisterDeviceCallback(nullptr,kind,gi::GameInputDeviceConnected,gi::GameInputBlockingEnumeration,
        &out,Collected::callback,&token)==S_OK&&token&&input->UnregisterCallback(token);
}
std::atomic<unsigned> controllerReadings{0};
void CALLBACK onReading(gi::GameInputCallbackToken,void*,gi::IGameInputReading* reading){
    if(reading&&(reading->GetInputKind()&gi::GameInputKindControllerButton))++controllerReadings;
}
int main(){
    SDL_SetMainReady();CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    SDL_VirtualJoystickDesc d;SDL_INIT_INTERFACE(&d);
    d.type=SDL_JOYSTICK_TYPE_WHEEL;d.vendor_id=0x1234;d.product_id=0x7a11;d.name="Unified wheel fixture";
    d.naxes=4;d.nbuttons=10;d.nhats=1;
    const SDL_JoystickID id=SDL_AttachVirtualJoystick(&d);CHECK(id);
    CHECK(!SDL_IsGamepad(id));
    SDL_Joystick* joy=SDL_OpenJoystick(id);CHECK(joy);
    for(int a=1;a<4;++a)CHECK(SDL_SetJoystickVirtualAxis(joy,a,SDL_JOYSTICK_AXIS_MIN)); // pedals released
    SDL_UpdateJoysticks();
    wchar_t ini[MAX_PATH]{};
    const auto length=GetFullPathNameW(L"gameinput.ini",MAX_PATH,ini,nullptr);
    CHECK(length&&length<MAX_PATH);
    CHECK(WritePrivateProfileStringW(L"Backend",L"Mode",L"SDL3",ini));
    CHECK(WritePrivateProfileStringW(L"SDL3",L"ShareSDL",L"true",ini));
    CHECK(WritePrivateProfileStringW(L"Logging",L"Enabled",L"true",ini));
    auto dll=LoadLibraryW(L"gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");
    auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);
    IUnknown* base=nullptr;CHECK(factory(&base)==S_OK&&base);
    gi::IGameInput* input=nullptr;
    CHECK(SUCCEEDED(base->QueryInterface(__uuidof(gi::IGameInput),reinterpret_cast<void**>(&input)))&&input);
    CHECK(pump()==S_OK);
    {   // The wheel is a controller and a racing wheel, never a gamepad.
        Collected wheels,pads;
        CHECK(collect(input,gi::GameInputKindRacingWheel,wheels)&&collect(input,gi::GameInputKindGamepad,pads));
        CHECK(wheels.devices.size()==1&&pads.devices.empty());
        const gi::GameInputDeviceInfo* info=nullptr;
        CHECK(wheels.devices[0]->GetDeviceInfo(&info)==S_OK&&info);
        CHECK((info->supportedInput&gi::GameInputKindRacingWheel)&&(info->supportedInput&gi::GameInputKindControllerAxis)&&
            (info->supportedInput&gi::GameInputKindControllerButton)&&(info->supportedInput&gi::GameInputKindControllerSwitch)&&
            !(info->supportedInput&gi::GameInputKindGamepad));
        CHECK(info->vendorId==0x1234&&info->productId==0x7a11&&info->displayName&&std::strcmp(info->displayName,"Unified wheel fixture")==0);
        CHECK(info->controllerAxisCount==4&&info->controllerButtonCount==10&&info->controllerSwitchCount==1);
        CHECK(info->controllerAxisInfo&&info->controllerButtonInfo&&info->controllerSwitchInfo&&info->racingWheelInfo&&!info->gamepadInfo);
        CHECK(info->racingWheelInfo->hasClutch&&info->forceFeedbackMotorCount==0&&!info->supportedRumbleMotors);
        CHECK(!wheels.devices[0]->IsForceFeedbackMotorPoweredOn(0));
        gi::IGameInputForceFeedbackEffect* effect=reinterpret_cast<gi::IGameInputForceFeedbackEffect*>(1);
        gi::GameInputForceFeedbackParams params{};
        CHECK(FAILED(wheels.devices[0]->CreateForceFeedbackEffect(0,&params,&effect))&&!effect);   // virtual: no haptic
    }
    gi::GameInputCallbackToken token=0;
    CHECK(input->RegisterReadingCallback(nullptr,gi::GameInputKindController,nullptr,onReading,&token)==S_OK&&token);
    // Full left, throttle pressed, dpad up, button 2.
    CHECK(SDL_SetJoystickVirtualAxis(joy,0,SDL_JOYSTICK_AXIS_MIN)&&SDL_SetJoystickVirtualAxis(joy,1,SDL_JOYSTICK_AXIS_MAX));
    CHECK(SDL_SetJoystickVirtualHat(joy,0,SDL_HAT_UP)&&SDL_SetJoystickVirtualButton(joy,2,true));
    SDL_UpdateJoysticks();
    CHECK(pump()==S_OK);
    {
        gi::IGameInputReading* r=nullptr;
        CHECK(input->GetCurrentReading(gi::GameInputKindRacingWheel,nullptr,&r)==S_OK&&r);
        CHECK((r->GetInputKind()&gi::GameInputKindRacingWheel)&&!(r->GetInputKind()&gi::GameInputKindGamepad));
        gi::GameInputRacingWheelState w{};
        CHECK(r->GetRacingWheelState(&w));
        CHECK(w.wheel==-1.0f&&w.throttle==1.0f&&w.brake==0.0f&&w.clutch==0.0f&&(w.buttons&gi::GameInputRacingWheelDpadUp));
        float axes[8]{};bool buttons[16]{};gi::GameInputSwitchPosition hat[2]{};
        CHECK(r->GetControllerAxisCount()==4&&r->GetControllerAxisState(8,axes)==4&&axes[0]==0.0f&&axes[1]==1.0f);
        CHECK(r->GetControllerButtonCount()==10&&r->GetControllerButtonState(16,buttons)==10&&buttons[2]&&!buttons[0]);
        CHECK(r->GetControllerSwitchCount()==1&&r->GetControllerSwitchState(2,hat)==1&&hat[0]==gi::GameInputSwitchUp);
        gi::GameInputGamepadState pad{};CHECK(!r->GetGamepadState(&pad));
        r->Release();
        gi::IGameInputReading* none=nullptr;
        CHECK(input->GetCurrentReading(gi::GameInputKindGamepad,nullptr,&none)==readingNotFound&&!none);
    }
    CHECK(controllerReadings>0);
    CHECK(input->UnregisterCallback(token));
    std::puts("Unified SDK v1 1.5 virtual racing wheel PASS (controller, wheel state, kind filtering)");
    SDL_CloseJoystick(joy);CHECK(SDL_DetachVirtualJoystick(id));
    SDL_UpdateJoysticks();
    CHECK(pump()==S_OK);
    {Collected wheels;CHECK(collect(input,gi::GameInputKindRacingWheel,wheels)&&wheels.devices.empty());}
    input->Release();base->Release();
    CHECK(shutdown()==S_OK);
    FreeLibrary(dll);
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    std::puts("Unified SDK v1 1.5 virtual racing wheel disconnect PASS");
    return 0;
}
