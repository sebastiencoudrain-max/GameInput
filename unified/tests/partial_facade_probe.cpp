// Independent SDK consumer. Runs against fixture-only transport, never shipped.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <vector>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"partial facade FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
struct Enumeration {
    std::vector<IGameInputDevice*> devices;
    unsigned disconnected=0;
    ~Enumeration(){for(auto* d:devices)d->Release();}
    static void CALLBACK callback(GameInputCallbackToken,void* context,IGameInputDevice* device,
        uint64_t,GameInputDeviceStatus now,GameInputDeviceStatus previous){
        auto& self=*static_cast<Enumeration*>(context);
        if(now&GameInputDeviceConnected){device->AddRef();self.devices.push_back(device);}
        else if(previous&GameInputDeviceConnected)++self.disconnected;
    }
};
static bool state(IGameInput* input,IGameInputDevice* device,GameInputGamepadButtons button){
    IGameInputReading* reading=nullptr;
    const auto hr=input->GetCurrentReading(GameInputKindGamepad,device,&reading);
    GameInputGamepadState pad{};
    const bool ok=hr==S_OK&&reading&&reading->GetGamepadState(&pad)&&pad.buttons==button;
    if(reading)reading->Release();
    return ok;
}
static bool unavailable(IGameInput* input,IGameInputDevice* device){
    IGameInputReading* reading=nullptr;
    const auto hr=input->GetCurrentReading(GameInputKindGamepad,device,&reading);
    if(reading)reading->Release();
    return FAILED(hr)&&!reading;
}
int main(){
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",L"partial"));
    auto dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    const auto factory=proc<Factory>(dll,"GameInputCreate");
    const auto pump=proc<Command>(dll,"GameInputUnifiedPump");
    const auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);
    IGameInput* input=nullptr;CHECK(factory(&input)==S_OK&&input&&pump()==S_OK);
    Enumeration list;GameInputCallbackToken token=0;
    CHECK(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputBlockingEnumeration,&list,Enumeration::callback,&token)==S_OK&&token);
    CHECK(list.devices.size()==2);
    auto* a=list.devices[0];auto* b=list.devices[1];
    CHECK(state(input,a,GameInputGamepadA)&&state(input,b,GameInputGamepadB));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT1",L"error"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"x"));
    CHECK(FAILED(pump()));
    CHECK(state(input,a,GameInputGamepadX)&&state(input,nullptr,GameInputGamepadX)&&unavailable(input,b));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"off")&&FAILED(pump()));
    CHECK(unavailable(input,a)&&unavailable(input,b)); // no good current sample
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"y"));
    Sleep(130);CHECK(FAILED(pump())&&unavailable(input,a)); // replacement withheld
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT1",L"")&&pump()==S_OK);
    CHECK(input->UnregisterCallback(token,1000000));
    CHECK(list.disconnected==1&&list.devices.size()==3);
    CHECK(list.devices.back()!=a&&unavailable(input,a));
    CHECK(state(input,list.devices.back(),GameInputGamepadY)&&state(input,b,GameInputGamepadB));
    CHECK(shutdown()==S_OK);
    input->Release();
    std::puts("Partial facade fresh reads, stale rejection and topology reconciliation PASS");
    return 0;
}
