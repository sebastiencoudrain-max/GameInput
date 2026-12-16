// Independent official archived SDK v0 consumer. SDL is used only to create
// a virtual test fixture after the experimental factory initializes it.
#define NOMINMAX
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <v0/GameInput.h>
#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>
#include <thread>
bool ProbeV1(IUnknown*,IUnknown*,bool);
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"v0 FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Shutdown=HRESULT(WINAPI*)();
template<class T> T proc(HMODULE dll,const char* name) {
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
struct Pad {
    SDL_JoystickID id{};SDL_Joystick* joy{};
    Uint16 low{},high{},left{},right{};
    unsigned mainCalls{},triggerCalls{};
    static bool SDLCALL rumble(void* u,Uint16 l,Uint16 h) {
        auto& self=*static_cast<Pad*>(u);self.low=l;self.high=h;++self.mainCalls;return true;
    }
    static bool SDLCALL triggers(void* u,Uint16 l,Uint16 r) {
        auto& self=*static_cast<Pad*>(u);self.left=l;self.right=r;++self.triggerCalls;return true;
    }
    bool attach(){
        SDL_VirtualJoystickDesc d;SDL_INIT_INTERFACE(&d);
        d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.vendor_id=0x1234;d.product_id=0x5a04;d.name="SDL3 DLL probe virtual pad";
        d.naxes=static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);d.nbuttons=15;d.axis_mask=(1u<<static_cast<unsigned>(SDL_GAMEPAD_AXIS_COUNT))-1u;d.button_mask=(1u<<15)-1u;
        d.userdata=this;d.Rumble=rumble;d.RumbleTriggers=triggers;
        id=SDL_AttachVirtualJoystick(&d);joy=id?SDL_OpenJoystick(id):nullptr;
        return joy&&SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MIN)&&
            SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN);
    }
    bool detach(){if(joy){SDL_CloseJoystick(joy);joy=nullptr;}if(!id)return true;auto old=id;id=0;return SDL_DetachVirtualJoystick(old);}
    ~Pad(){detach();}
};
int main(int argc,char** argv) {
    const bool hardware=argc==2&&std::strcmp(argv[1],"--hardware")==0;
    CHECK(argc==1||hardware);
    // Explicit local DLL only, no system GameInput.
    HMODULE dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");auto shutdown=proc<Shutdown>(dll,"GameInputSDL3Shutdown");
    CHECK(factory&&shutdown&&factory(nullptr)==E_POINTER);
    IGameInput* input=nullptr;
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_EXPERIMENTAL",L"0"));
    CHECK(FAILED(factory(&input))&&!input);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_EXPERIMENTAL",L"1"));
    CHECK(factory(&input)==S_OK&&input);
    if(hardware) {
        IGameInputReading* r=nullptr;const auto hr=input->GetCurrentReading(GameInputKindGamepad,nullptr,&r);
        if(SUCCEEDED(hr)&&r) {
            IGameInputDevice* d=nullptr;r->GetDevice(&d);
            const auto* info=d?d->GetDeviceInfo():nullptr;
            if(info)std::printf("Physical observation: VID:PID=%04x:%04x (no motors)\n",static_cast<unsigned>(info->vendorId),static_cast<unsigned>(info->productId));
            GameInputGamepadState state{};if(r->GetGamepadState(&state))std::printf("buttons=0x%x LT=%.3f RT=%.3f\n",static_cast<unsigned>(state.buttons),state.leftTrigger,state.rightTrigger);
            if(d)d->Release();r->Release();
        }else std::printf("No gamepad reading: HRESULT=0x%08lx\n",static_cast<unsigned long>(hr));
        input->Release();CHECK(shutdown()==S_OK);FreeLibrary(dll);return 0;
    }
    Pad pad;CHECK(pad.attach());
    IGameInputReading* old=nullptr;
    for(int i=0;i<100&&!old;++i){input->GetCurrentReading(GameInputKindGamepad,nullptr,&old);SDL_Delay(10);}
    CHECK(old);
    IGameInputDevice* d=nullptr;old->GetDevice(&d);CHECK(d);
    const auto* info=d->GetDeviceInfo();CHECK(info&&info->vendorId==0x1234&&info->productId==0x5a04);
    // Before sending any output, ensure the selected device is the fixture:
    // token's first bytes must equal the SDL ID created in this process.
    CHECK(std::memcmp(&info->deviceId,&pad.id,sizeof(pad.id))==0);
    IGameInputDevice* found=nullptr;CHECK(input->FindDeviceFromId(&info->deviceId,&found)==S_OK&&found==d);found->Release();
    GameInputGamepadState oldState{};CHECK(old->GetGamepadState(&oldState)&&!old->GetGamepadState(nullptr)&&oldState.buttons==0);
    CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    IGameInputReading* reading=nullptr;bool pressed=false;
    for(int i=0;i<100&&!pressed;++i) {
        if(reading){reading->Release();reading=nullptr;}
        input->GetCurrentReading(GameInputKindGamepad,d,&reading);
        GameInputGamepadState s{};pressed=reading&&reading->GetGamepadState(&s)&&(s.buttons&GameInputGamepadA);SDL_Delay(10);
    }
    CHECK(pressed&&reading);
    CHECK(old->GetGamepadState(&oldState)&&oldState.buttons==0);
    CHECK(ProbeV1(static_cast<IUnknown*>(input),static_cast<IUnknown*>(d),true));
    GameInputRumbleParams rumble{.1f,.2f,.3f,.4f};d->SetRumbleState(&rumble);
    CHECK(pad.mainCalls&&pad.triggerCalls&&pad.low==6554&&pad.high==13107&&pad.left==19661&&pad.right==26214);
    d->SetRumbleState(nullptr);CHECK(pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0);
    HRESULT foreign=S_OK;
    std::thread wrong([&]{IGameInputReading* x=nullptr;foreign=input->GetCurrentReading(GameInputKindGamepad,d,&x);if(x)x->Release();});
    wrong.join();CHECK(foreign==RPC_E_WRONG_THREAD);
    GameInputCallbackToken token=99;CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,GameInputBlockingEnumeration,nullptr,nullptr,&token)==E_NOTIMPL&&token==0);
    CHECK(pad.detach());
    IGameInputReading* stale=nullptr;bool disconnected=false;
    for(int i=0;i<100&&!disconnected;++i){
        disconnected=input->GetCurrentReading(GameInputKindGamepad,d,&stale)==GAMEINPUT_E_DEVICE_DISCONNECTED;
        if(stale){stale->Release();stale=nullptr;}SDL_Delay(10);
    }
    CHECK(disconnected&&!(d->GetDeviceStatus()&GameInputDeviceConnected));
    CHECK(old->GetGamepadState(&oldState)&&oldState.buttons==0);
    reading->Release();old->Release();d->Release();input->Release();
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE);
    CHECK(FAILED(factory(&input))&&!input);
    FreeLibrary(dll);
    std::puts("Official SDK v0/v1 SDL virtual DLL probe PASS (no physical verdict)");
    return 0;
}
