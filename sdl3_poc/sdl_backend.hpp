#pragma once
#include "backend_contract.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace gi_sdl {
using Clock=std::chrono::steady_clock;
inline std::uint64_t micros() noexcept {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(Clock::now().time_since_epoch()).count());
}
inline constexpr std::array<SDL_GamepadButton,14> sdlButtons{{
    SDL_GAMEPAD_BUTTON_START,SDL_GAMEPAD_BUTTON_BACK,SDL_GAMEPAD_BUTTON_SOUTH,
    SDL_GAMEPAD_BUTTON_EAST,SDL_GAMEPAD_BUTTON_WEST,SDL_GAMEPAD_BUTTON_NORTH,
    SDL_GAMEPAD_BUTTON_DPAD_UP,SDL_GAMEPAD_BUTTON_DPAD_DOWN,SDL_GAMEPAD_BUTTON_DPAD_LEFT,
    SDL_GAMEPAD_BUTTON_DPAD_RIGHT,SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
    SDL_GAMEPAD_BUTTON_LEFT_STICK,SDL_GAMEPAD_BUTTON_RIGHT_STICK
}};
inline Raw sample(SDL_Gamepad* pad) noexcept {
    Raw raw{};
    for(std::size_t i=0;i<raw.buttons.size();++i)
        raw.buttons[i]=SDL_GetGamepadButton(pad,sdlButtons[i]);
    raw.lx=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTX);
    raw.ly=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFTY);
    raw.rx=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTX);
    raw.ry=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHTY);
    raw.lt=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    raw.rt=SDL_GetGamepadAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
    return raw;
}
inline std::string safeText(const char* value) {
    if(!value||!*value)return "unknown";
    std::string s;
    for(std::size_t i=0;value[i]&&i<160;++i) {
        const auto c=static_cast<unsigned char>(value[i]);
        s+=c<32||c==127?'?':value[i];
    }
    return s;
}
struct Meta {
    std::string name;
    std::uint16_t vendor{},product{},revision{};
    SDL_GamepadType type{};
    SDL_JoystickConnectionState transport{};
    SDL_PowerState power{};
    int battery=-1;
    bool serialAvailable{},mainRumble{},triggerRumble{};
};
inline Meta metadata(SDL_Gamepad* pad) {
    Meta m{};
    m.name=safeText(SDL_GetGamepadName(pad));m.vendor=SDL_GetGamepadVendor(pad);
    m.product=SDL_GetGamepadProduct(pad);m.revision=SDL_GetGamepadProductVersion(pad);
    m.type=SDL_GetGamepadType(pad);m.transport=SDL_GetGamepadConnectionState(pad);
    m.power=SDL_GetGamepadPowerInfo(pad,&m.battery);
    if(m.power==SDL_POWERSTATE_ERROR||m.power==SDL_POWERSTATE_UNKNOWN||
       m.power==SDL_POWERSTATE_NO_BATTERY||m.battery<0||m.battery>100)m.battery=-1;
    const auto* serial=SDL_GetGamepadSerial(pad);m.serialAvailable=serial&&*serial;
    auto props=SDL_GetGamepadProperties(pad);
    m.mainRumble=props&&SDL_GetBooleanProperty(props,SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN,false);
    m.triggerRumble=props&&SDL_GetBooleanProperty(props,SDL_PROP_GAMEPAD_CAP_TRIGGER_RUMBLE_BOOLEAN,false);
    return m;
}
struct SDLFree { void operator()(SDL_JoystickID* ptr) const noexcept {SDL_free(ptr);} };
struct PadCloser { void operator()(SDL_Gamepad* pad) const noexcept {if(pad)SDL_CloseGamepad(pad);} };
using Pad=std::unique_ptr<SDL_Gamepad,PadCloser>;
struct JoystickLock {
    JoystickLock(){SDL_LockJoysticks();}
    ~JoystickLock(){SDL_UnlockJoysticks();}
    JoystickLock(const JoystickLock&)=delete;
    JoystickLock& operator=(const JoystickLock&)=delete;
};
struct Device {
    Pad pad;
    Meta info;
    bool mainActive=false,triggerActive=false;
};
struct Frame {
    bool inventoryComplete=true;
    std::vector<std::uint32_t> arrivals,departures;
    std::vector<Snapshot> changes;
};
// All calls (including SDL event pumping/init/shutdown), on the owning main
// thread in this standalone process. No game DLL or loader-lock work here.
class Backend {
    std::map<std::uint32_t,Device> devices_;
    Ledger ledger_;
    bool complete_=false;
    const bool standaloneEvents_;
    std::string lastError_;
    bool stop(Device& d) noexcept {
        if(d.mainActive&&SDL_RumbleGamepad(d.pad.get(),0,0,0))d.mainActive=false;
        if(d.triggerActive&&SDL_RumbleGamepadTriggers(d.pad.get(),0,0,0))d.triggerActive=false;
        // A failed stop remains active so destruction can retry; all pulses
        // remain bounded independently of a later stop.
        return !d.mainActive&&!d.triggerActive;
    }
public:
    explicit Backend(bool standaloneEvents=true):standaloneEvents_(standaloneEvents){}
    Backend(const Backend&)=delete;
    Backend& operator=(const Backend&)=delete;
    ~Backend(){
        for(auto& p:devices_)stop(p.second);
    }
    bool stopOutputs() noexcept {
        JoystickLock lock;
        bool ok=true;
        for(auto& p:devices_)if(!stop(p.second))ok=false;
        return ok;
    }
    const auto& devices()const noexcept{return devices_;}
    const Ledger& ledger()const noexcept{return ledger_;}
    const std::string& lastError()const noexcept{return lastError_;}
    Frame scan(){
        if(standaloneEvents_) {
            SDL_Event evt{};
            for(unsigned i=0;i<256&&SDL_PollEvent(&evt);++i){} // standalone owns the event queue
        }
        SDL_UpdateGamepads();
        JoystickLock lock;
        Frame f; int count=0;
        std::unique_ptr<SDL_JoystickID,SDLFree> ids(SDL_GetGamepads(&count));
        bool enumerated=ids&&count>=0;
        f.inventoryComplete=enumerated;
        lastError_.clear();
        if(!enumerated)lastError_=safeText(SDL_GetError());
        // Remove only confirmed missing/disconnected instances; failed
        // enumeration alone does not remove any still-connected device.
        for(auto it=devices_.begin();it!=devices_.end();) {
            auto id=it->first;
            bool absent=enumerated&&std::find(ids.get(),ids.get()+count,id)==ids.get()+count;
            if(absent||!SDL_GamepadConnected(it->second.pad.get())) {
                stop(it->second);ledger_.disconnect(id);
                f.departures.push_back(id);it=devices_.erase(it);
            }else ++it;
        }
        if(enumerated)for(int i=0;i<count;++i) {
            auto id=ids.get()[i];
            if(devices_.find(id)!=devices_.end())continue;
            if(!id||devices_.size()>=Ledger::capacity){f.inventoryComplete=false;lastError_="inventory limit or invalid SDL id";continue;}
            Pad pad(SDL_OpenGamepad(id));
            if(!pad||!SDL_GamepadConnected(pad.get())){
                f.inventoryComplete=false;lastError_=safeText(SDL_GetError());continue;
            }
            if(!ledger_.connect(id)){f.inventoryComplete=false;continue;}
            auto info=metadata(pad.get());
            devices_.emplace(id,Device{std::move(pad),std::move(info)});
            f.arrivals.push_back(id);
        }
        for(const auto& item:devices_) {
            if(auto s=ledger_.record(item.first,map(sample(item.second.pad.get())),micros()))
                f.changes.push_back(*s);
        }
        complete_=f.inventoryComplete;
        return f;
    }
    // Output to explicit current SDL instance+epoch, never to an index.
    // Separate main and trigger status. No fallback that invents 4 motors.
    RumbleResult rumble(std::uint32_t id,std::uint64_t epoch,Motors m,std::uint32_t ms) {
        JoystickLock lock;
        RumbleResult out;
        auto it=devices_.find(id);
        if(it==devices_.end()||!ledger_.accepts(id,epoch)||!SDL_GamepadConnected(it->second.pad.get()))
            return out;
        auto& d=it->second;
        if(!complete_&&(m.low||m.high||m.left||m.right))return out; // stop still allowed
        ms=boundedDuration(ms);
        if(ms==0)m={}; // explicit stop, no nonzero zero-duration command
        if(m.low||m.high||d.mainActive) {
            if(!d.info.mainRumble&&!d.mainActive)out.main=Output::unsupported;
            else {
                // Keep active on a failed stop, so RAII can retry.
                bool ok=SDL_RumbleGamepad(d.pad.get(),m.low,m.high,ms);
                out.main=ok?Output::ok:Output::error;
                if(ok)d.mainActive=(m.low||m.high);
            }
        }
        if(m.left||m.right||d.triggerActive) {
            if(!d.info.triggerRumble&&!d.triggerActive)out.trigger=Output::unsupported;
            else {
                bool ok=SDL_RumbleGamepadTriggers(d.pad.get(),m.left,m.right,ms);
                out.trigger=ok?Output::ok:Output::error;
                if(ok)d.triggerActive=(m.left||m.right);
            }
        }
        return out;
    }
};
}
