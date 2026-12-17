#include "../../../backends/xinput/integration/configuration.h"
#include <cassert>
#include <cstdio>
int main() {
    const wchar_t* vars[]={L"GAMEINPUT2XINPUT_MULTIPAD",L"GAMEINPUT2XINPUT_HOTPLUG",L"GAMEINPUT2XINPUT_LOG",L"GAMEINPUT2XINPUT_HOTPLUG_INTERVAL"};
    for(auto key:vars) assert(SetEnvironmentVariableW(key,nullptr));
    auto s=configuration::Load(nullptr);
    assert(!s.multi && !s.hotplug && s.logging && s.interval==100);
    wchar_t dir[MAX_PATH]{}, path[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH,dir)>0);
    assert(GetTempFileNameW(dir,L"gic",0,path));
    assert(WritePrivateProfileStringW(L"General",L"MultiPad",L"true",path));
    assert(WritePrivateProfileStringW(L"Hotplug",L"Enabled",L"yes",path));
    assert(WritePrivateProfileStringW(L"Hotplug",L"PollingInterval",L"250",path));
    assert(WritePrivateProfileStringW(L"Logging",L"Enabled",L"false",path));
    s=configuration::Load(path);
    assert(s.multi && s.hotplug && !s.logging && s.interval==250);
    assert(SetEnvironmentVariableW(vars[0],L"0"));
    assert(SetEnvironmentVariableW(vars[1],L"0"));
    assert(SetEnvironmentVariableW(vars[2],L"1"));
    assert(SetEnvironmentVariableW(vars[3],L"50"));
    s=configuration::Load(path);
    assert(!s.multi && !s.hotplug && s.logging && s.interval==50);
    assert(SetEnvironmentVariableW(vars[3],L"999999999999999999999"));
    assert(configuration::Load(path).interval==250);
    for(auto key:vars) assert(SetEnvironmentVariableW(key,nullptr));
    assert(WritePrivateProfileStringW(L"Hotplug",L"PollingInterval",L"24",path));
    assert(configuration::Load(path).interval==100);
    assert(configuration::Interval(L"25",100)==25);
    assert(configuration::Interval(L"5000",100)==5000);
    assert(configuration::Interval(L"5001",100)==100);
    assert(configuration::Interval(L"-1",100)==100);
    assert(configuration::Interval(L"100ms",100)==100);
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,path);
    assert(DeleteFileW(path));
    std::puts("INI defaults, per-file settings, environment precedence and interval bounds passed.");
}
