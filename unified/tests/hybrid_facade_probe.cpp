// Independent SDK v0 consumer: fixture-only XInput + an actual SDL virtual pad.
#define NOMINMAX
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <v0/GameInput.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
using ReadBackend=HRESULT(WINAPI*)(UINT32*);
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"hybrid probe FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Pad {
    SDL_JoystickID id{};SDL_Joystick* joy{};
    std::atomic<Uint16> low{0},high{0},left{0},right{0};
    static bool SDLCALL rumble(void* u,Uint16 l,Uint16 h){
        auto& self=*static_cast<Pad*>(u);self.low=l;self.high=h;return true;
    }
    static bool SDLCALL trigger(void* u,Uint16 l,Uint16 r){
        auto& self=*static_cast<Pad*>(u);self.left=l;self.right=r;return true;
    }
    bool attach(){
        SDL_VirtualJoystickDesc d;SDL_INIT_INTERFACE(&d);
        d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.vendor_id=0x1234;d.product_id=0x5a06;d.name="Hybrid SDL fixture";
        d.naxes=static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);d.nbuttons=15;
        d.axis_mask=(1u<<static_cast<unsigned>(SDL_GAMEPAD_AXIS_COUNT))-1u;d.button_mask=(1u<<15)-1u;
        d.userdata=this;d.Rumble=rumble;d.RumbleTriggers=trigger;
        id=SDL_AttachVirtualJoystick(&d);joy=id?SDL_OpenJoystick(id):nullptr;
        return joy&&SDL_SetJoystickVirtualButton(joy,SDL_GAMEPAD_BUTTON_NORTH,true);
    }
    bool detach(){if(joy){SDL_CloseJoystick(joy);joy=nullptr;}auto old=id;id=0;return SDL_DetachVirtualJoystick(old);}
};
struct Enumeration {
    std::vector<IGameInputDevice*> devices;
    ~Enumeration(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(GameInputCallbackToken,void* context,IGameInputDevice* device,
        uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){
        if(now&GameInputDeviceConnected){device->AddRef();static_cast<Enumeration*>(context)->devices.push_back(device);}
    }
    bool collect(IGameInput* input){
        GameInputCallbackToken token=0;
        return input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
            GameInputBlockingEnumeration,this,callback,&token)==S_OK&&token&&input->UnregisterCallback(token,1000000);
    }
};
template<class F>bool waitFor(F&& f){for(unsigned i=0;i<500;++i){if(f())return true;SDL_Delay(2);}return f();}
int main(int argc,char** argv){
    CHECK(argc==2);
    const bool manual=std::strcmp(argv[1],"manual")==0,reverse=std::strcmp(argv[1],"reverse")==0;
    const bool adaptive=std::strcmp(argv[1],"adaptive")==0;
    CHECK(manual||reverse||adaptive||std::strcmp(argv[1],"conservative")==0);
    SDL_SetMainReady();CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
    Pad pad;CHECK(pad.attach());
    if(adaptive){
        CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_NORTH,false));
        CHECK(SDL_SetJoystickVirtualAxis(pad.joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MIN));
        CHECK(SDL_SetJoystickVirtualAxis(pad.joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN));
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",L"controlled"));
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_BUTTONS",L"0"));
    }
    SDL_UpdateJoysticks();
    wchar_t ini[MAX_PATH]{};
    const auto length=GetFullPathNameW(L"gameinput.ini",MAX_PATH,ini,nullptr);
    CHECK(length&&length<MAX_PATH);
    CHECK(WritePrivateProfileStringW(L"Backend",L"Mode",L"Hybrid",ini));
    CHECK(WritePrivateProfileStringW(L"Backend",L"Priority",reverse?L"SDL3,XInput":L"XInput,SDL3",ini));
    CHECK(WritePrivateProfileStringW(L"SDL3",L"ShareSDL",L"true",ini));
    if(adaptive){
        CHECK(WritePrivateProfileStringW(L"Hybrid",L"Correlation",L"Adaptive",ini));
        CHECK(WritePrivateProfileStringW(L"Hybrid",L"PairedOwner",L"Secondary",ini));
    }
    if(manual){
        CHECK(WritePrivateProfileStringW(L"Hybrid",L"ManualOwnership",L"true",ini));
        CHECK(WritePrivateProfileStringW(L"Hybrid",L"PrimaryExclude",L"2",ini));
        const auto id=std::to_wstring(pad.id);
        CHECK(WritePrivateProfileStringW(L"Hybrid",L"SecondaryInclude",id.c_str(),ini));
    }
    auto dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");auto backend=proc<ReadBackend>(dll,"GameInputUnifiedGetBackend");
    CHECK(factory&&pump&&shutdown&&backend);
    IGameInput* input=nullptr;UINT32 selected=0;
    CHECK(factory(&input)==S_OK&&input&&backend(&selected)==S_OK&&selected==3);
    CHECK(pump()==S_OK);
    Enumeration list;CHECK(list.collect(input)&&list.devices.size()==(reverse?1u:2u));
    IGameInputDevice* x=nullptr;IGameInputDevice* s=nullptr;
    unsigned xCount=0,sCount=0;
    for(auto* device:list.devices){
        auto info=device->GetDeviceInfo();CHECK(info);
        if(info->vendorId==0){++xCount;x=device;}
        else if(info->vendorId==0x1234){++sCount;s=device;}
        else CHECK(false);
        IGameInputReading* r=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,device,&r)==S_OK&&r);
        GameInputGamepadState state{};CHECK(r->GetGamepadState(&state));
        if(info->vendorId==0)CHECK(adaptive?state.buttons==0:(state.buttons==GameInputGamepadA||state.buttons==GameInputGamepadB));
        IGameInputReading* next=nullptr;
        CHECK(input->GetNextReading(r,GameInputKindGamepad,device,&next)==GAMEINPUT_E_READING_NOT_FOUND&&!next);
        r->Release();
    }
    CHECK(xCount==(reverse?0u:manual?1u:2u)&&sCount==((manual||reverse)?1u:0u));
    if(x){GameInputRumbleParams vibration{.1f,.2f,.3f,.4f};x->SetRumbleState(&vibration);CHECK(pump()==S_OK);CHECK(pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0);x->SetRumbleState(nullptr);CHECK(pump()==S_OK);}
    if(s){
        GameInputRumbleParams vibration{.1f,.2f,.3f,.4f};s->SetRumbleState(&vibration);
        CHECK(waitFor([&]{return pad.low==6554&&pad.high==13107&&pad.left==19661&&pad.right==26214;}));
        s->SetRumbleState(nullptr);CHECK(waitFor([&]{return pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0;}));
    }
    if(manual){
        CHECK(pad.detach());CHECK(waitFor([&]{return !(s->GetDeviceStatus()&GameInputDeviceConnected);}));
        Enumeration restored;CHECK(restored.collect(input)&&restored.devices.size()==2);
        for(auto* d:restored.devices)CHECK(d->GetDeviceInfo()->vendorId==0);
        IGameInputReading* stale=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,s,&stale)==GAMEINPUT_E_DEVICE_DISCONNECTED&&!stale);
    }
    if(adaptive){
        // Feed the same four distinctive actions to the synthetic X slot
        // and actual SDL virtual pad, with a known short transport delay.
        const wchar_t* codes[]={L"A",L"B",L"X",L"Y"};
        const int buttons[]={SDL_GAMEPAD_BUTTON_SOUTH,SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH};
        for(unsigned i=0;i<4;++i){
            CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_BUTTONS",codes[i]));
            SDL_Delay(25);
            CHECK(SDL_SetJoystickVirtualButton(pad.joy,buttons[i],true));
            SDL_Delay(440);
            if(i<3){
                CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_BUTTONS",L"0"));SDL_Delay(25);
                CHECK(SDL_SetJoystickVirtualButton(pad.joy,buttons[i],false));SDL_Delay(440);
            }
        }
        // While the last button is held the owners must remain primary.
        Enumeration held;CHECK(held.collect(input)&&held.devices.size()==2);
        for(auto* d:held.devices)CHECK(d->GetDeviceInfo()->vendorId==0);
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_BUTTONS",L"0"));SDL_Delay(25);
        CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_NORTH,false));SDL_Delay(450);
        Enumeration mixed;CHECK(mixed.collect(input)&&mixed.devices.size()==2);
        IGameInputDevice* transferred=nullptr;unsigned nativeCount=0;
        for(auto* d:mixed.devices){if(d->GetDeviceInfo()->vendorId==0x1234)transferred=d;else if(d->GetDeviceInfo()->vendorId==0)++nativeCount;}
        CHECK(transferred&&nativeCount==1);
        unsigned staleCount=0;
        for(auto* d:list.devices)if(!(d->GetDeviceStatus()&GameInputDeviceConnected))++staleCount;
        CHECK(staleCount==1);
        GameInputRumbleParams vibration{.1f,.2f,.3f,.4f};transferred->SetRumbleState(&vibration);
        CHECK(waitFor([&]{return pad.low==6554&&pad.high==13107&&pad.left==19661&&pad.right==26214;}));
        transferred->SetRumbleState(nullptr);CHECK(waitFor([&]{return pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0;}));
        CHECK(pad.detach());CHECK(waitFor([&]{return !(transferred->GetDeviceStatus()&GameInputDeviceConnected);}));
        Enumeration restored;CHECK(restored.collect(input)&&restored.devices.size()==2);
        for(auto* d:restored.devices)CHECK(d->GetDeviceInfo()->vendorId==0);
        IGameInputReading* stale=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,transferred,&stale)==GAMEINPUT_E_DEVICE_DISCONNECTED&&!stale);
        std::puts("Adaptive correlated route, neutral handoff, rumble and revocation PASS");
    }
    // Let the conservative probe emit a heartbeat after expected no-new-reading calls.
    if(!manual&&!reverse&&!adaptive)SDL_Delay(5200);
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE);
    CHECK(backend(&selected)==S_FALSE&&selected==0);
    CHECK(SDL_WasInit(SDL_INIT_GAMEPAD)&SDL_INIT_GAMEPAD);
    input->Release();
    if(pad.id)CHECK(pad.detach());
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);SDL_Quit();FreeLibrary(dll);
    std::printf("Hybrid real SDL virtual + XInput fixture %s PASS\n",argv[1]);
    return 0;
}
