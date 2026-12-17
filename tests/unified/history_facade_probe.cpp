// Independent archived SDK v0 consumer. Runs only with the synthetic DLL.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include <cstdio>
#include <cstring>
#include <vector>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
bool VerifyHistoryV1(IUnknown* base,IUnknown* reference,IUnknown* a,IUnknown* b,HRESULT expected,HRESULT tooOld);
template<class T>T proc(HMODULE dll,const char* name){
    auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));
    std::memcpy(&p,&raw,sizeof(p));return p;
}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"history facade FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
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
static IGameInputReading* current(IGameInput* input,IGameInputDevice* device,GameInputGamepadButtons button){
    IGameInputReading* r=nullptr;GameInputGamepadState state{};
    if(input->GetCurrentReading(GameInputKindGamepad,device,&r)==S_OK&&r&&r->GetGamepadState(&state)&&state.buttons==button)return r;
    if(r)r->Release();return nullptr;
}
static bool adjacent(IGameInput* input,IGameInputReading* ref,IGameInputDevice* filter,bool next,HRESULT expected){
    IGameInputReading* out=nullptr;
    auto hr=next?input->GetNextReading(ref,GameInputKindGamepad,filter,&out)
                :input->GetPreviousReading(ref,GameInputKindGamepad,filter,&out);
    const bool ok=hr==expected&&((hr==S_OK)==(out!=nullptr));
    if(out)out->Release();
    if(!ok)std::fprintf(stderr,"adjacent expected %08lx got %08lx\n",static_cast<unsigned long>(expected),static_cast<unsigned long>(hr));
    return ok;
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
        GameInputBlockingEnumeration,&list,Enumeration::callback,&token)==S_OK&&token&&list.devices.size()==2);
    // Identify slots by their distinct fixture states, never callback order.
    auto* a=list.devices[0];auto* b=list.devices[1];
    auto* quiet=current(input,a,GameInputGamepadA);
    if(!quiet){a=list.devices[1];b=list.devices[0];quiet=current(input,a,GameInputGamepadA);}
    auto* initialB=current(input,b,GameInputGamepadB);
    CHECK(quiet&&initialB);
    CHECK(adjacent(input,quiet,a,true,GAMEINPUT_E_READING_NOT_FOUND));
    for(unsigned i=0;i<600;++i){
        CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT1",i%2?L"y":L"x")&&pump()==S_OK);
        auto* r=current(input,b,i%2?GameInputGamepadY:GameInputGamepadX);CHECK(r);r->Release();
    }
    auto* same=current(input,a,GameInputGamepadA);CHECK(same==quiet);same->Release();
    CHECK(adjacent(input,quiet,a,true,GAMEINPUT_E_READING_NOT_FOUND));
    CHECK(adjacent(input,quiet,a,false,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(adjacent(input,quiet,nullptr,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(adjacent(input,quiet,b,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(adjacent(input,initialB,b,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(VerifyHistoryV1(input,quiet,a,b,GAMEINPUT_E_READING_NOT_FOUND,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    // Unavailable is not fresh and cannot obtain the special end-of-stream.
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"error")&&FAILED(pump()));
    CHECK(adjacent(input,quiet,a,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"x")&&pump()==S_OK);
    auto* wake=current(input,a,GameInputGamepadX);CHECK(wake&&wake!=quiet);
    CHECK(adjacent(input,quiet,a,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(adjacent(input,wake,a,true,GAMEINPUT_E_READING_NOT_FOUND));
    CHECK(adjacent(input,wake,nullptr,false,S_OK));
    // Physical disappearance in the fixture, followed by new generation.
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"off")&&pump()==S_OK);
    CHECK(list.disconnected==1);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",L"x"));
    Sleep(130);CHECK(pump()==S_OK&&list.devices.size()==3);
    auto* a2=list.devices.back();CHECK(a2!=a);
    auto* replacement=current(input,a2,GameInputGamepadX);CHECK(replacement&&replacement!=wake);
    CHECK(adjacent(input,quiet,a2,true,GAMEINPUT_E_REFERENCE_READING_TOO_OLD));
    CHECK(adjacent(input,replacement,a2,true,GAMEINPUT_E_READING_NOT_FOUND));
    CHECK(input->UnregisterCallback(token,1000000));
    replacement->Release();wake->Release();quiet->Release();initialB->Release();
    CHECK(shutdown()==S_OK);input->Release();
    std::puts("Unified SDK v0/v1 quiet current after 600 changes, filtering and reconnect PASS");
    return 0;
}
