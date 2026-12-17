#pragma once
#include "config_editor.h"
#include <sstream>
namespace config_editor {
inline const wchar_t* OriginName(configuration::Origin o) {
    switch(o) {
    case configuration::Origin::Ini:return L"INI";
    case configuration::Origin::Environment:return L"Environment";
    case configuration::Origin::InvalidEnvironment:return L"Invalid environment (legacy fallback)";
    default:return L"Default";
    }
}
inline std::wstring Report(const std::wstring& path) {
    configuration::Origins origins;
    const auto stored=configuration::Load(path.c_str(),false);
    const auto effective=configuration::Load(path.c_str(),true,&origins);
    std::wostringstream out;
    out<<L"CONFIGURATION RESOLUTION (preview)\r\n"<<path
       <<L"\r\nEnvironment = current Test Center process, not a running game."
       <<L"\r\nChanges after DLL initialization require restart.\r\n\r\n";
    auto row=[&](const wchar_t* name,const std::wstring& a,const std::wstring& b,configuration::Origin o) {
        out<<name<<L"\r\n  INI/default: "<<a<<L" | Resolved: "<<b<<L" | "<<OriginName(o)<<L"\r\n";
    };
    auto flag=[](bool b){return b?L"true":L"false";};
    row(L"MultiPad",flag(stored.multi),flag(effective.multi),origins.multi);
    row(L"Hotplug.Enabled",flag(stored.hotplug),flag(effective.hotplug),origins.hotplug);
    row(L"Hotplug.PollingInterval",std::to_wstring(stored.interval),std::to_wstring(effective.interval),origins.interval);
    row(L"Logging.Enabled",flag(stored.logging),flag(effective.logging),origins.logging);
    row(L"Logging.Level",LevelName(stored.level),LevelName(effective.level),origins.level);
    row(L"Logging.MaxFileSizeMB",std::to_wstring(stored.maxFileSizeMB),std::to_wstring(effective.maxFileSizeMB),origins.maxFileSizeMB);
    row(L"Logging.MaxFiles",std::to_wstring(stored.maxFiles),std::to_wstring(effective.maxFiles),origins.maxFiles);
    row(L"Logging.Console",flag(stored.console),flag(effective.console),origins.console);
    out<<L"\r\nMode requested: "<<(!effective.multi?L"Legacy":effective.hotplug?L"Multi + autonomous":L"Multi call-driven")
       <<L"\r\nLogging requested: "<<flag(effective.logging&&effective.level!=configuration::LogLevel::Off)
       <<L"\r\nAutonomous startup and actual file writes are not verified by this preview.";
    return out.str();
}
}
