#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <cstdio>
#include <cwchar>
using CreateFn=HRESULT(WINAPI*)(IGameInput**);
#define CHECK(x) do { if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);return 1;} } while(0)
void CALLBACK Noop(GameInputCallbackToken,void*,IGameInputDevice*,uint64_t,
    GameInputDeviceStatus,GameInputDeviceStatus){}
int wmain(int argc,wchar_t** argv)
{
    CHECK(argc==3);
    const bool pin=std::wcscmp(argv[2],L"--pinned")==0;
    CHECK(pin || std::wcscmp(argv[2],L"--unloadable")==0);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG",L"0"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",L"1"));
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_HOTPLUG",pin?L"1":L"0"));
    HMODULE dll=LoadLibraryW(argv[1]);CHECK(dll);
    auto create=reinterpret_cast<CreateFn>(GetProcAddress(dll,"GameInputCreate"));CHECK(create);
    IGameInput* input=nullptr;CHECK(SUCCEEDED(create(&input)) && input);
    GameInputCallbackToken token=0;
    CHECK(SUCCEEDED(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputNoEnumeration,nullptr,Noop,&token)) && token);
    Sleep(250); // exercise monitor with no assumptions about connected hardware
    input->StopCallback(token);
    CHECK(input->UnregisterCallback(token,1000000));
    input->Release();
    CHECK(FreeLibrary(dll));
    HMODULE still=nullptr;
    BOOL mapped=GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(create),&still);
    if(pin)CHECK(mapped && still==dll);
    else CHECK(!mapped || still!=dll);
    std::puts(pin?"Opt-in module remains pinned after FreeLibrary (by design).":"Default multi-mode DLL unloads normally.");
    return 0;
}
