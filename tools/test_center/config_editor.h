#pragma once
#include "../../backends/xinput/integration/configuration.h"
#include <string>
#include <vector>

namespace config_editor {
inline std::wstring IniPath(const wchar_t* dll) {
    if(!dll||!*dll)return {};
    std::vector<wchar_t> path(32768);
    DWORD n=GetFullPathNameW(dll,static_cast<DWORD>(path.size()),path.data(),nullptr);
    if(!n || n>=path.size()) return {};
    DWORD a=GetFileAttributesW(path.data());
    if(a==INVALID_FILE_ATTRIBUTES || (a&FILE_ATTRIBUTE_DIRECTORY)) return {};
    std::wstring p(path.data(),n);
    auto pos=p.find_last_of(L"\\/");
    if(pos==std::wstring::npos || p.size()<4 ||
       _wcsicmp(p.c_str()+p.size()-4,L".dll")) return {};
    return p.substr(0,pos+1)+L"gameinput2xinput.ini";
}
inline const wchar_t* LevelName(configuration::LogLevel level) {
    switch(level) {
    case configuration::LogLevel::Off:return L"Off";
    case configuration::LogLevel::Error:return L"Error";
    case configuration::LogLevel::Warning:return L"Warning";
    case configuration::LogLevel::Debug:return L"Debug";
    case configuration::LogLevel::Trace:return L"Trace";
    default:return L"Info";
    }
}
// Save to a sibling temporary file and replace only after all writes succeed.
// Keep unknown sections/keys by copying the original first.
inline bool Save(const std::wstring& path,const configuration::Settings& s) {
    if(path.empty() || s.interval<25 || s.interval>5000 ||
       s.maxFileSizeMB<1 || s.maxFileSizeMB>100 || s.maxFiles>9) return false;
    auto directory=path.substr(0,path.find_last_of(L"\\/")+1);
    wchar_t temp[MAX_PATH]{};
    if(directory.size()>=MAX_PATH-14 || !GetTempFileNameW(directory.c_str(),L"gic",0,temp)) return false;
    DWORD attrs=GetFileAttributesW(path.c_str());
    bool ok=true;
    if(attrs!=INVALID_FILE_ATTRIBUTES) ok=CopyFileW(path.c_str(),temp,FALSE)!=FALSE;
    else if(GetLastError()!=ERROR_FILE_NOT_FOUND) ok=false;
    auto write=[&](const wchar_t* section,const wchar_t* key,const wchar_t* value){
        if(ok) ok=WritePrivateProfileStringW(section,key,value,temp)!=FALSE;
    };
    auto flag=[](bool v){return v?L"true":L"false";};
    write(L"General",L"MultiPad",flag(s.multi));
    write(L"Hotplug",L"Enabled",flag(s.hotplug));
    write(L"Hotplug",L"PollingInterval",std::to_wstring(s.interval).c_str());
    write(L"Logging",L"Enabled",flag(s.logging));
    write(L"Logging",L"Level",LevelName(s.level));
    write(L"Logging",L"MaxFileSizeMB",std::to_wstring(s.maxFileSizeMB).c_str());
    write(L"Logging",L"MaxFiles",std::to_wstring(s.maxFiles).c_str());
    write(L"Logging",L"Console",flag(s.console));
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,temp);
    if(ok) ok=MoveFileExW(temp,path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!ok) DeleteFileW(temp);
    return ok;
}
}
