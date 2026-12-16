#pragma once
// Compile against Microsoft's archived v1 SDK, not a reinterpretation of v0.
// The SDK inline factory is for clients; rename its declaration in this TU
// to avoid a conflicting C-linkage signature with our exported v0 factory.
// The v0 header defines HRESULT macros with the same names as v1 constants.
// Protect them for this include even if another TU header already loaded v0.
#pragma push_macro("GAMEINPUT_E_DEVICE_DISCONNECTED")
#pragma push_macro("GAMEINPUT_E_DEVICE_NOT_FOUND")
#pragma push_macro("GAMEINPUT_E_READING_NOT_FOUND")
#pragma push_macro("GAMEINPUT_E_REFERENCE_READING_TOO_OLD")
#undef GAMEINPUT_E_DEVICE_DISCONNECTED
#undef GAMEINPUT_E_DEVICE_NOT_FOUND
#undef GAMEINPUT_E_READING_NOT_FOUND
#undef GAMEINPUT_E_REFERENCE_READING_TOO_OLD
#define GameInputCreate GameInputV1SdkClientFactory
#include <v1/GameInput.h>
#undef GameInputCreate
#pragma pop_macro("GAMEINPUT_E_REFERENCE_READING_TOO_OLD")
#pragma pop_macro("GAMEINPUT_E_READING_NOT_FOUND")
#pragma pop_macro("GAMEINPUT_E_DEVICE_NOT_FOUND")
#pragma pop_macro("GAMEINPUT_E_DEVICE_DISCONNECTED")
#include "gameinput.h"
#include "com_lifetime.h"
#include <cstddef>
#include <cstring>
#include <cstdint>

namespace gi1 = GameInput::v1;
static_assert(GAMEINPUT_API_VERSION == 1, "Use the archived GameInput v1 header");
static_assert(sizeof(gi1::GameInputDeviceInfo) == (sizeof(void*) == 8 ? 224 : 156), "v1 device ABI");
static_assert(sizeof(gi1::GameInputGamepadState) == 28, "v1 gamepad ABI");
static_assert(sizeof(gi1::GameInputRumbleParams) == 16, "v1 rumble ABI");
static_assert(static_cast<unsigned>(gi1::GameInputKindGamepad) == static_cast<unsigned>(GameInputKindGamepad), "kind");
#define CHECK_BUTTON(name) static_assert(static_cast<unsigned>(gi1::GameInputGamepad##name) == static_cast<unsigned>(GameInputGamepad##name), "gamepad button encoding")
CHECK_BUTTON(None); CHECK_BUTTON(Menu); CHECK_BUTTON(View);
CHECK_BUTTON(A); CHECK_BUTTON(B); CHECK_BUTTON(X); CHECK_BUTTON(Y);
CHECK_BUTTON(DPadUp); CHECK_BUTTON(DPadDown); CHECK_BUTTON(DPadLeft); CHECK_BUTTON(DPadRight);
CHECK_BUTTON(LeftShoulder); CHECK_BUTTON(RightShoulder); CHECK_BUTTON(LeftThumbstick); CHECK_BUTTON(RightThumbstick);
#undef CHECK_BUTTON

namespace versioned
{
    // One owner and one canonical IUnknown. Views never have a separate count;
    // no pointer/vtable/metadata casts between the two interface versions.
    template<class V0, class V1>
    HRESULT Query(V0* owner, V1* view, REFIID iid, void** out) noexcept
    {
        if (!out) return E_POINTER;
        *out = nullptr;
        if (iid == __uuidof(V1))
        {
            *out = view;
            owner->AddRef();
            return S_OK;
        }
        return com_lifetime::QuerySingleInterface<V0>(owner, iid, out);
    }

    template<class V0, class V1>
    class View : public V1
    {
    protected:
        V0& owner_;
        explicit View(V0& owner) noexcept : owner_(owner) {}
    public:
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) noexcept override
        { return owner_.QueryInterface(iid, out); }
        ULONG STDMETHODCALLTYPE AddRef() noexcept override { return owner_.AddRef(); }
        ULONG STDMETHODCALLTYPE Release() noexcept override { return owner_.Release(); }
    };

    // Small scoped COM ownership helper for version conversion.
    template<class T>
    struct Ref
    {
        T* ptr = nullptr;
        Ref() = default;
        ~Ref() { if (ptr) ptr->Release(); }
        Ref(const Ref&) = delete;
        Ref& operator=(const Ref&) = delete;
    };

    template<class T, class U>
    HRESULT As(U* source, T** out) noexcept
    {
        *out = nullptr;
        if (!source) return E_POINTER;
        void* raw = nullptr;
        const HRESULT hr = source->QueryInterface(__uuidof(T), &raw);
        if (SUCCEEDED(hr)) *out = static_cast<T*>(raw);
        return hr;
    }

    template<class V0, class V1>
    HRESULT Transfer(HRESULT hr, const Ref<V0>& source, V1** output) noexcept
    {
        if (FAILED(hr)) return hr;
        return As(source.ptr, output);
    }

    inline gi1::GameInputDeviceStatus Status(GameInputDeviceStatus status) noexcept
    {
        return (status & GameInputDeviceConnected)
            ? gi1::GameInputDeviceConnected : gi1::GameInputDeviceNoStatus;
    }

    // Registry stores the real typed callback, including v1; the same lifetime
    // and cancellation gates apply. The adapter holds a temporary device ref
    // during the borrowed v1 callback, including across exceptions.
    struct DeviceCallback
    {
        GameInputDeviceCallback legacy = nullptr;
        gi1::GameInputDeviceCallback modern = nullptr;
        DeviceCallback() noexcept = default;
        DeviceCallback(std::nullptr_t) noexcept {}
        DeviceCallback(GameInputDeviceCallback callback) noexcept : legacy(callback) {}
        explicit DeviceCallback(gi1::GameInputDeviceCallback callback) noexcept : modern(callback) {}
        explicit operator bool() const noexcept { return legacy || modern; }
        void operator()(GameInputCallbackToken token, void* context, IGameInputDevice* device,
            uint64_t timestamp, GameInputDeviceStatus current, GameInputDeviceStatus previous) const
        {
            if (legacy) legacy(token, context, device, timestamp, current, previous);
            else if (modern)
            {
                Ref<gi1::IGameInputDevice> view;
                if (SUCCEEDED(As(device, &view.ptr)))
                    modern(token, context, view.ptr, timestamp, Status(current), Status(previous));
            }
        }
    };

    class Device final : public View<::IGameInputDevice, gi1::IGameInputDevice>
    {
        const gi1::GameInputDeviceInfo info_;
        static gi1::GameInputDeviceInfo MakeInfo(int fixedSlot) noexcept
        {
            static const gi1::GameInputGamepadInfo gamepad{
                gi1::GameInputLabelXboxStart, gi1::GameInputLabelXboxBack,
                gi1::GameInputLabelXboxA, gi1::GameInputLabelXboxB,
                gi1::GameInputLabelXboxX, gi1::GameInputLabelXboxY,
                gi1::GameInputLabelXboxDPadUp, gi1::GameInputLabelXboxDPadDown,
                gi1::GameInputLabelXboxDPadLeft, gi1::GameInputLabelXboxDPadRight,
                gi1::GameInputLabelXboxLeftShoulder, gi1::GameInputLabelXboxRightShoulder,
                gi1::GameInputLabelXboxLeftStickButton, gi1::GameInputLabelXboxRightStickButton
            };
            gi1::GameInputDeviceInfo info{};
            info.vendorId = 0x45e;
            info.productId = 0x28e;
            info.usage = {1, 5};
            info.deviceId = {static_cast<uint8_t>(fixedSlot + 2)};
            info.deviceRootId = info.deviceId;
            info.deviceFamily = gi1::GameInputFamilyXboxOne;
            // Do not advertise raw axis/button arrays or independent trigger
            // motors: this backend only provides gamepad state and two motors.
            info.supportedInput = gi1::GameInputKindGamepad;
            info.supportedRumbleMotors = gi1::GameInputRumbleLowFrequency | gi1::GameInputRumbleHighFrequency;
            info.displayName = "XInput virtual gamepad";
            info.gamepadInfo = &gamepad;
            return info;
        }
    public:
        Device(::IGameInputDevice& owner, int fixedSlot) noexcept : View(owner), info_(MakeInfo(fixedSlot)) {}
        HRESULT STDMETHODCALLTYPE GetDeviceInfo(const gi1::GameInputDeviceInfo** info) noexcept override
        { if (!info) return E_POINTER; *info = &info_; return S_OK; }
        gi1::GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override
        { return Status(owner_.GetDeviceStatus()); }
        HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t, const gi1::GameInputForceFeedbackParams*, gi1::IGameInputForceFeedbackEffect** effect) noexcept override
        { if (!effect) return E_POINTER; *effect = nullptr; return gi1::GAMEINPUT_E_FEEDBACK_NOT_SUPPORTED; }
        bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t) noexcept override { return false; }
        void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t, float) noexcept override {}
        void STDMETHODCALLTYPE SetRumbleState(const gi1::GameInputRumbleParams* params) noexcept override
        {
            if (!params) { owner_.SetRumbleState(nullptr); return; }
            const ::GameInputRumbleParams legacy{params->lowFrequency, params->highFrequency, params->leftTrigger, params->rightTrigger};
            owner_.SetRumbleState(&legacy);
        }
    };

    class Reading final : public View<::IGameInputReading, gi1::IGameInputReading>
    {
    public:
        explicit Reading(::IGameInputReading& owner) noexcept : View(owner) {}
        gi1::GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override
        { return static_cast<gi1::GameInputKind>(owner_.GetInputKind()); }
        uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override { return owner_.GetTimestamp(); }
        void STDMETHODCALLTYPE GetDevice(gi1::IGameInputDevice** device) noexcept override
        {
            if (!device) return;
            *device = nullptr;
            Ref<::IGameInputDevice> legacy;
            owner_.GetDevice(&legacy.ptr);
            if (legacy.ptr) As(legacy.ptr, device);
        }
        uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t, float*) noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t, bool*) noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t, gi1::GameInputSwitchPosition*) noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override { return 0; }
        uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t, gi1::GameInputKeyState*) noexcept override { return 0; }
        bool STDMETHODCALLTYPE GetMouseState(gi1::GameInputMouseState* state) noexcept override
        { if (state) *state = {}; return false; }
        bool STDMETHODCALLTYPE GetArcadeStickState(gi1::GameInputArcadeStickState* state) noexcept override
        { if (state) *state = {}; return false; }
        bool STDMETHODCALLTYPE GetFlightStickState(gi1::GameInputFlightStickState* state) noexcept override
        { if (state) *state = {}; return false; }
        bool STDMETHODCALLTYPE GetGamepadState(gi1::GameInputGamepadState* state) noexcept override
        {
            if (!state) return false;
            *state = {};
            ::GameInputGamepadState legacy{};
            if (!owner_.GetGamepadState(&legacy)) return false;
            *state = {static_cast<gi1::GameInputGamepadButtons>(legacy.buttons),
                legacy.leftTrigger, legacy.rightTrigger, legacy.leftThumbstickX, legacy.leftThumbstickY,
                legacy.rightThumbstickX, legacy.rightThumbstickY};
            return true;
        }
        bool STDMETHODCALLTYPE GetRacingWheelState(gi1::GameInputRacingWheelState* state) noexcept override
        { if (state) *state = {}; return false; }
        bool STDMETHODCALLTYPE GetUiNavigationState(gi1::GameInputUiNavigationState* state) noexcept override
        { if (state) *state = {}; return false; }
    };

    class Input final : public View<::IGameInput, gi1::IGameInput>
    {
        ::IGameInputDevice* const legacyDevice_; // only set in legacy mode
        HRESULT DeviceArg(gi1::IGameInputDevice* device, Ref<::IGameInputDevice>& result) noexcept
        {
            if (!device) return S_OK;
            return SUCCEEDED(As(device, &result.ptr)) ? S_OK : GAMEINPUT_E_DEVICE_NOT_FOUND;
        }
        static HRESULT Unsupported(gi1::GameInputCallbackToken* token) noexcept
        { if (token) *token = 0; return E_NOTIMPL; }
    public:
        Input(::IGameInput& owner, ::IGameInputDevice* legacyDevice) noexcept : View(owner), legacyDevice_(legacyDevice) {}
        uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override { return owner_.GetCurrentTimestamp(); }
        HRESULT STDMETHODCALLTYPE GetCurrentReading(gi1::GameInputKind kind, gi1::IGameInputDevice* device, gi1::IGameInputReading** reading) noexcept override
        {
            if (!reading) return E_POINTER;
            *reading = nullptr;
            if (!(kind & gi1::GameInputKindGamepad)) return GAMEINPUT_E_READING_NOT_FOUND;
            Ref<::IGameInputDevice> filter;
            if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
            if (legacyDevice_ && filter.ptr && filter.ptr != legacyDevice_) return GAMEINPUT_E_DEVICE_NOT_FOUND;
            Ref<::IGameInputReading> result;
            const HRESULT hr = owner_.GetCurrentReading(GameInputKindGamepad, filter.ptr ? filter.ptr : legacyDevice_, &result.ptr);
            return Transfer(hr, result, reading);
        }
        HRESULT STDMETHODCALLTYPE GetNextReading(gi1::IGameInputReading* reference, gi1::GameInputKind kind, gi1::IGameInputDevice* device, gi1::IGameInputReading** reading) noexcept override
        {
            if (!reading) return E_POINTER;
            *reading = nullptr;
            if (!reference) return E_POINTER;
            if (!(kind & gi1::GameInputKindGamepad)) return GAMEINPUT_E_READING_NOT_FOUND;
            Ref<::IGameInputReading> previous;
            if (FAILED(As(reference, &previous.ptr))) return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
            Ref<::IGameInputDevice> filter;
            if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
            if (legacyDevice_ && filter.ptr && filter.ptr != legacyDevice_) return GAMEINPUT_E_DEVICE_NOT_FOUND;
            Ref<::IGameInputReading> result;
            const HRESULT hr = owner_.GetNextReading(previous.ptr, GameInputKindGamepad, filter.ptr ? filter.ptr : legacyDevice_, &result.ptr);
            return Transfer(hr, result, reading);
        }
        HRESULT STDMETHODCALLTYPE GetPreviousReading(gi1::IGameInputReading*, gi1::GameInputKind, gi1::IGameInputDevice*, gi1::IGameInputReading** reading) noexcept override
        { if (!reading) return E_POINTER; *reading = nullptr; return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE RegisterReadingCallback(gi1::IGameInputDevice*, gi1::GameInputKind, void*, gi1::GameInputReadingCallback, gi1::GameInputCallbackToken* token) noexcept override
        { return Unsupported(token); }
        HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(gi1::IGameInputDevice*, gi1::GameInputKind, gi1::GameInputDeviceStatus, gi1::GameInputEnumerationKind, void*, gi1::GameInputDeviceCallback, gi1::GameInputCallbackToken*) noexcept override;
        HRESULT STDMETHODCALLTYPE RegisterSystemButtonCallback(gi1::IGameInputDevice*, gi1::GameInputSystemButtons, void*, gi1::GameInputSystemButtonCallback, gi1::GameInputCallbackToken* token) noexcept override
        { return Unsupported(token); }
        HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(gi1::IGameInputDevice*, void*, gi1::GameInputKeyboardLayoutCallback, gi1::GameInputCallbackToken* token) noexcept override
        { return Unsupported(token); }
        void STDMETHODCALLTYPE StopCallback(gi1::GameInputCallbackToken token) noexcept override { owner_.StopCallback(token); }
        bool STDMETHODCALLTYPE UnregisterCallback(gi1::GameInputCallbackToken token) noexcept override { return owner_.UnregisterCallback(token, UINT64_MAX); }
        HRESULT STDMETHODCALLTYPE CreateDispatcher(gi1::IGameInputDispatcher** dispatcher) noexcept override
        { if (!dispatcher) return E_POINTER; *dispatcher = nullptr; return E_NOTIMPL; }
        HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* id, gi1::IGameInputDevice** device) noexcept override
        {
            if (!device) return E_POINTER;
            *device = nullptr;
            if (!id) return E_POINTER;
            if (legacyDevice_)
            {
                if (std::memcmp(id, &legacyDevice_->GetDeviceInfo()->deviceId, sizeof(*id))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
                return As(legacyDevice_, device);
            }
            Ref<::IGameInputDevice> result;
            const auto hr = owner_.FindDeviceFromId(id, &result.ptr);
            return Transfer(hr, result, device);
        }
        HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR, gi1::IGameInputDevice** device) noexcept override
        { if (!device) return E_POINTER; *device = nullptr; return E_NOTIMPL; }
        void STDMETHODCALLTYPE SetFocusPolicy(gi1::GameInputFocusPolicy) noexcept override {} // unsupported, as v0
    };
}
