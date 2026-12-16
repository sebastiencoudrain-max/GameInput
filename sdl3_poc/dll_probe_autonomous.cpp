// Independent archived SDK v0 consumer. One subprocess per SDL ownership
// scenario. All motor commands target the exact virtual fixture instance.
#define NOMINMAX
#define SDL_MAIN_HANDLED
#include <windows.h>
#include <v0/GameInput.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
bool ProbeV1Autonomous(IUnknown*,IUnknown*,SDL_Joystick*);
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"autonomous FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
template<class T> T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
template<class F> bool waitFor(F&& f){
    for(unsigned i=0;i<500;++i){if(f())return true;SDL_Delay(2);}
    return f();
}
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
        d.type=SDL_JOYSTICK_TYPE_GAMEPAD;d.vendor_id=0x1234;d.product_id=0x5a06;d.name="SDL3 autonomous probe";
        d.naxes=static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);d.nbuttons=15;
        d.axis_mask=(1u<<static_cast<unsigned>(SDL_GAMEPAD_AXIS_COUNT))-1u;d.button_mask=(1u<<15)-1u;
        d.userdata=this;d.Rumble=rumble;d.RumbleTriggers=trigger;
        id=SDL_AttachVirtualJoystick(&d);joy=id?SDL_OpenJoystick(id):nullptr;
        return joy&&SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_LEFT_TRIGGER,SDL_JOYSTICK_AXIS_MIN)&&
            SDL_SetJoystickVirtualAxis(joy,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,SDL_JOYSTICK_AXIS_MIN);
    }
    bool detach(){if(joy){SDL_CloseJoystick(joy);joy=nullptr;}if(!id)return true;auto old=id;id=0;return SDL_DetachVirtualJoystick(old);}
};
struct Observations {
    IGameInput* input{};
    IGameInputDevice* device{};
    Command pump{},shutdown{};
    DWORD mainThread=GetCurrentThreadId();
    std::atomic<unsigned> arrivals{0},departures{0},reads{0};
    std::atomic<bool> good{true};
    std::atomic<DWORD> callbackThread{0};
    static void CALLBACK topology(GameInputCallbackToken,void* context,IGameInputDevice* d,uint64_t,
        GameInputDeviceStatus now,GameInputDeviceStatus before){
        auto& self=*static_cast<Observations*>(context);
        auto info=d->GetDeviceInfo();
        if(!info||info->vendorId!=0x1234||info->productId!=0x5a06)return;
        if(GetCurrentThreadId()==self.mainThread)self.good=false;
        if((now&GameInputDeviceConnected)&&!(before&GameInputDeviceConnected))++self.arrivals;
        else if((before&GameInputDeviceConnected)&&!(now&GameInputDeviceConnected))++self.departures;
        else self.good=false;
    }
    static void CALLBACK reading(GameInputCallbackToken,void* context,IGameInputReading* r,bool overrun){
        auto& self=*static_cast<Observations*>(context);
        self.callbackThread=GetCurrentThreadId();
        if(self.callbackThread==self.mainThread||overrun)self.good=false;
        IGameInputDevice* d=nullptr;r->GetDevice(&d);
        if(d!=self.device)self.good=false;
        IGameInputReading* current=nullptr;
        if(self.input->GetCurrentReading(GameInputKindGamepad,d,&current)!=S_OK||current!=r)self.good=false;
        if(current)current->Release();if(d)d->Release();
        if(self.pump()!=HRESULT_FROM_WIN32(ERROR_BUSY)||self.shutdown()!=HRESULT_FROM_WIN32(ERROR_BUSY))self.good=false;
        ++self.reads;
    }
};
struct BlockedCallback {
    std::atomic<bool> entered{false},resume{false},ended{false};
    static void CALLBACK read(GameInputCallbackToken,void* context,IGameInputReading*,bool){
        auto& self=*static_cast<BlockedCallback*>(context);
        self.entered=true;
        for(unsigned i=0;i<2000&&!self.resume;++i)SDL_Delay(1);
        self.ended=true;
    }
};
int main(int argc,char** argv){
    const bool shared=argc==2&&std::strcmp(argv[1],"--shared")==0;
    const bool game=argc==2&&std::strcmp(argv[1],"--game-test")==0;
    CHECK(argc==1||shared||game);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_EXPERIMENTAL",game?nullptr:L"1"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_AUTONOMOUS",game?nullptr:L"1"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_SHARE_SDL",L"0"));
    Uint32 sentinel=0;
    if(shared){
        SDL_SetMainReady();CHECK(SDL_InitSubSystem(SDL_INIT_GAMEPAD));
        sentinel=SDL_RegisterEvents(1);CHECK(sentinel&&sentinel!=static_cast<Uint32>(-1));
        SDL_Event event{};event.type=sentinel;CHECK(SDL_PushEvent(&event));
    }
    HMODULE dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    auto factory=proc<Factory>(dll,"GameInputCreate");auto shutdown=proc<Command>(dll,"GameInputSDL3Shutdown");auto pump=proc<Command>(dll,"GameInputSDL3Pump");
    CHECK(factory&&shutdown&&pump);
    IGameInput* input=nullptr;
    if(shared){
        CHECK(factory(&input)==HRESULT_FROM_WIN32(ERROR_BUSY)&&!input);
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT2SDL3_SHARE_SDL",L"1"));
    }
    CHECK(factory(&input)==S_OK&&input);
    Observations observation{};observation.input=input;observation.pump=pump;observation.shutdown=shutdown;
    GameInputCallbackToken topology=0,readingToken=0;
    CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,GameInputNoEnumeration,&observation,Observations::topology,&topology)==S_OK&&topology);
    Pad pad;CHECK(pad.attach());
    // No GameInput call while waiting for autonomous arrival.
    CHECK(waitFor([&]{return observation.arrivals==1;})&&observation.good);
    IGameInputReading* initial=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,nullptr,&initial)==S_OK&&initial);
    IGameInputDevice* device=nullptr;initial->GetDevice(&device);CHECK(device);
    const auto* info=device->GetDeviceInfo();CHECK(info&&info->vendorId==0x1234&&info->productId==0x5a06&&std::memcmp(&info->deviceId,&pad.id,sizeof(pad.id))==0);
    observation.device=device;
    CHECK(input->RegisterReadingCallback(device,GameInputKindGamepad,0,&observation,Observations::reading,&readingToken)==S_OK&&readingToken);
    CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_SOUTH,true));
    // No explicit pump/read: callback must occur on worker.
    CHECK(waitFor([&]{return observation.reads==1;})&&observation.good&&observation.callbackThread!=0);
    CHECK(input->UnregisterCallback(readingToken,0));
    CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_SOUTH,false));
    SDL_Delay(40);CHECK(observation.reads==1);
    CHECK(ProbeV1Autonomous(static_cast<IUnknown*>(input),static_cast<IUnknown*>(device),pad.joy));
    if(game){
        BlockedCallback block;GameInputCallbackToken token=0;
        CHECK(input->RegisterReadingCallback(device,GameInputKindGamepad,0,&block,BlockedCallback::read,&token)==S_OK&&token);
        CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_NORTH,true));
        CHECK(waitFor([&]{return block.entered.load();}));
        // Worker is inside a client callback; a client reading cached state
        // must not depend on that worker executing a new command.
        IGameInputReading* cached=nullptr;
        CHECK(input->GetCurrentReading(GameInputKindGamepad,device,&cached)==S_OK&&cached);
        cached->Release();
        CHECK(!input->UnregisterCallback(token,20000)&&!block.ended);
        block.resume=true;CHECK(waitFor([&]{return block.ended.load();}));
        CHECK(input->UnregisterCallback(token,1000000));
        CHECK(SDL_SetJoystickVirtualButton(pad.joy,SDL_GAMEPAD_BUTTON_NORTH,false));
        std::puts("SDL game-test cached read and bounded unregister PASS");
    }
    std::atomic<unsigned> failures{0},successes{0};
    std::vector<std::thread> clients;
    for(unsigned t=0;t<6;++t)clients.emplace_back([&]{
        IGameInput* local=nullptr;
        if(factory(&local)!=S_OK||!local){++failures;return;}
        for(unsigned i=0;i<200;++i){
            IGameInputReading* r=nullptr;IGameInputDevice* found=nullptr;
            const auto hr=local->GetCurrentReading(GameInputKindGamepad,device,&r);
            const auto fh=local->FindDeviceFromId(&info->deviceId,&found);
            GameInputGamepadState state{};
            if(hr!=S_OK||!r||!r->GetGamepadState(&state)||fh!=S_OK||found!=device)++failures;
            else ++successes;
            if(r)r->Release();if(found)found->Release();
        }
        local->Release();
    });
    for(auto& t:clients)t.join();
    CHECK(successes==1200&&failures==0);
    HRESULT foreign=S_OK;std::thread other([&]{foreign=shutdown();});other.join();CHECK(foreign==RPC_E_WRONG_THREAD);
    // Verify output serialization and correct virtual target.
    GameInputRumbleParams vibration{.1f,.2f,.3f,.4f};
    std::thread output([&]{device->SetRumbleState(&vibration);});output.join();
    CHECK(waitFor([&]{return pad.low==6554&&pad.high==13107&&pad.left==19661&&pad.right==26214;}));
    if(!shared){
        device->SetRumbleState(nullptr);CHECK(waitFor([&]{return pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0;}));
        CHECK(pad.detach());CHECK(waitFor([&]{return observation.departures==1;})&&observation.good);
        CHECK(!(device->GetDeviceStatus()&GameInputDeviceConnected));
    }
    CHECK(input->UnregisterCallback(topology,0));
    if(game){
        // A real game does not call the POC shutdown export. Keep the module
        // pinned until process exit, after fixtures and client contexts are
        // released. The runner must observe clean process termination.
        initial->Release();device->Release();input->Release();FreeLibrary(dll);
        std::puts("SDL game-test INI activation and process exit PASS");
        return 0;
    }
    CHECK(shutdown()==S_OK&&shutdown()==S_FALSE);
    CHECK(pump()==GAMEINPUT_E_DEVICE_DISCONNECTED);
    IGameInputReading* stale=nullptr;CHECK(input->GetCurrentReading(GameInputKindGamepad,device,&stale)==GAMEINPUT_E_DEVICE_DISCONNECTED&&!stale);
    GameInputGamepadState state{};CHECK(initial->GetGamepadState(&state));
    CHECK(!(device->GetDeviceStatus()&GameInputDeviceConnected));
    if(shared){
        // DLL closed its handles and stopped only its motors, but an
        // independent SDL owner still has its subsystem, fixture and event.
        CHECK(SDL_WasInit(SDL_INIT_GAMEPAD)&SDL_INIT_GAMEPAD);
        CHECK(SDL_JoystickConnected(pad.joy));
        CHECK(pad.low==0&&pad.high==0&&pad.left==0&&pad.right==0);
        SDL_Event event{};CHECK(SDL_PeepEvents(&event,1,SDL_GETEVENT,sentinel,sentinel)==1&&event.type==sentinel);
        CHECK(pad.detach());SDL_QuitSubSystem(SDL_INIT_GAMEPAD);SDL_Quit();
        std::puts("SDL shared-owner lifecycle PASS (reference, virtual pad, foreign event, stop)");
    }
    initial->Release();device->Release();input->Release();
    CHECK(FAILED(factory(&input))&&!input);
    FreeLibrary(dll);
    std::puts("SDL autonomous SDK v0/v1 PASS (1200 concurrent reads/finds, background callbacks, owner shutdown)");
    return 0;
}
