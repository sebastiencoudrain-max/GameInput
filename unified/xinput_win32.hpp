#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <xinput.h>
#include <chrono>
#include "xinput_backend.hpp"
#include "xinput_diagnostics.hpp"

namespace unified {
// The caller controls DLL loading/lifetime. No static XInput import or SDL
// dependency is introduced by this adapter; pass resolved functions or mocks.
using GetState=DWORD (WINAPI*)(DWORD,XINPUT_STATE*);
using SetState=DWORD (WINAPI*)(DWORD,XINPUT_VIBRATION*);
class Win32XInputTransport final : public XInputTransport {
    GetState get_;
    SetState set_;
    const bool diagnosticEnabled_;
    XInputDiagnostics diagnostics_{ERROR_SUCCESS,ERROR_DEVICE_NOT_CONNECTED};
public:
    Win32XInputTransport(GetState get,SetState set,bool diagnostics=true):get_(get),set_(set),diagnosticEnabled_(diagnostics){}
    XInputDiagnostics& diagnostics() noexcept{return diagnostics_;}
    SampleStatus read(unsigned slot,XInputSample& sample) noexcept override {
        XINPUT_STATE native{};
        if(slot>=4)return SampleStatus::unavailable;
        if(!get_){if(diagnosticEnabled_)diagnostics_.missing(slot);return SampleStatus::unavailable;}
        auto code=get_(slot,&native);
        if(diagnosticEnabled_)diagnostics_.record(slot,code,micros());
        if(code==ERROR_DEVICE_NOT_CONNECTED)return SampleStatus::disconnected;
        if(code!=ERROR_SUCCESS)return SampleStatus::unavailable;
        const auto& g=native.Gamepad;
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
