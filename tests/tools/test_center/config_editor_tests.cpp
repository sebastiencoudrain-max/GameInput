#include "../../../tools/test_center/config_report.h"
#include <cassert>
#include <cstdio>
int main(){
    wchar_t dir[MAX_PATH]{}, temp[MAX_PATH]{};
    assert(GetTempPathW(MAX_PATH,dir)>0);
    assert(GetTempFileNameW(dir,L"gic",0,temp));
    std::wstring path=temp;
    assert(WritePrivateProfileStringW(L"Custom",L"Keep",L"value",path.c_str()));
    configuration::Settings s;
    s.multi=true;s.hotplug=true;s.interval=250;s.logging=false;
    s.level=configuration::LogLevel::Debug;s.maxFileSizeMB=12;s.maxFiles=4;s.console=false;
    assert(config_editor::Save(path,s));
    assert(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",L"0"));
    auto read=configuration::Load(path.c_str(),false);
    assert(read.multi && read.hotplug && read.interval==250 && !read.logging);
    assert(read.level==s.level && read.maxFileSizeMB==12 && read.maxFiles==4 && !read.console);
    configuration::Origins origins;
    assert(!configuration::Load(path.c_str(),true,&origins).multi);
    assert(origins.multi==configuration::Origin::Environment);
    assert(origins.hotplug==configuration::Origin::Ini);
    assert(origins.level==configuration::Origin::Ini);
    assert(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",L"invalid"));
    assert(!configuration::Load(path.c_str(),true,&origins).multi);
    assert(origins.multi==configuration::Origin::InvalidEnvironment);
    assert(config_editor::Report(path).find(L"Invalid environment (legacy fallback)")!=std::wstring::npos);
    assert(config_editor::Report(path).find(L"Mode requested: Legacy")!=std::wstring::npos);
    assert(WritePrivateProfileStringW(L"Hotplug",L"PollingInterval",L"invalid",path.c_str()));
    assert(configuration::Load(path.c_str(),false,&origins).interval==100);
    assert(origins.interval==configuration::Origin::Default);
    assert(WritePrivateProfileStringW(L"Hotplug",L"PollingInterval",L"250",path.c_str()));
    wchar_t keep[32]{};
    GetPrivateProfileStringW(L"Custom",L"Keep",L"",keep,32,path.c_str());
    assert(!wcscmp(keep,L"value"));
    s.interval=0;
    assert(!config_editor::Save(path,s));
    assert(configuration::Load(path.c_str(),false).interval==250);
    assert(DeleteFileW(path.c_str()));
    assert(SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_MULTIPAD",nullptr));
    std::puts("Configuration editor round trip, unknown key retention, validation and environment isolation passed.");
}
