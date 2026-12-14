// dllmain.cpp : Defines the entry point for the DLL application.

#include "pch.h"
#include "gameinput.h"
#include "aixlog.hpp"
#include "xinput.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <utility>
#include "input_math.h"

// Initialize logging on first API use, not under the Windows loader lock.
// The setting is read once per process; 0 disables all logging.
static bool LoggingEnabled() noexcept
{
    static const bool enabled = []() noexcept {
        wchar_t value[8] = {};
        if (GetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", value, 8) == 1
            && value[0] == L'0')
            return false;
        try
        {
            auto sink_cout = std::make_shared<AixLog::SinkCout>(AixLog::Severity::info);
            auto sink_file = std::make_shared<AixLog::SinkFile>(AixLog::Severity::info, "gameinput.log");
            AixLog::Log::init({ sink_cout, sink_file });
            return true;
        }
        catch (...)
        {
            return false;
        }
    }();
    return enabled;
}

#define LOG_SAFE(severity, message) do { \
    if (LoggingEnabled()) { \
        try { LOG(severity) << message << std::endl; } catch (...) {} \
    } \
} while (0)

#define LOG_FUNCTION_CALL do { \
    static std::atomic<bool> emitted{false}; \
    if (!emitted.exchange(true, std::memory_order_relaxed)) \
        LOG_SAFE(AixLog::Severity::info, "function invoked"); \
} while (0)

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID)
{
    return TRUE;
}

static uint64_t TimestampMicroseconds() noexcept
{
    static const uint64_t frequency = []() noexcept -> uint64_t {
        LARGE_INTEGER value = {};
        return QueryPerformanceFrequency(&value) && value.QuadPart > 0
            ? static_cast<uint64_t>(value.QuadPart) : 0;
    }();
    LARGE_INTEGER counter = {};
    if (!QueryPerformanceCounter(&counter) || counter.QuadPart < 0)
        return 0;
    return input_math::CounterToMicroseconds(static_cast<uint64_t>(counter.QuadPart), frequency);
}

// https://github.com/SpecialKO/SpecialK/blob/245e0c06b4cc2785972a35adbe0b4d1552a83b5b/src/input/game_input.cpp#L1859
// GNU General Public License 3
static void ConvertXInputToGameInput(const XINPUT_STATE& xinputState, GameInputGamepadState* state)
{
	const XINPUT_GAMEPAD& xgamepad = xinputState.Gamepad;

	state->buttons = GameInputGamepadNone;

	state->leftThumbstickX =
		input_math::NormalizeAxis(xgamepad.sThumbLX);
	state->leftThumbstickY =
		input_math::NormalizeAxis(xgamepad.sThumbLY);

	state->rightThumbstickX =
		input_math::NormalizeAxis(xgamepad.sThumbRX);
	state->rightThumbstickY =
		input_math::NormalizeAxis(xgamepad.sThumbRY);

	state->leftTrigger =
		static_cast <float> (static_cast <double> (xgamepad.bLeftTrigger) / 255.0);
	state->rightTrigger =
		static_cast <float> (static_cast <double> (xgamepad.bRightTrigger) / 255.0);

	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_A) != 0 ? GameInputGamepadA : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_B) != 0 ? GameInputGamepadB : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_X) != 0 ? GameInputGamepadX : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_Y) != 0 ? GameInputGamepadY : GameInputGamepadNone;

	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_START) != 0 ? GameInputGamepadMenu : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_BACK) != 0 ? GameInputGamepadView : GameInputGamepadNone;

	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_DPAD_UP) != 0 ? GameInputGamepadDPadUp : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_DPAD_DOWN) != 0 ? GameInputGamepadDPadDown : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_DPAD_LEFT) != 0 ? GameInputGamepadDPadLeft : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0 ? GameInputGamepadDPadRight : GameInputGamepadNone;

	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER) != 0 ? GameInputGamepadLeftShoulder : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0 ? GameInputGamepadRightShoulder : GameInputGamepadNone;

	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_LEFT_THUMB) != 0 ? GameInputGamepadLeftThumbstick : GameInputGamepadNone;
	state->buttons |= (xgamepad.wButtons & XINPUT_GAMEPAD_RIGHT_THUMB) != 0 ? GameInputGamepadRightThumbstick : GameInputGamepadNone;
}

class GameInputDeviceState {
public:
	std::atomic<int> xinputSlot{-1};
};

class GameInputDevice : public IGameInputDevice {
private:
	GameInputDeviceState* _deviceState;
	std::atomic<DWORD> _lastRumbleResult{ERROR_SUCCESS};

public:
	explicit GameInputDevice(GameInputDeviceState* deviceState) : _deviceState(deviceState)
	{
		LOG_FUNCTION_CALL;
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (ppvObj == nullptr)
			return E_POINTER;
		*ppvObj = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	const GameInputDeviceInfo* STDMETHODCALLTYPE GetDeviceInfo() noexcept override
	{
		LOG_FUNCTION_CALL;

		static const GameInputDeviceInfo dev_info = [] {
			GameInputDeviceInfo info = {};

			info.infoSize = sizeof(GameInputDeviceInfo);
			info.controllerAxisCount = 6;
			info.controllerButtonCount = 14;
			info.deviceId = { 1 };
			info.deviceRootId = { 1 };

			info.capabilities = GameInputDeviceCapabilityWireless;
			info.vendorId = 0x45e;
			info.productId = 0x28e;
			info.deviceFamily = GameInputFamilyXboxOne;
			info.usage.id = 5;
			info.usage.page = 1;
			info.interfaceNumber = 0;

			info.hardwareVersion.major = 1;
			info.hardwareVersion.minor = 0;
			info.firmwareVersion.major = 0;
			info.firmwareVersion.minor = 0;

			info.supportedInput =
				GameInputKindControllerAxis |
				GameInputKindControllerButton |
				GameInputKindGamepad |
				GameInputKindUiNavigation;

			info.supportedRumbleMotors =
				GameInputRumbleLowFrequency |
				GameInputRumbleHighFrequency |
				GameInputRumbleLeftTrigger |
				GameInputRumbleRightTrigger;

			static const GameInputGamepadInfo gamepadInfo = {
				GameInputLabelXboxStart, GameInputLabelXboxBack,
				GameInputLabelXboxA, GameInputLabelXboxB,
				GameInputLabelXboxX, GameInputLabelXboxY,
				GameInputLabelXboxDPadUp, GameInputLabelXboxDPadDown,
				GameInputLabelXboxDPadLeft, GameInputLabelXboxDPadRight,
				GameInputLabelXboxLeftShoulder, GameInputLabelXboxRightShoulder,
				GameInputLabelXboxLeftStickButton, GameInputLabelXboxRightStickButton
			};

			static const GameInputUiNavigationInfo uiNavigationInfo = {
				GameInputLabelXboxStart, GameInputLabelXboxBack,
				GameInputLabelXboxA, GameInputLabelXboxB,
				GameInputLabelXboxDPadUp, GameInputLabelXboxDPadDown,
				GameInputLabelXboxDPadLeft, GameInputLabelXboxDPadRight,
				GameInputLabelXboxX, GameInputLabelXboxY,
				GameInputLabelXboxLeftStickButton, GameInputLabelXboxRightStickButton,
				GameInputLabelXboxLeftTrigger, GameInputLabelXboxRightTrigger,
				GameInputLabelXboxLeftShoulder, GameInputLabelXboxRightShoulder,
				GameInputLabelUnknown, GameInputLabelUnknown,
				GameInputLabelUnknown, GameInputLabelUnknown,
				GameInputLabelUnknown
			};

			info.gamepadInfo = &gamepadInfo;
			info.uiNavigationInfo = &uiNavigationInfo;

			return info;
		}();

		return &dev_info;
	}

	GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override
	{
		LOG_FUNCTION_CALL;
		return GameInputDeviceConnected;
	}

	void STDMETHODCALLTYPE GetBatteryState(GameInputBatteryState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (state != nullptr)
		{
			*state = {};
			state->status = GameInputBatteryUnknown;
		}
	}

	HRESULT STDMETHODCALLTYPE CreateForceFeedbackEffect(uint32_t motorIndex, const GameInputForceFeedbackParams* params, IGameInputForceFeedbackEffect** effect) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (effect != nullptr)
			*effect = nullptr;
		return E_NOTIMPL;
	}

	bool STDMETHODCALLTYPE IsForceFeedbackMotorPoweredOn(uint32_t motorIndex) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	void STDMETHODCALLTYPE SetForceFeedbackMotorGain(uint32_t motorIndex, float masterGain) noexcept override
	{
		LOG_FUNCTION_CALL;
	}

	HRESULT STDMETHODCALLTYPE SetHapticMotorState(uint32_t motorIndex, const GameInputHapticFeedbackParams* params) noexcept override
	{
		LOG_FUNCTION_CALL;
		return E_NOTIMPL;
	}

	void STDMETHODCALLTYPE SetRumbleState(const GameInputRumbleParams* params) noexcept override
	{
		LOG_FUNCTION_CALL;

		XINPUT_VIBRATION vibration = {};

		if (params != nullptr)
		{
			// XInput has two motors: fold trigger effects into the main motors.
			vibration.wLeftMotorSpeed = input_math::MotorSpeed(params->lowFrequency, params->leftTrigger);
			vibration.wRightMotorSpeed = input_math::MotorSpeed(params->highFrequency, params->rightTrigger);
		}

		const auto xinputSlot = _deviceState->xinputSlot.load();

		if (xinputSlot != -1)
		{
			const DWORD result = XInputSetState(xinputSlot, &vibration);
			const DWORD previous = _lastRumbleResult.exchange(result);

			if (result != ERROR_SUCCESS && result != previous)
			{
				LOG_SAFE(AixLog::Severity::error, "xinput set state error: " << result << " slot: " << xinputSlot);
			}
		}
	}

	void STDMETHODCALLTYPE SetInputSynchronizationState(bool enabled) noexcept override
	{
		LOG_FUNCTION_CALL;
	}

	void STDMETHODCALLTYPE SendInputSynchronizationHint() noexcept override
	{
		LOG_FUNCTION_CALL;
	}

	void STDMETHODCALLTYPE PowerOff() noexcept override
	{
		LOG_FUNCTION_CALL;
	}

	HRESULT STDMETHODCALLTYPE CreateRawDeviceReport(uint32_t reportId, GameInputRawDeviceReportKind reportKind, IGameInputRawDeviceReport** report) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (report != nullptr)
			*report = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetRawDeviceFeature(uint32_t reportId, IGameInputRawDeviceReport** report) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (report != nullptr)
			*report = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SetRawDeviceFeature(IGameInputRawDeviceReport* report) noexcept override
	{
		LOG_FUNCTION_CALL;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SendRawDeviceOutput(IGameInputRawDeviceReport* report) noexcept override
	{
		LOG_FUNCTION_CALL;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE SendRawDeviceOutputWithResponse(IGameInputRawDeviceReport* requestReport, IGameInputRawDeviceReport** responseReport) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (responseReport != nullptr)
			*responseReport = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE ExecuteRawDeviceIoControl(uint32_t controlCode, size_t inputBufferSize, const void* inputBuffer, size_t outputBufferSize, void* outputBuffer, size_t* outputSize) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (outputSize != nullptr)
			*outputSize = 0;
		return E_NOTIMPL;
	}

	bool STDMETHODCALLTYPE AcquireExclusiveRawDeviceAccess(uint64_t timeoutInMicroseconds) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	void STDMETHODCALLTYPE ReleaseExclusiveRawDeviceAccess() noexcept override
	{
		LOG_FUNCTION_CALL;
	}
};

class GameInputReading : public IGameInputReading {
private:
	std::atomic<uint64_t> _timestamp{0};
	std::atomic<uint64_t> _sequence{0};
	std::mutex _readingMutex;
	DWORD _lastPacketNumber = 0;
	bool _hasPacket = false;
	GameInputDeviceState* _deviceState;
	IGameInputDevice* _device;
	ULONGLONG _nextProbeTime = 0;
	bool _reportedNoController = false;

public:
	explicit GameInputReading(GameInputDeviceState* deviceState, IGameInputDevice* device)
		: _deviceState(deviceState), _device(device)
	{
		LOG_FUNCTION_CALL;
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (ppvObj == nullptr)
			return E_POINTER;
		*ppvObj = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	GameInputKind STDMETHODCALLTYPE GetInputKind() noexcept override
	{
		LOG_FUNCTION_CALL;
		return GameInputKindGamepad;
	}
	uint64_t STDMETHODCALLTYPE GetSequenceNumber(GameInputKind inputKind) noexcept override
	{
		LOG_FUNCTION_CALL;
		return (inputKind & GameInputKindGamepad) != 0 ? _sequence.load() : 0;
	}

	uint64_t STDMETHODCALLTYPE GetTimestamp() noexcept override
	{
		LOG_FUNCTION_CALL;
		return _timestamp.load();
	}

	void STDMETHODCALLTYPE GetDevice(IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
		{
			*device = _device;
			_device->AddRef();
		}
	}

	bool STDMETHODCALLTYPE GetRawReport(IGameInputRawDeviceReport** report) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (report != nullptr)
			*report = nullptr;
		return false;
	}

	uint32_t STDMETHODCALLTYPE GetControllerAxisCount() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetControllerAxisState(uint32_t stateArrayCount, float* stateArray) noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetControllerButtonCount() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetControllerButtonState(uint32_t stateArrayCount, bool* stateArray) noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetControllerSwitchCount() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetControllerSwitchState(uint32_t stateArrayCount, GameInputSwitchPosition* stateArray) noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetKeyState(uint32_t stateArrayCount, GameInputKeyState* stateArray) noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	bool STDMETHODCALLTYPE GetMouseState(GameInputMouseState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	uint32_t STDMETHODCALLTYPE GetTouchCount() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint32_t STDMETHODCALLTYPE GetTouchState(uint32_t stateArrayCount, GameInputTouchState* stateArray) noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	bool STDMETHODCALLTYPE GetMotionState(GameInputMotionState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	bool STDMETHODCALLTYPE GetArcadeStickState(GameInputArcadeStickState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	bool STDMETHODCALLTYPE GetFlightStickState(GameInputFlightStickState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	bool STDMETHODCALLTYPE GetGamepadState(GameInputGamepadState* state) noexcept override
	{
		LOG_FUNCTION_CALL;

		if (state == nullptr)
			return false;

		std::lock_guard<std::mutex> lock(_readingMutex);
		XINPUT_STATE xinputState;
		bool xinputSuccess = false;

		ZeroMemory(&xinputState, sizeof(XINPUT_STATE));
		ZeroMemory(state, sizeof(GameInputGamepadState));

		const auto xinputSlot = _deviceState->xinputSlot.load();

		if (xinputSlot == -1)
		{
			const ULONGLONG now = GetTickCount64();
			// Avoid polling all four empty slots on every game input request.
			if (now < _nextProbeTime)
				return false;

			for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
			{
				const DWORD result = XInputGetState(i, &xinputState);
				if (result == ERROR_SUCCESS)
				{
					LOG_SAFE(AixLog::Severity::info, "using xinput slot: " << i);
					xinputSuccess = true;
					_deviceState->xinputSlot = static_cast<int>(i);
					_reportedNoController = false;
					_nextProbeTime = 0;
					break;
				}
				if (result != ERROR_DEVICE_NOT_CONNECTED && !_reportedNoController)
					LOG_SAFE(AixLog::Severity::warning, "xinput probe error: " << result << " slot: " << i);
			}
			if (!xinputSuccess)
			{
				_nextProbeTime = now + 100;
				if (!_reportedNoController)
					LOG_SAFE(AixLog::Severity::info, "no XInput controller connected");
				_reportedNoController = true;
			}
		}
		else
		{
			const DWORD result = XInputGetState(static_cast<DWORD>(xinputSlot), &xinputState);
			xinputSuccess = result == ERROR_SUCCESS;
			if (!xinputSuccess)
			{
				LOG_SAFE(AixLog::Severity::info, "lost XInput slot: " << xinputSlot << " result: " << result);
				_nextProbeTime = 0; // Try to acquire an available slot on the next request.
			}
		}

		if (xinputSuccess)
		{
			if (!_hasPacket || _lastPacketNumber != xinputState.dwPacketNumber)
			{
				_lastPacketNumber = xinputState.dwPacketNumber;
				_hasPacket = true;
				_timestamp.store(TimestampMicroseconds());
				++_sequence;
			}

			ConvertXInputToGameInput(xinputState, state);
		}
		else
		{
			_deviceState->xinputSlot = -1;
			_hasPacket = false;
		}

		return xinputSuccess;
	}

	bool STDMETHODCALLTYPE GetRacingWheelState(GameInputRacingWheelState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	bool STDMETHODCALLTYPE GetUiNavigationState(GameInputUiNavigationState* state) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}
};

class GameInput : public IGameInput {
private:
	GameInputDeviceState _deviceState{};
	GameInputDevice _device{ &_deviceState };
	GameInputReading _reading{ &_deviceState, &_device };
	UINT64 _lastGamepadReading = 0;
	std::mutex _nextReadingMutex;
	std::atomic<GameInputCallbackToken> _nextCallbackToken{1};

public:
	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (ppvObj == nullptr)
			return E_POINTER;
		*ppvObj = nullptr;
		return E_NOINTERFACE;
	}

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return 0;
	}

	uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override
	{
		LOG_FUNCTION_CALL;
		return TimestampMicroseconds();
	}

	HRESULT STDMETHODCALLTYPE GetCurrentReading(GameInputKind inputKind, IGameInputDevice* device, IGameInputReading** reading) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (reading == nullptr)
			return E_POINTER;
		*reading = nullptr;

		if (device == &_device)
		{
			*reading = &_reading;
			return S_OK;
		}

		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetNextReading(IGameInputReading* referenceReading, GameInputKind inputKind, IGameInputDevice* device, IGameInputReading** reading) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (reading == nullptr)
			return E_POINTER;
		*reading = nullptr;

		if (device == &_device)
		{
			std::lock_guard<std::mutex> lock(_nextReadingMutex);
			GameInputGamepadState gamepad_state = {};
			if (_reading.GetGamepadState(&gamepad_state))
			{
				const auto sequence = _reading.GetSequenceNumber(GameInputKindGamepad);
				if (std::exchange(_lastGamepadReading, sequence) != sequence)
				{
					*reading = &_reading;
					return S_OK;
				}
			}

			return GAMEINPUT_E_READING_NOT_FOUND;
		}

		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetPreviousReading(IGameInputReading* referenceReading, GameInputKind inputKind, IGameInputDevice* device, IGameInputReading** reading) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (reading == nullptr)
			return E_POINTER;
		*reading = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE GetTemporalReading(uint64_t timestamp, IGameInputDevice* device, IGameInputReading** reading) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (reading == nullptr)
			return E_POINTER;
		*reading = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE RegisterReadingCallback(IGameInputDevice* device, GameInputKind inputKind, float analogThreshold, void* context, GameInputReadingCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (callbackToken != nullptr)
			*callbackToken = 0;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(IGameInputDevice* device, GameInputKind inputKind, GameInputDeviceStatus statusFilter, GameInputEnumerationKind enumerationKind, void* context, GameInputDeviceCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept override
	{
		LOG_FUNCTION_CALL;

		if (callbackToken != nullptr)
			*callbackToken = 0;
		if (callbackFunc == nullptr)
			return E_POINTER;

		if ((inputKind & GameInputKindGamepad) != 0 && (statusFilter & GameInputDeviceConnected) != 0)
		{
			LOG_SAFE(AixLog::Severity::info, "calling device callback with our fake device");
			// Preserve the upstream one-shot virtual-device enumeration behavior.
			const auto token = _nextCallbackToken.fetch_add(1);
			if (callbackToken != nullptr)
				*callbackToken = token;
			callbackFunc(token, context, &_device, TimestampMicroseconds(), GameInputDeviceConnected, GameInputDeviceConnected);
			return S_OK;
		}

		LOG_SAFE(AixLog::Severity::info, "not returning fake device, inputKind: " << inputKind << " statusFilter: " << statusFilter);

		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE RegisterGuideButtonCallback(IGameInputDevice* device, void* context, GameInputGuideButtonCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (callbackToken != nullptr)
			*callbackToken = 0;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE RegisterKeyboardLayoutCallback(IGameInputDevice* device, void* context, GameInputKeyboardLayoutCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (callbackToken != nullptr)
			*callbackToken = 0;
		return E_NOTIMPL;
	}

	void STDMETHODCALLTYPE StopCallback(GameInputCallbackToken callbackToken) noexcept override
	{
		LOG_FUNCTION_CALL;
	}

	bool STDMETHODCALLTYPE UnregisterCallback(GameInputCallbackToken callbackToken, uint64_t timeoutInMicroseconds) noexcept override
	{
		LOG_FUNCTION_CALL;
		return false;
	}

	HRESULT STDMETHODCALLTYPE CreateDispatcher(IGameInputDispatcher** dispatcher) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (dispatcher != nullptr)
			*dispatcher = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE CreateAggregateDevice(GameInputKind inputKind, IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
			*device = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE FindDeviceFromId(const APP_LOCAL_DEVICE_ID* value, IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
			*device = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE FindDeviceFromObject(IUnknown* value, IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
			*device = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformHandle(HANDLE value, IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
			*device = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE FindDeviceFromPlatformString(LPCWSTR value, IGameInputDevice** device) noexcept override
	{
		LOG_FUNCTION_CALL;
		if (device != nullptr)
			*device = nullptr;
		return E_NOTIMPL;
	}

	HRESULT STDMETHODCALLTYPE EnableOemDeviceSupport(uint16_t vendorId, uint16_t productId, uint8_t interfaceNumber, uint8_t collectionNumber) noexcept override
	{
		LOG_FUNCTION_CALL;
		return E_NOTIMPL;
	}

	void STDMETHODCALLTYPE SetFocusPolicy(GameInputFocusPolicy policy) noexcept override
	{
		LOG_FUNCTION_CALL;
	}
};

// Export the undecorated GameInputCreate name on 32-bit Windows as well.
#if defined(_MSC_VER) && defined(_M_IX86)
#pragma comment(linker, "/EXPORT:GameInputCreate=_GameInputCreate@4")
#endif

extern "C" __declspec(dllexport) HRESULT __stdcall GameInputCreate(_COM_Outptr_ IGameInput** gameInput)
{
	LOG_FUNCTION_CALL;

	if (gameInput == nullptr)
		return E_POINTER;

	static GameInput gameInputSingleton{};

	*gameInput = &gameInputSingleton;

	return S_OK;
}
