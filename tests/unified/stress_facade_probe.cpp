// Archived SDK v0; v1 is compiled in an independent translation unit.
#define NOMINMAX
#include <windows.h>
#include <v0/GameInput.h>
#include "stress_facade_common.hpp"
#include <cstdio>
#include <cstring>
#include <vector>
using Factory=HRESULT(WINAPI*)(IGameInput**);
using Command=HRESULT(WINAPI*)();
template<class T>T proc(HMODULE dll,const char* name){auto raw=GetProcAddress(dll,name);T p=nullptr;static_assert(sizeof(p)==sizeof(raw));std::memcpy(&p,&raw,sizeof(p));return p;}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"stress facade FAIL line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(){
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_XINPUT",L"partial"));
    auto dll=LoadLibraryW(L".\\gameinput.dll");CHECK(dll);
    const auto factory=proc<Factory>(dll,"GameInputCreate");const auto pump=proc<Command>(dll,"GameInputUnifiedPump");const auto shutdown=proc<Command>(dll,"GameInputUnifiedShutdown");
    CHECK(factory&&pump&&shutdown);IGameInput* input=nullptr;CHECK(factory(&input)==S_OK&&input&&pump()==S_OK);
    CHECK((checkDispatcher<IGameInput,IGameInputDispatcher>(input)));
    // Deterministic api_gap evidence for the public report (CreateDispatcher is no longer a gap in 1.1).
    IGameInputDevice* aggregate=nullptr;CHECK(input->CreateAggregateDevice(GameInputKindGamepad,&aggregate)==E_NOTIMPL&&!aggregate);
    // Longest gap name (35 characters): must reach the public report end to end.
    IGameInputDevice* byHandle=nullptr;CHECK(input->FindDeviceFromPlatformHandle(nullptr,&byHandle)==E_NOTIMPL&&!byHandle);
    // A dispatcher kept across reconnects and shutdown must remain a valid COM object.
    IGameInputDispatcher* retainedDispatcher=nullptr;CHECK(input->CreateDispatcher(&retainedDispatcher)==S_OK&&retainedDispatcher);
    StressShared shared{GAMEINPUT_E_DEVICE_DISCONNECTED,GAMEINPUT_E_READING_NOT_FOUND,GAMEINPUT_E_REFERENCE_READING_TOO_OLD,GAMEINPUT_E_DEVICE_NOT_FOUND};
    std::vector<std::thread> readers;
    for(unsigned i=0;i<4;++i)readers.emplace_back([&,i]{
        stressReader<IGameInput,IGameInputReading,GameInputGamepadState>(input,GameInputKindGamepad,shared,shared.v0Reads,[i](IGameInputReading* r,StressShared& s){
            if(r->GetKeyCount()!=0)s.failed=true;
            if(i==0){IGameInputDevice* device=nullptr;r->GetDevice(&device);if(!device){s.failed=true;return;}
                GameInputBatteryState battery{};device->GetBatteryState(&battery);
                GameInputRumbleParams vibration{.1f,.2f,0.0f,0.0f};device->SetRumbleState(&vibration);device->SetRumbleState(nullptr);device->Release();}
        });
    });
    for(unsigned i=0;i<2;++i)readers.emplace_back([&]{StressV1(input,shared);});
    const auto readyDeadline=GetTickCount64()+10000u;
    while(shared.ready<6&&!shared.failed&&GetTickCount64()<readyDeadline)Sleep(1);
    if(shared.ready!=6)shared.failed=true;
    shared.go=true;
    const auto end=GetTickCount64()+8000u;
    unsigned iteration=0;
    while(!shared.failed&&GetTickCount64()<end){
        // Keep one pad active while the second changes and disconnects.
        const auto phase=iteration%40u;
        if(!SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT0",phase<8?L"off":L"x")||
           !SetEnvironmentVariableW(L"GAMEINPUT_UNIFIED_TEST_SLOT1",iteration%2?L"y":L"x")||pump()!=S_OK){shared.failed=true;break;}
        ++iteration;Sleep(20);
    }
    const auto close=shutdown();shared.closingDone=true;
    for(auto& reader:readers)reader.join();
    CHECK(!retainedDispatcher->Dispatch(1000)&&retainedDispatcher->Release()==0);
    input->Release();
    CHECK(close==S_OK&&!shared.failed&&shared.postClose==6&&shared.v0Reads>0&&shared.v1Reads>0&&iteration>20);
    std::printf("SDK v0/v1 dispatcher contract PASS (no queued work, never-signaled caller-owned wait handle)\n");
    std::printf("Concurrent SDK v0/v1 stress PASS v0_reads=%llu v1_reads=%llu post_close=%u frames=%u\n",shared.v0Reads.load(),shared.v1Reads.load(),shared.postClose.load(),iteration);
    std::printf("Fixture GetCurrentReading call p50_bucket_us=%u p99_bucket_us=%u (5001 means >5000; not physical latency)\n",shared.percentile(50),shared.percentile(99));
    return 0;
}
