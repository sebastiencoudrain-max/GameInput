#pragma once
#include "sdl_backend.hpp"
#include "diagnostics.hpp"

namespace gi_sdl {
struct JoystickInfo {
    std::uint32_t id{};
    std::uint16_t vendor{},product{};
    bool mapped=false;
    std::string name;
};
struct JoystickInventory {
    bool complete=false;
    std::map<std::uint32_t,JoystickInfo> devices;
};
// Inventory without opening unmapped devices or reading private paths/serials.
// SDL's inventory is still an abstraction, not direct Linux HID enumeration.
inline JoystickInventory joystickInventory() {
    JoystickLock lock;
    JoystickInventory result;
    int count=0;
    std::unique_ptr<SDL_JoystickID,SDLFree> ids(SDL_GetJoysticks(&count));
    if(!ids||count<0)return result;
    constexpr int maxJoysticks=64;
    result.complete=count<=maxJoysticks;
    for(int i=0;i<std::min(count,maxJoysticks);++i) {
        const auto id=ids.get()[i];
        if(!id){result.complete=false;continue;}
        JoystickInfo j{id,SDL_GetJoystickVendorForID(id),SDL_GetJoystickProductForID(id),
                       SDL_IsGamepad(id),safeText(SDL_GetJoystickNameForID(id))};
        if(!result.devices.emplace(id,std::move(j)).second)result.complete=false;
    }
    return result;
}
inline bool sameInventory(const JoystickInventory& a,const JoystickInventory& b) {
    if(a.complete!=b.complete||a.devices.size()!=b.devices.size())return false;
    for(const auto& item:a.devices) {
        auto it=b.devices.find(item.first);
        if(it==b.devices.end())return false;
        const auto& x=item.second;
        const auto& y=it->second;
        if(x.mapped!=y.mapped||x.vendor!=y.vendor||x.product!=y.product||x.name!=y.name)return false;
    }
    return true;
}
}
