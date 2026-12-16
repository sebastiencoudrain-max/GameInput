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
bool ProbeV1(IUnknown*,IUnknown*,bool,SDL_Joystick*,HRESULT(WINAPI*)());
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
struct Observations {
    IGameInput* input{};
    IGameInputDevice* expected{};
    unsigned arrivals{},departures{},readings{};
    bool good=true,selfStop=false;
    static void CALLBACK device(GameInputCallbackToken,void* context,IGameInputDevice* d,uint64_t,
        GameInputDeviceStatus now,GameInputDeviceStatus before){
        auto& self=*static_cast<Observations*>(context);
        if(self.expected&&d!=self.expected){self.good=false;return;}
        if((now&GameInputDeviceConnected)&&!(before&GameInputDeviceConnected))++self.arrivals;
        else if((before&GameInputDeviceConnected)&&!(now&GameInputDeviceConnected))++self.departures;
        else self.good=false;
    }
    static void CALLBACK reading(GameInputCallbackToken t,void* context,IGameInputReading* r,bool overrun){
        auto& self=*static_cast<Observations*>(context);++self.readings;
        IGameInputDevice* d=nullptr;r->GetDevice(&d);
        if(overrun||d!=self.expected)self.good=false;
        IGameInputReading* current=nullptr;
        if(self.input->GetCurrentReading(GameInputKindGamepad,d,&current)!=S_OK||current!=r)self.good=false;
        if(current)current->Release();if(d)d->Release();
        if(self.selfStop)self.input->StopCallback(t);
    }
};
int main(int argc,char** argv) {
    const bool hardware=argc==2&&std::strcmp(argv[1],"--hardware")==0;
    CHECK(argc==1||hardware);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_AUTONOMOUS",L"0"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_SHARE_SDL",L"0"));
    // Explicit local DLL only, no system GameInput.
    HMODULE dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");auto shutdown=proc<Shutdown>(dll,"GameInputSDL3Shutdown");auto pump=proc<Shutdown>(dll,"GameInputSDL3Pump");
    CHECK(factory&&shutdown&&pump&&factory(nullptr)==E_POINTER);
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
    Observations observed{input,d};GameInputCallbackToken deviceToken=0,readingToken=0;
    CHECK(input->RegisterDeviceCallback(d,GameInputKindGamepad,GameInputDeviceConnected,GameInputBlockingEnumeration,&observed,Observations::device,&deviceToken)==S_OK);
    CHECK(deviceToken&&observed.arrivals==1&&observed.good);
    GameInputCallbackToken invalid=99;
    CHECK(input->RegisterReadingCallback(d,GameInputKindGamepad,.5f,&observed,Observations::reading,&invalid)==E_NOTIMPL&&invalid==0);
    CHECK(input->RegisterReadingCallback(d,GameInputKindGamepad,0,&observed,Observations::reading,&readingToken)==S_OK&&readingToken);
    CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    IGameInputReading* reading=nullptr;bool pressed=false;
    for(int i=0;i<100&&!pressed;++i) {
        if(reading){reading->Release();reading=nullptr;}
        input->GetCurrentReading(GameInputKindGamepad,d,&reading);
        GameInputGamepadState s{};pressed=reading&&reading->GetGamepadState(&s)&&(s.buttons&GameInputGamepadA);SDL_Delay(10);
    }
    CHECK(pressed&&reading);
    CHECK(old->GetGamepadState(&oldState)&&oldState.buttons==0);
    CHECK(observed.good&&observed.readings==1);
    IGameInputReading* historical=nullptr;
    CHECK(input->GetNextReading(old,GameInputKindGamepad,d,&historical)==S_OK&&historical==reading);
    historical->Release();historical=nullptr;
    CHECK(input->GetPreviousReading(reading,GameInputKindGamepad,d,&historical)==S_OK&&historical==old);
    historical->Release();historical=nullptr;
    CHECK(input->GetTemporalReading(old->GetTimestamp(),d,&historical)==S_OK&&historical==old);
    historical->Release();historical=nullptr;
    CHECK(input->GetNextReading(reading,GameInputKindGamepad,d,&historical)==GAMEINPUT_E_READING_NOT_FOUND&&!historical);
    CHECK(input->UnregisterCallback(readingToken,0));
    CHECK(!input->UnregisterCallback(readingToken,0));
    CHECK(ProbeV1(static_cast<IUnknown*>(input),static_cast<IUnknown*>(d),true,pad.joy,pump));
    // A second identical model must have a different connection and callbacks
    // filtered to the original device must not see its state or lifecycle.
    Observations all{input,nullptr};GameInputCallbackToken allToken=0;
    CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,GameInputNoEnumeration,&all,Observations::device,&allToken)==S_OK);
    Pad second;CHECK(second.attach());CHECK(pump()==S_OK&&all.arrivals==1&&observed.arrivals==1);
    IGameInputReading* secondReading=nullptr;
    CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&secondReading)==S_OK&&secondReading);
    IGameInputDevice* secondDevice=nullptr;secondReading->GetDevice(&secondDevice);
    CHECK(secondDevice&&secondDevice!=d);
    CHECK(std::memcmp(&secondDevice->GetDeviceInfo()->deviceId,&second.id,sizeof(second.id))==0);
    CHECK(input->GetNextReading(reading,GameInputKindGamepad,secondDevice,&historical)==S_OK&&historical==secondReading);
    historical->Release();historical=nullptr;
    CHECK(second.detach()&&pump()==S_OK&&all.departures==1&&observed.departures==0&&all.good);
    CHECK(!(secondDevice->GetDeviceStatus()&GameInputDeviceConnected));
    secondReading->Release();secondDevice->Release();
    CHECK(input->UnregisterCallback(allToken,0));
    // 512-entry bounded ring: drive 540 observed transitions, retain the
    // initial reading and verify history eviction does not mutate it.
    for(unsigned i=0;i<540;++i){
        const bool down=(i%2)==1;
        CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_SOUTH,down));
        bool seen=false;
        for(int j=0;j<20&&!seen;++j){
            CHECK(pump()==S_OK);
            IGameInputReading* r=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,d,&r)==S_OK&&r);
            GameInputGamepadState state{};seen=r->GetGamepadState(&state)&&bool(state.buttons&GameInputGamepadA)==down;r->Release();
            if(!seen)SDL_Delay(1);
        }
        CHECK(seen);
    }
    CHECK(input->GetNextReading(old,GameInputKindGamepad,d,&historical)==GAMEINPUT_E_REFERENCE_READING_TOO_OLD&&!historical);
    CHECK(old->GetGamepadState(&oldState)&&!oldState.buttons);
    CHECK(observed.readings==1);
    std::puts("Official SDK v0 history/filtered callbacks/multi-device/eviction PASS (540 transitions)");
    GameInputRumbleParams rumble{.1f,.2f,.3f,.4f};d->SetRumbleState(&rumble);
    CHECK(pad.mainCalls&&pad.triggerCalls&&pad.low==6554&&pad.high==13107&&pad.left==19661&&pad.right==26214);
    d->SetRumbleState(nullptr);CHECK(pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0);
    HRESULT foreign=S_OK;
    std::thread wrong([&]{IGameInputReading* x=nullptr;foreign=input->GetCurrentReading(GameInputKindGamepad,d,&x);if(x)x->Release();});
    wrong.join();CHECK(foreign==RPC_E_WRONG_THREAD);
    GameInputCallbackToken token=99;CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,GameInputBlockingEnumeration,nullptr,nullptr,&token)==E_INVALIDARG&&token==0);
    Observations deferred{input,d};
    CHECK(input->RegisterDeviceCallback(d,GameInputKindGamepad,GameInputDeviceConnected,GameInputAsyncEnumeration,&deferred,Observations::device,&token)==S_OK&&token);
    CHECK(deferred.arrivals==0&&pump()==S_OK&&deferred.arrivals==1&&deferred.good);
    CHECK(input->UnregisterCallback(token,0));
    Observations cancelled{input,d};
    CHECK(input->RegisterDeviceCallback(d,GameInputKindGamepad,GameInputDeviceConnected,GameInputAsyncEnumeration,&cancelled,Observations::device,&token)==S_OK&&token);
    CHECK(input->UnregisterCallback(token,0)&&pump()==S_OK&&cancelled.arrivals==0);
    CHECK(pad.detach());
    IGameInputReading* stale=nullptr;bool disconnected=false;
    for(int i=0;i<100&&!disconnected;++i){
        disconnected=input->GetCurrentReading(GameInputKindGamepad,d,&stale)==GAMEINPUT_E_DEVICE_DISCONNECTED;
        if(stale){stale->Release();stale=nullptr;}SDL_Delay(10);
    }
    CHECK(disconnected&&!(d->GetDeviceStatus()&GameInputDeviceConnected)&&observed.departures==1&&observed.good);
    CHECK(input->UnregisterCallback(deviceToken,0));
    CHECK(old->GetGamepadState(&oldState)&&oldState.buttons==0);
    Pad reconnect;CHECK(reconnect.attach()&&pump()==S_OK);
    IGameInputReading* newRead=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&newRead)==S_OK&&newRead);
    IGameInputDevice* newDevice=nullptr;newRead->GetDevice(&newDevice);CHECK(newDevice&&newDevice!=d);
    CHECK(std::memcmp(&newDevice->GetDeviceInfo()->deviceId,&reconnect.id,sizeof(reconnect.id))==0);
    CHECK(std::memcmp(&newDevice->GetDeviceInfo()->deviceId,&d->GetDeviceInfo()->deviceId,sizeof(APP_LOCAL_DEVICE_ID))!=0);
    const auto mainCalls=reconnect.mainCalls,triggerCalls=reconnect.triggerCalls;
    d->SetRumbleState(&rumble);CHECK(reconnect.mainCalls==mainCalls&&reconnect.triggerCalls==triggerCalls);
    CHECK(reconnect.detach()&&pump()==S_OK);
    newDevice->Release();newRead->Release();reading->Release();d->Release();input->Release();
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE);
    CHECK(old->GetGamepadState(&oldState)&&oldState.buttons==0);old->Release();
    CHECK(pump()==GAMEINPUT_E_DEVICE_DISCONNECTED);
    CHECK(FAILED(factory(&input))&&!input);
    FreeLibrary(dll);
    std::puts("Official SDK v0/v1 SDL virtual DLL probe PASS (no physical verdict)");
    return 0;
}
