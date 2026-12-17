// Independent archived SDK v0 consumer. Only used with the isolated fixture.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <vector>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
using Selection=HRESULT(WINAPI*)(UINT32*);
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"Held facade FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Enumeration {
    std::vector<IGameInputDevice*> devices;
    ~Enumeration(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(GameInputCallbackToken,void* context,IGameInputDevice* device,
        uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus){
        if(now&GameInputDeviceConnected){device->AddRef();static_cast<Enumeration*>(context)->devices.push_back(device);}
    }
};
static bool read(IGameInput* input,IGameInputDevice* device){
    IGameInputReading* r=nullptr;
    auto hr=input->GetCurrentReading(GameInputKindGamepad,device,&r);
    if(r)r->Release();return hr==S_OK&&r;
}
static bool active(unsigned index){
    wchar_t value[4]{};
    return GetEnvironmentVariableW(index==0?L"GAMEINPUT_UNIFIED_TEST_MOTOR0":L"GAMEINPUT_UNIFIED_TEST_MOTOR1",value,4)==1&&value[0]==L'1';
}
int main(){
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",L"connected"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_CAPTURE_RUMBLE",L"1"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_BACKEND",L"XInput"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_LOGGING",L"1"));
    auto dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    const auto factory=proc<Factory>(dll,"GameInputCreate");
    const auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    const auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    const auto backend=proc<Selection>(dll,"GameInputUnifiedGetBackend");
    CHECK(factory&&pump&&shutdown&&backend);
    IGameInput* input=nullptr;UINT32 selected=0;
    CHECK(factory(&input)==S_OK&&input&&backend(&selected)==S_OK&&selected==1);
    Enumeration list;GameInputCallbackToken token=0;
    CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputBlockingEnumeration,&list,Enumeration::callback,&token)==S_OK&&token&&list.devices.size()==2);
    CHECK(input->UnregisterCallback(token,1000000));
    auto* a=list.devices[0];auto* b=list.devices[1];
    GameInputRumbleParams vibration{.5f,.5f,0,0};
    a->SetRumbleState(&vibration);CHECK(pump()==S_OK&&active(0)&&!active(1));
    const auto begin=GetTickCount64();
    while(GetTickCount64()-begin<750){CHECK(read(input,a));Sleep(20);}
    CHECK(pump()==S_OK&&active(0)); // beyond 500 ms first pulse
    while(GetTickCount64()-begin<2400){
        CHECK(read(input,a));a->SetRumbleState(&vibration);Sleep(20);
    }
    CHECK(pump()==S_OK&&!active(0)); // cap 2000 ms; repeated starts cannot bypass
    a->SetRumbleState(nullptr);a->SetRumbleState(&vibration);
    CHECK(pump()==S_OK&&active(0)); // stop edge preserved across coalescing
    const auto next=GetTickCount64();
    while(GetTickCount64()-next<800){CHECK(read(input,b));Sleep(20);}
    CHECK(pump()==S_OK&&!active(0)&&!active(1)); // other device never grants credit
    a->SetRumbleState(nullptr);a->SetRumbleState(&vibration);
    CHECK(pump()==S_OK&&active(0));
    CHECK(shutdown()==S_OK&&!active(0));input->Release();
    std::puts("Held facade exact current-read credit, cap latch, stop edge, other-device isolation, environment precedence PASS");
}
