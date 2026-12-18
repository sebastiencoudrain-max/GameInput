#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>
#include <chrono>
#include "xinput_backend.hpp"
#include "xinput_diagnostics.hpp"
#include "device_extras.hpp"
#include <array>

namespace unified {
// The caller controls DLL loading/lifetime. No static XInput import or SDL
// dependency is introduced by this adapter; pass resolved functions or mocks.
using GetState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
using SetState=DWORD (WINAPI*)(DWORD,XINPUT_VIBRATION*);
using GetBattery=DWORD (WINAPI*)(DWORD,BYTE,XINPUT_BATTERY_INFORMATION*);
// 1.5: XInputGetStateEx (ordinal 100) reports the Guide button as 0x0400.
constexpr std::uint16_t xinputGuide=0x0400;
class Win32XInputTransport final : public XInputTransport {
    GetState get_;
    SetState set_;
    const bool diagnosticEnabled_;
    const bool guide_;
    GetBattery battery_;
    XInputDiagnostics diagnostics_{ERROR_SUCCESS,ERROR_DEVICE_NOT_CONNECTED};
    std::array<std::uint16_t,4> raw_{}; // owner thread only: last successful wButtons
public:
    // guide: get is XInputGetStateEx. battery: XInputGetBatteryInformation or null.
    Win32XInputTransport(GetState get,SetState set,bool diagnostics=true,bool guide=false,GetBattery battery=nullptr)
        :get_(get),set_(set),diagnosticEnabled_(diagnostics),guide_(guide),battery_(battery){}
    XInputDiagnostics& diagnostics() noexcept{return diagnostics_;}
    bool guideSupported() const noexcept{return guide_&&get_!=nullptr;}
    bool batterySupported() const noexcept{return battery_!=nullptr;}
    // Guide/Share mask (GameInputSystemButtons) of the last successful sample.
    std::uint32_t systemButtons(unsigned slot) const noexcept{
        return guide_&&slot<4&&(raw_[slot]&xinputGuide)?system_button::guide:0u;
    }
    BatteryInfo battery(unsigned slot) noexcept{
        if(!battery_||slot>=4)return {};
        XINPUT_BATTERY_INFORMATION info{};
        const bool ok=battery_(slot,BATTERY_DEVTYPE_GAMEPAD,&info)==ERROR_SUCCESS;
        return fromXInputBattery(ok,info.BatteryType,info.BatteryLevel);
    }
    SampleStatus read(unsigned slot,XInputSample& sample) noexcept override {
        // XInputGetStateEx writes XINPUT_STATE_EX (one more DWORD): always
        // pass room for it, harmless for XInputGetState.
        struct StateEx {XINPUT_STATE state;DWORD reserved;} buffer{};
        XINPUT_STATE& native=buffer.state;
        if(slot>=4)return SampleStatus::unavailable;
        if(!get_){if(diagnosticEnabled_)diagnostics_.missing(slot);return SampleStatus::unavailable;}
        auto code=get_(slot,&buffer.state);
        if(diagnosticEnabled_)diagnostics_.record(slot,code,micros());
        if(code==ERROR_DEVICE_NOT_CONNECTED){raw_[slot]=0;return SampleStatus::disconnected;}
        if(code!=ERROR_SUCCESS)return SampleStatus::unavailable;
        const auto& g=native.Gamepad;
        raw_[slot]=g.wButtons;
        sample={g.wButtons,g.sThumbLX,g.sThumbLY,g.sThumbRX,g.sThumbRY,
            g.bLeftTrigger,g.bRightTrigger};
        return SampleStatus::connected;
    }
    bool outputAvailable() const noexcept override{return set_!=nullptr;}
    bool set(unsigned slot,std::uint16_t low,std::uint16_t high) noexcept override {
        XINPUT_VIBRATION value{low,high};
        return set_&&slot<4&&set_(slot,&value)==ERROR_SUCCESS;
    }
    std::uint64_t micros() noexcept override {
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
    }
};
}
