// GameInput API v2 interface declarations used by the unified facade (1.4).
//
// Written for this project from the public interface contract (method order,
// IIDs and structure layout of GameInput API v2), cross-checked against Wine's
// independent declaration (include/gameinput.idl). No Microsoft header is
// copied here. The archived official SDK v2 header is only used by the
// independent CI consumer tests/unified/facade_probe_v2.cpp, which calls this
// facade through the official vtables and checks the IIDs.
//
// Requires <v1/GameInput.h> first: every type whose layout is identical in v1
// and v2 is reused from GameInput::v1. Only interfaces and structures that
// changed in v2 are declared below.
#pragma once
#include <cstdint>

namespace gi2 {
namespace v1=GameInput::v1;

using v1::GameInputCallbackToken;
using v1::GameInputDeviceStatus;
using v1::GameInputEnumerationKind;
using v1::GameInputFocusPolicy;
using v1::GameInputKind;
using v1::GameInputSystemButtons;

struct GameInputVersion {uint16_t major;uint16_t minor;uint16_t build;uint16_t revision;};
// 1.5: motion sensors read through SDL3 (accelerometer, gyroscope only).
struct GameInputSensorsInfo {uint32_t supportedSensors;}; // GameInputSensorsKind
struct GameInputSensorsState {
    float accelerationInGX,accelerationInGY,accelerationInGZ;
    float angularVelocityInRadPerSecX,angularVelocityInRadPerSecY,angularVelocityInRadPerSecZ;
    float headingInDegreesFromMagneticNorth;
    uint32_t headingAccuracy; // GameInputSensorAccuracy
    float orientationW,orientationX,orientationY,orientationZ;
};
static_assert(sizeof(GameInputSensorsInfo)==4&&sizeof(GameInputSensorsState)==48,"GameInput v2 sensor layout");
constexpr uint32_t kindSensors=0x40u; // GameInputKindSensors
struct GameInputHapticInfo;    // never written: no advanced haptics

struct GameInputDeviceInfo {
    uint16_t vendorId;
    uint16_t productId;
    uint16_t revisionNumber;
    v1::GameInputUsage usage;
    GameInputVersion hardwareVersion;
    GameInputVersion firmwareVersion;
    APP_LOCAL_DEVICE_ID deviceId;
    APP_LOCAL_DEVICE_ID deviceRootId;
    v1::GameInputDeviceFamily deviceFamily;
    GameInputKind supportedInput;
    v1::GameInputRumbleMotors supportedRumbleMotors;
    GameInputSystemButtons supportedSystemButtons;
    GUID containerId;
    const char* displayName;
    const char* pnpPath;
    const v1::GameInputKeyboardInfo* keyboardInfo;
    const v1::GameInputMouseInfo* mouseInfo;
    const GameInputSensorsInfo* sensorsInfo;
    const v1::GameInputArcadeStickInfo* arcadeStickInfo;
    const v1::GameInputFlightStickInfo* flightStickInfo;
    const v1::GameInputGamepadInfo* gamepadInfo;
    const v1::GameInputRacingWheelInfo* racingWheelInfo;
    const v1::GameInputUiNavigationInfo* uiNavigationInfo;
    uint32_t controllerAxisCount;
    const v1::GameInputControllerAxisInfo* controllerAxisInfo;
    uint32_t controllerButtonCount;
    const v1::GameInputControllerButtonInfo* controllerButtonInfo;
    uint32_t controllerSwitchCount;
    const v1::GameInputControllerSwitchInfo* controllerSwitchInfo;
    uint32_t forceFeedbackMotorCount;
    const v1::GameInputForceFeedbackMotorInfo* forceFeedbackMotorInfo;
};

struct IGameInputDevice;
struct IGameInputReading;
struct IGameInputForceFeedbackEffect; // 1.5: SDL3 haptic effects (declared below)

typedef void (CALLBACK* GameInputReadingCallback)(GameInputCallbackToken,void*,IGameInputReading*);
typedef void (CALLBACK* GameInputDeviceCallback)(GameInputCallbackToken,void*,IGameInputDevice*,uint64_t,GameInputDeviceStatus,GameInputDeviceStatus);
typedef void (CALLBACK* GameInputSystemButtonCallback)(GameInputCallbackToken,void*,IGameInputDevice*,uint64_t,GameInputSystemButtons,GameInputSystemButtons);
typedef void (CALLBACK* GameInputKeyboardLayoutCallback)(GameInputCallbackToken,void*,IGameInputDevice*,uint64_t,uint32_t,uint32_t);

struct __declspec(uuid("bbaa66d2-837a-40f7-a303-917d500955f4")) __declspec(novtable) IGameInput : public IUnknown {
    virtual uint64_t STDMETHODCALLTYPE GetCurrentTimestamp()=0;
    virtual HRESULT STDMETHODCALLTYPE GetCurrentReading(GameInputKind,IGameInputDevice*,IGameInputReading**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetNextReading(IGameInputReading*,GameInputKind,IGameInputDevice*,IGameInputReading**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetPreviousReading(IGameInputReading*,GameInputKind,IGameInputDevice*,IGameInputReading**)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterReadingCallback(IGameInputDevice*,GameInputKind,void*,GameInputReadingCallback,GameInputCallbackToken*)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(IGameInputDevice*,GameInputKind,GameInputDeviceStatus,GameInputEnumerationKind,void*,GameInputDeviceCallback,GameInputCallbackToken*)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterSystemButtonCallback(IGameInputDevice*,GameInputSystemButtons,void*,GameInputSystemButtonCallback,GameInputCallbackToken*)=0;
    virtual HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(IGameInputDevice*,void*,GameInputKeyboardLayoutCallback,GameInputCallbackToken*)=0;
    virtual void STDMETHODCALLTYPE StopCallback(GameInputCallbackToken)=0;
    virtual bool STDMETHODCALLTYPE UnregisterCallback(GameInputCallbackToken)=0;
    virtual HRESULT STDMETHODCALLTYPE CreateDispatcher(v1::IGameInputDispatcher**)=0;
    virtual HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID*,IGameInputDevice**)=0;
    virtual HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR,IGameInputDevice**)=0;
    virtual void STDMETHODCALLTYPE SetFocusPolicy(GameInputFocusPolicy)=0;
};

struct __declspec(uuid("65f06483-db76-40b7-b745-f591fae55fc9")) __declspec(novtable) IGameInputReading : public IUnknown {
    virtual GameInputKind STDMETHODCALLTYPE GetInputKind()=0;
    virtual uint64_t STDMETHODCALLTYPE GetTimestamp()=0;
    virtual void STDMETHODCALLTYPE GetDevice(IGameInputDevice**)=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerAxisCount()=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t,float*)=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerButtonCount()=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t,bool*)=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerSwitchCount()=0;
    virtual uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t,v1::GameInputSwitchPosition*)=0;
    virtual uint32_t STDMETHODCALLTYPE GetKeyCount()=0;
    virtual uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t,v1::GameInputKeyState*)=0;
    virtual bool STDMETHODCALLTYPE GetMouseState(v1::GameInputMouseState*)=0;
    virtual bool STDMETHODCALLTYPE GetSensorsState(GameInputSensorsState*)=0;
    virtual bool STDMETHODCALLTYPE GetArcadeStickState(v1::GameInputArcadeStickState*)=0;
    virtual bool STDMETHODCALLTYPE GetFlightStickState(v1::GameInputFlightStickState*)=0;
    virtual bool STDMETHODCALLTYPE GetGamepadState(v1::GameInputGamepadState*)=0;
    virtual bool STDMETHODCALLTYPE GetRacingWheelState(v1::GameInputRacingWheelState*)=0;
    virtual bool STDMETHODCALLTYPE GetUiNavigationState(v1::GameInputUiNavigationState*)=0;
};

struct __declspec(uuid("39a0c9f2-f055-4089-96e7-25b2756d3077")) __declspec(novtable) IGameInputDevice : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetDeviceInfo(const GameInputDeviceInfo**)=0;
    virtual HRESULT STDMETHODCALLTYPE GetHapticInfo(GameInputHapticInfo*)=0;
    virtual GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus()=0;
    virtual HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t,const v1::GameInputForceFeedbackParams*,IGameInputForceFeedbackEffect**)=0;
    virtual bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t)=0;
    virtual void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t,float)=0;
    virtual void STDMETHODCALLTYPE SetRumbleState(const v1::GameInputRumbleParams*)=0;
    virtual HRESULT STDMETHODCALLTYPE DirectInputEscape(uint32_t,const void*,uint32_t,void*,uint32_t,uint32_t*)=0;
};

struct __declspec(uuid("ff61096a-3373-4093-a1df-6d31846b3511")) __declspec(novtable) IGameInputForceFeedbackEffect : public IUnknown {
    virtual void STDMETHODCALLTYPE GetDevice(IGameInputDevice**)=0;
    virtual uint32_t STDMETHODCALLTYPE GetMotorIndex()=0;
    virtual float STDMETHODCALLTYPE GetGain()=0;
    virtual void STDMETHODCALLTYPE SetGain(float)=0;
    virtual void STDMETHODCALLTYPE GetParams(v1::GameInputForceFeedbackParams*)=0;
    virtual bool STDMETHODCALLTYPE SetParams(const v1::GameInputForceFeedbackParams*)=0;
    virtual v1::GameInputFeedbackEffectState STDMETHODCALLTYPE GetState()=0;
    virtual void STDMETHODCALLTYPE SetState(v1::GameInputFeedbackEffectState)=0;
};

// HRESULT added in v2 (facility 906, code 0x000a).
constexpr HRESULT hapticInfoNotFound=static_cast<HRESULT>(0x838a000aL);

} // namespace gi2
