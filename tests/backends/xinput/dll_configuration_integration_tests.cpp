#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/gameinput.h"
#include <windows.h>
#include <cstdio>
#include <string>
using CreateFn=HRESULT(WINAPI*)(IGameInput**);
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d: %s (Win32 %lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
void CALLBACK Count(GameInputCallbackToken,void* context,IGameInputDevice*,uint64_t,
    GameInputDeviceStatus,GameInputDeviceStatus){++*static_cast<unsigned*>(context);}
int Exercise(const std::wstring& path,bool multi){
    HMODULE module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    CHECK(module);
    auto create=reinterpret_cast<CreateFn>(GetProcAddress(module,"GameInputCreate"));
    CHECK(create);
    IGameInput* input=nullptr;CHECK(SUCCEEDED(create(&input))&&input);
    unsigned calls=0;GameInputCallbackToken token=0;
    CHECK(SUCCEEDED(input->RegisterDeviceCallback(nullptr,GameInputKindGamepad,GameInputDeviceConnected,
        GameInputNoEnumeration,&calls,Count,&token))&&token);
    CHECK(calls==(multi?0u:1u));
    if(multi){input->StopCallback(token);CHECK(input->UnregisterCallback(token,1000000));}
    input->Release();
    CHECK(FreeLibrary(module));
    HMODULE mapped=nullptr;
    CHECK(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        reinterpret_cast<LPCWSTR>(create),&mapped)||mapped!=module);
    return 0;
}
int wmain(int argc,wchar_t** argv){
    CHECK(argc==2);
    wchar_t original[32768]{},source[32768]{},temp[MAX_PATH]{},root[MAX_PATH]{};
    DWORD n=GetCurrentDirectoryW(32768,original);CHECK(n&&n<32768);
    n=GetFullPathNameW(argv[1],32768,source,nullptr);CHECK(n&&n<32768);
    CHECK(GetTempPathW(MAX_PATH,temp)>0&&GetTempFileNameW(temp,L"gix",0,root));
    CHECK(DeleteFileW(root)&&CreateDirectoryW(root,nullptr));
    const std::wstring base=root,a=base+L"\\jeu-\u00e9",b=base+L"\\game-b",cwd=base+L"\\cwd";
    CHECK(CreateDirectoryW(a.c_str(),nullptr)&&CreateDirectoryW(b.c_str(),nullptr)&&CreateDirectoryW(cwd.c_str(),nullptr));
    const auto dllA=a+L"\\gameinput.dll",dllB=b+L"\\gameinput.dll";
    CHECK(CopyFileW(source,dllA.c_str(),TRUE)&&CopyFileW(source,dllB.c_str(),TRUE));
    const auto iniA=a+L"\\gameinput2xinput.ini",iniB=b+L"\\gameinput2xinput.ini",iniC=cwd+L"\\gameinput2xinput.ini";
    auto write=[](const std::wstring& p,const wchar_t* section,const wchar_t* key,const wchar_t* v){
        return WritePrivateProfileStringW(section,key,v,p.c_str())!=FALSE;
    };
    CHECK(write(iniA,L"General",L"MultiPad",L"true")&&write(iniA,L"Logging",L"Enabled",L"true")&&
        write(iniA,L"Logging",L"Console",L"false"));
    CHECK(write(iniB,L"General",L"MultiPad",L"false")&&write(iniB,L"Logging",L"Enabled",L"false"));
    CHECK(write(iniC,L"General",L"MultiPad",L"false")&&write(iniC,L"Logging",L"Enabled",L"false"));
    for(auto key:{L"GAMEINPUT2XINPUT_MULTIPAD",L"GAMEINPUT2XINPUT_HOTPLUG",L"GAMEINPUT2XINPUT_LOG",
        L"GAMEINPUT2XINPUT_LOG_LEVEL",L"GAMEINPUT2XINPUT_HOTPLUG_INTERVAL"})CHECK(SetEnvironmentVariableW(key,nullptr));
    CHECK(SetCurrentDirectoryW(cwd.c_str()));
    for(unsigned i=0;i<20;++i){CHECK(Exercise(dllA,true)==0);CHECK(Exercise(dllB,false)==0);}
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",L"0"));
    CHECK(Exercise(dllA,false)==0);
    CHECK(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",nullptr));
    const auto logA=a+L"\\gameinput.log",logB=b+L"\\gameinput.log",logC=cwd+L"\\gameinput.log";
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    CHECK(GetFileAttributesExW(logA.c_str(),GetFileExInfoStandard,&attr)&&attr.nFileSizeLow>0);
    CHECK(GetFileAttributesW(logB.c_str())==INVALID_FILE_ATTRIBUTES);
    CHECK(GetFileAttributesW(logC.c_str())==INVALID_FILE_ATTRIBUTES);
    CHECK(SetCurrentDirectoryW(original));
    for(const auto& file:{dllA,dllB,iniA,iniB,iniC,logA})CHECK(DeleteFileW(file.c_str()));
    CHECK(RemoveDirectoryW(a.c_str())&&RemoveDirectoryW(b.c_str())&&RemoveDirectoryW(cwd.c_str())&&RemoveDirectoryW(base.c_str()));
    std::puts("41 load/unload cycles, Unicode DLL path, separate INIs and logs, CWD independence and env override passed.");
}
