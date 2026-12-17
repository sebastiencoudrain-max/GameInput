// dllmain.cpp : Defines the entry point for the DLL application.

#include "pch.h"
#include "gameinput_v1.h"
#include "aixlog.hpp"
#include "xinput.h"
#include <algorithm>
#include <atomic>
#include <mutex>
#include <utility>
#include <cstring>
#include <new>
#include "input_math.h"
#include "gamepad_conversion.h"
#include "xinput_slots.h"
#include "device_callbacks.h"
#include "idle_monitor.h"
#include "configuration.h"
#include "game_logger.h"
#include "com_lifetime.h"

// Initialize logging on first API use, not under the Windows loader lock.
// The setting is read once per process; 0 disables all logging.
static AixLog::Severity MinimumLogSeverity() noexcept
{
    switch (configuration::Effective().level)
    {
    case configuration::LogLevel::Error: return AixLog::Severity::error;
    case configuration::LogLevel::Warning: return AixLog::Severity::warning;
    case configuration::LogLevel::Debug: return AixLog::Severity::debug;
    case configuration::LogLevel::Trace: return AixLog::Severity::trace;
    default: return AixLog::Severity::info;
    }
}
static game_logging::Logger* ActiveLogger() noexcept
{
    static const auto logger = []() noexcept -> std::unique_ptr<game_logging::Logger> {
        if (!configuration::Effective().logging || configuration::Effective().level == configuration::LogLevel::Off)
            return nullptr;
        try
        {
            const auto& settings = configuration::Effective();
            const auto level = MinimumLogSeverity();
            std::vector<AixLog::log_sink_ptr> sinks;
            if (settings.console)
                sinks.push_back(std::make_shared<AixLog::SinkCout>(level));
            auto directory = configuration::ModuleDirectory();
            if (!directory.empty())
                sinks.push_back(std::make_shared<game_logging::RotatingSink>(level,
                    directory + L"gameinput.log", settings.maxFileSizeMB * 1024ULL * 1024ULL,
                    settings.maxFiles));
            if (sinks.empty()) return nullptr;
            return std::unique_ptr<game_logging::Logger>(new game_logging::Logger(level,std::move(sinks)));
        }
        catch (...)
        {
            return nullptr;
        }
    }();
    return logger.get();
}

#define LOG_SAFE(severity, message) do { \
    if (auto* logger = ActiveLogger()) { \
        logger->Write(severity,__FUNCTION__,__FILE__,__LINE__, \
            [&](std::ostream& out) { out << message; }); \
    } \
} while (0)

#define LOG_FUNCTION_CALL do { \
    static std::atomic<bool> emitted{false}; \
    if (!emitted.load(std::memory_order_relaxed) && !emitted.exchange(true, std::memory_order_relaxed)) \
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

// All devices in one GameInputEngine instance share the logical slot bank.
// Function injection is internal, used by deterministic tests, not exported.
struct XInputBackend
{
	using PollFn = decltype(&XInputGetState);
	using OutputFn = decltype(&XInputSetState);
	PollFn poll;
	OutputFn output;
	std::mutex ioMutex;
	xinput_slots::Bank slots;
	hotplug::DeviceCallbacks callbacks;
	std::array<IGameInputDevice*, XUSER_MAX_COUNT> devices{};

	XInputBackend(PollFn get, OutputFn set) : poll(get), output(set) {}

	// Caller holds ioMutex. Every observed fixed-slot transition is queued
	// before releasing that lock, preserving observation order.
	DWORD Poll(int slot) noexcept
	{
		// Legacy mode never exposes fixed devices or retains subscriptions.
		if (!devices[0]) return slots.Poll(slot, poll, TimestampMicroseconds);
		const auto* before = slots.Get(slot);
		const auto order = before ? before->topology.Last().order : 0;
		const DWORD result = slots.Poll(slot, poll, TimestampMicroseconds);
		if (before && devices[static_cast<unsigned>(slot)])
		{
			const auto& event = before->topology.Last();
			// Registration is serialized by ioMutex; a future subscriber
			// obtains its own baseline rather than replaying old transitions.
			if (event.order != order && callbacks.HasActive())
				callbacks.Enqueue(devices[static_cast<unsigned>(slot)], event.timestamp,
					event.current == hotplug::Presence::Present ? GameInputDeviceConnected : GameInputDeviceNoStatus,
					event.previous == hotplug::Presence::Present ? GameInputDeviceConnected : GameInputDeviceNoStatus);
		}
		return result;
	}

	// Background discovery is opportunistic. Skip a busy backend instead of
	// queuing a monitor behind an active read/output call. A foreground call
	// may still briefly contend with a scan that has already acquired the lock.
	void ScanIdle() noexcept
	{
		if (!callbacks.HasActive()) return;
		{
			std::unique_lock<std::mutex> lock(ioMutex, std::try_to_lock);
			if (lock.owns_lock() && callbacks.HasActive())
				for (unsigned i = 0; i < devices.size(); ++i)
					Poll(static_cast<int>(i));
		}
		Dispatch();
	}

	void Dispatch() noexcept
	{
		if (!callbacks.HasActive() && !devices[0]) return;
		callbacks.Drain();
		if (const auto lost = callbacks.TakeOverflows())
			LOG_SAFE(AixLog::Severity::error, "callback queue overflow; subscriptions stopped: " << lost);
	}
};

 // Declare before the I/O lock: dispatch only after every exit unlocks it.
struct DispatchOnExit
{
	XInputBackend& backend;
	~DispatchOnExit() { backend.Dispatch(); }
};

class GameInputDeviceState {
public:
	XInputBackend& backend;
	const int fixedSlot;
	std::atomic<int> xinputSlot;

	GameInputDeviceState(XInputBackend& owner, int slot = -1)
		: backend(owner), fixedSlot(slot), xinputSlot(slot) {}
};

class GameInputDevice : public IGameInputDevice {
private:
	GameInputDeviceState* _deviceState;
	// The binding owns one reference throughout its lifetime.
	std::atomic<ULONG> _references{1};
	DWORD _lastRumbleResult = ERROR_SUCCESS;
	int _lastRumbleSlot = -1;
	versioned::Device _v1{*this, _deviceState->fixedSlot};

public:
	explicit GameInputDevice(GameInputDeviceState* deviceState) : _deviceState(deviceState)
	{
		LOG_FUNCTION_CALL;
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		return versioned::Query<IGameInputDevice, gi1::IGameInputDevice>(this, &_v1, riid, ppvObj);
	}

	// Internal snapshot ownership must not log during DLL teardown.
	ULONG RetainDevice() noexcept { return com_lifetime::RetainAnchored(_references); }
	ULONG DropDevice() noexcept { return com_lifetime::ReleaseAnchored(_references); }

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return RetainDevice();
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return DropDevice();
	}

	const GameInputDeviceInfo* STDMETHODCALLTYPE GetDeviceInfo() noexcept override
	{
		LOG_FUNCTION_CALL;

		static const auto dev_info = [] {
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

			std::array<GameInputDeviceInfo, XUSER_MAX_COUNT + 1> entries{};
			for (unsigned i = 0; i < entries.size(); ++i)
			{
				entries[i] = info;
				// ID 1 is reserved for the legacy virtual device.
				// IDs 2..5 identify fixed logical slots, not hardware serials.
				entries[i].deviceId = { static_cast<uint8_t>(i + 1) };
				entries[i].deviceRootId = entries[i].deviceId;
			}
			return entries;
		}();

		return &dev_info[static_cast<unsigned>(_deviceState->fixedSlot + 1)];
	}

	GameInputDeviceStatus STDMETHODCALLTYPE GetDeviceStatus() noexcept override
	{
		LOG_FUNCTION_CALL;
		if (_deviceState->fixedSlot < 0)
			return GameInputDeviceConnected; // retain legacy virtual enumeration
		DispatchOnExit dispatch{_deviceState->backend};
		std::lock_guard<std::mutex> lock(_deviceState->backend.ioMutex);
		const DWORD result = _deviceState->backend.Poll(_deviceState->fixedSlot);
		return result == ERROR_SUCCESS ? GameInputDeviceConnected : GameInputDeviceNoStatus;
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

		// Use the existing two-motor mix. A null request explicitly stops both motors.
		const auto speeds = params != nullptr
			? input_math::ClassicRumble(params->lowFrequency, params->highFrequency,
				params->leftTrigger, params->rightTrigger)
			: input_math::ClassicRumble(0.0f, 0.0f, 0.0f, 0.0f);
		XINPUT_VIBRATION vibration = { speeds.low, speeds.high };

		DispatchOnExit dispatch{_deviceState->backend};
		std::unique_lock<std::mutex> lock(_deviceState->backend.ioMutex);
		const int slot = _deviceState->xinputSlot.load();
		if (slot < 0 || slot >= static_cast<int>(XUSER_MAX_COUNT))
		{
			_lastRumbleSlot = -1;
			_lastRumbleResult = ERROR_SUCCESS;
			return;
		}

		// Fixed devices can receive output before their first reading. Refresh
		// the known connection state without ever selecting a different slot.
		if (_deviceState->fixedSlot >= 0)
			_deviceState->backend.Poll(slot);

		// Always forward requests (including zero); do not suppress a stop or refresh.
		const DWORD result = _deviceState->backend.slots.Rumble(slot, vibration, _deviceState->backend.output);
		const bool reportError = result != ERROR_SUCCESS && (result != _lastRumbleResult || slot != _lastRumbleSlot);
		_lastRumbleSlot = slot;
		_lastRumbleResult = result;
		lock.unlock();
		if (reportError)
			LOG_SAFE(AixLog::Severity::error, "xinput set state error: " << result << " slot: " << slot);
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

#ifdef GAMEINPUT_SNAPSHOT_TEST
// Test-only lifetime instrumentation; no exported symbols or release overhead.
static std::atomic<unsigned> liveSnapshots{0};
#endif
class GameInputReading final : public IGameInputReading {
private:
	const bool _immutable = false;
	std::atomic<ULONG> _references{1};
	GameInputGamepadState _captured{};
	uint64_t _order = 0;
	uint64_t _generation = 0;
	std::atomic<uint64_t> _timestamp{0};
	std::atomic<uint64_t> _sequence{0};
	int _lastObservedSlot = -1;
	uint64_t _lastSlotSequence = 0;
	GameInputDeviceState* _deviceState;
	GameInputDevice* _device;
	versioned::Reading _v1{*this};
	ULONGLONG _nextProbeTime = 0;
	bool _reportedNoController = false;

public:
	explicit GameInputReading(GameInputDeviceState* deviceState, GameInputDevice* device)
		: _deviceState(deviceState), _device(device)
	{
		LOG_FUNCTION_CALL;
	}

	// Immutable snapshots are allocated for newly captured journal samples.
	GameInputReading(GameInputDeviceState* state, GameInputDevice* device,
		const xinput_slots::State& sample) noexcept
		: _immutable(true), _order(sample.order), _generation(sample.generation),
		  _timestamp(sample.timestamp), _sequence(sample.sequence),
		  _deviceState(state), _device(device)
	{
		// A captured sample owns a device reference, independently of client GetDevice calls.
		_device->RetainDevice();
		ConvertXInputToGameInput(sample.sample, &_captured);
#ifdef GAMEINPUT_SNAPSHOT_TEST
		++liveSnapshots;
#endif
	}

	~GameInputReading()
	{
		if (_immutable) _device->DropDevice();
#ifdef GAMEINPUT_SNAPSHOT_TEST
		if (_immutable) --liveSnapshots;
#endif
	}

	uint64_t Order() const noexcept { return _order; }
	uint64_t Generation() const noexcept { return _generation; }
	int Slot() const noexcept { return _deviceState->fixedSlot; }

	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		return versioned::Query<IGameInputReading, gi1::IGameInputReading>(this, &_v1, riid, ppvObj);
	}

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return _immutable ? RetainSnapshot() : com_lifetime::RetainAnchored(_references);
	}

	ULONG RetainSnapshot() noexcept
	{
		return _immutable ? _references.fetch_add(1, std::memory_order_relaxed) + 1 : 0;
	}

	// Internal cache cleanup must not initialize or invoke logging during DLL teardown.
	ULONG DropSnapshot() noexcept
	{
		if (!_immutable)
			return 0;
		const ULONG remaining = _references.fetch_sub(1, std::memory_order_acq_rel) - 1;
		if (!remaining)
			delete this;
		return remaining;
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return _immutable ? DropSnapshot() : com_lifetime::ReleaseAnchored(_references);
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

		if (_immutable)
		{
			*state = _captured; // Never poll hardware while reading a retained snapshot.
			return true;
		}

		DispatchOnExit dispatch{_deviceState->backend};
		std::unique_lock<std::mutex> lock(_deviceState->backend.ioMutex);
		bool xinputSuccess = false;
		XINPUT_STATE captured{};
		int acquiredSlot = -1;
		bool reportEmpty = false;
		bool reportLost = false;
		DWORD lostResult = ERROR_SUCCESS;
		std::array<DWORD, XUSER_MAX_COUNT> probeErrors{};
		ZeroMemory(state, sizeof(GameInputGamepadState));

		// A fixed device never falls through to another controller on loss.
		if (_deviceState->fixedSlot >= 0)
		{
			const int slot = _deviceState->fixedSlot;
			if (_deviceState->backend.Poll(slot) != ERROR_SUCCESS)
				return false;
			const auto* sample = _deviceState->backend.slots.Get(slot);
			_timestamp.store(sample->timestamp);
			_sequence.store(sample->sequence);
			captured = sample->sample;
			lock.unlock();
			ConvertXInputToGameInput(captured, state);
			return true;
		}

		const auto xinputSlot = _deviceState->xinputSlot.load();

		if (xinputSlot == -1)
		{
			const ULONGLONG now = GetTickCount64();
			// Avoid polling all four empty slots on every game input request.
			if (now < _nextProbeTime)
				return false;

			for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
			{
				const DWORD result = _deviceState->backend.Poll(static_cast<int>(i));
				if (result == ERROR_SUCCESS)
				{
					acquiredSlot = static_cast<int>(i);
					xinputSuccess = true;
					_deviceState->xinputSlot = static_cast<int>(i);
					_reportedNoController = false;
					_nextProbeTime = 0;
					break;
				}
				if (result != ERROR_DEVICE_NOT_CONNECTED && !_reportedNoController)
					probeErrors[i] = result;
			}
			if (!xinputSuccess)
			{
				_nextProbeTime = now + 100;
				reportEmpty = !_reportedNoController;
				_reportedNoController = true;
			}
		}
		else
		{
			const DWORD result = _deviceState->backend.Poll(xinputSlot);
			xinputSuccess = result == ERROR_SUCCESS;
			if (!xinputSuccess)
			{
				reportLost = true;
				lostResult = result;
				_nextProbeTime = 0; // Try to acquire an available slot on the next request.
			}
		}

		if (xinputSuccess)
		{
			const int selected = _deviceState->xinputSlot.load();
			const auto* slot = _deviceState->backend.slots.Get(selected);
			// Retain the legacy virtual device's monotonic sequence even if it
			// moves to another logical XInput slot.
			if (_lastObservedSlot != selected || _lastSlotSequence != slot->sequence)
			{
				_lastObservedSlot = selected;
				_lastSlotSequence = slot->sequence;
				_timestamp.store(slot->timestamp);
				++_sequence;
			}

			captured = slot->sample;
		}
		else
		{
			_deviceState->xinputSlot = -1;
			_lastObservedSlot = -1;
		}

		// Copy the sample and update all routing/sequence state before releasing
		// the shared I/O lock. Conversion and transition log I/O need no lock.
		lock.unlock();
		if (xinputSuccess)
			ConvertXInputToGameInput(captured, state);
		for (unsigned i = 0; i < probeErrors.size(); ++i)
			if (probeErrors[i])
				LOG_SAFE(AixLog::Severity::warning, "xinput probe error: " << probeErrors[i] << " slot: " << i);
		if (acquiredSlot >= 0)
			LOG_SAFE(AixLog::Severity::info, "using xinput slot: " << acquiredSlot);
		if (reportEmpty)
			LOG_SAFE(AixLog::Severity::info, "no XInput controller connected");
		if (reportLost)
			LOG_SAFE(AixLog::Severity::info, "lost XInput slot: " << xinputSlot << " result: " << lostResult);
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

 // Each multi read captures at most four slots, each replacing at most two
 // owning references (latest + journal). Declared before the I/O lock so
 // releases/destruction occur after the lock is released, even on early return.
struct DeferredSnapshotDrops
{
	std::array<GameInputReading*, 2 * XUSER_MAX_COUNT> entries{};
	unsigned count = 0;
	void Add(GameInputReading* sample) noexcept
	{
		// Defensive fallback if future callers exceed the current bound.
		if (count < entries.size()) entries[count++] = sample;
		else sample->DropSnapshot();
	}
	~DeferredSnapshotDrops()
	{
		for (unsigned i = 0; i < count; ++i)
			entries[i]->DropSnapshot();
	}
	DeferredSnapshotDrops() = default;
	DeferredSnapshotDrops(const DeferredSnapshotDrops&) = delete;
	DeferredSnapshotDrops& operator=(const DeferredSnapshotDrops&) = delete;
};

struct DeviceBinding
{
	GameInputDeviceState state;
	GameInputDevice device;
	GameInputReading reading; // legacy mutable reading
	GameInputReading* latest = nullptr; // owning reference; protected by backend.ioMutex
	uint64_t lastSequence = 0;
	ULONGLONG nextEmptyProbe = 0; // reading path only; explicit requests bypass it
	std::mutex nextMutex;

	DeviceBinding(XInputBackend& backend, int slot)
		: state(backend, slot), device(&state), reading(&state, &device) {}
	~DeviceBinding() { if (latest) latest->DropSnapshot(); }
};

enum class ReadingDirection { Current, Next, Previous };

class GameInputEngine : public IGameInput {
private:
	// The module-owned singleton (or explicit test owner) retains one anchor.
	std::atomic<ULONG> _references{1};
	XInputBackend _backend;
	const bool _multi;
	DeviceBinding _legacy{ _backend, -1 };
	DeviceBinding _slot0{ _backend, 0 };
	DeviceBinding _slot1{ _backend, 1 };
	DeviceBinding _slot2{ _backend, 2 };
	DeviceBinding _slot3{ _backend, 3 };
	std::array<DeviceBinding*, XUSER_MAX_COUNT> _fixed{{ &_slot0, &_slot1, &_slot2, &_slot3 }};
	versioned::Input _v1{*this, _multi ? nullptr : &_legacy.device};
	std::atomic<GameInputCallbackToken> _nextCallbackToken{UINT64_C(1) << 63}; // legacy one-shot only
	uint64_t _legacyOrder = 0, _legacyGeneration = 0, _legacySampleOrder = 0, _legacySlotGeneration = 0;
	int _legacySampleSlot = -1;
	// Bounded observed-sample journal, not the native asynchronous 500 ms stream.
	static constexpr unsigned HistoryCapacity = 64;
	std::array<GameInputReading*, HistoryCapacity> _history{};
	unsigned _historyNext = 0;
	std::array<uint64_t, XUSER_MAX_COUNT> _evictedThrough{};
	using TickFn = decltype(&GetTickCount64);
	TickFn _tick;
	hotplug::IdleMonitor _monitor;
	static constexpr ULONGLONG EmptyProbeIntervalMs = 100;

	DeviceBinding* FindBinding(IGameInputDevice* device) noexcept
	{
		if (!_multi)
			return device == &_legacy.device ? &_legacy : nullptr;
		for (auto* binding : _fixed)
			if (device == &binding->device)
				return binding;
		return nullptr;
	}

	// All helpers below run under the same backend lock as connection and rumble.
	GameInputReading* FindReference(IGameInputReading* reading) noexcept
	{
		// Validate by pointer equality only: never downcast or dereference a
		// foreign COM implementation. Cached latest readings remain valid.
		if (!_multi && _legacy.latest && _legacy.latest == reading) return _legacy.latest;
		for (auto* binding : _fixed)
			if (binding->latest && binding->latest == reading)
				return binding->latest;
		for (auto* saved : _history)
			if (saved && saved == reading)
				return saved;
		return nullptr;
	}

	static unsigned JournalIndex(const GameInputReading& sample) noexcept
	{
		return sample.Slot() < 0 ? 0u : static_cast<unsigned>(sample.Slot());
	}

	HRESULT StoreCapture(DeviceBinding& binding, const xinput_slots::State& sample, DeferredSnapshotDrops& retired) noexcept
	{
		if (binding.latest && binding.latest->Order() == sample.order)
			return S_OK;
		auto* captured = new (std::nothrow) GameInputReading(&binding.state, &binding.device, sample);
		if (!captured)
			return E_OUTOFMEMORY;
		if (binding.latest)
			retired.Add(binding.latest);
		binding.latest = captured;
		captured->RetainSnapshot();
		if (auto* evicted = _history[_historyNext])
		{
			auto& floor = _evictedThrough[JournalIndex(*evicted)];
			floor = (std::max)(floor, evicted->Order());
			retired.Add(evicted);
		}
		_history[_historyNext] = captured;
		_historyNext = (_historyNext + 1) % HistoryCapacity;
		if (_backend.callbacks.HasReadingActive())
			_backend.callbacks.EnqueueReading(&binding.device, captured);
		return S_OK;
	}

	HRESULT Capture(DeviceBinding& binding, bool automaticScan, ULONGLONG now, DeferredSnapshotDrops& retired) noexcept
	{
		const int slot = binding.state.fixedSlot;
		const auto* previous = _backend.slots.Get(slot);
		if (automaticScan && !previous->connected &&
			previous->lastResult == ERROR_DEVICE_NOT_CONNECTED && now < binding.nextEmptyProbe)
			return GAMEINPUT_E_DEVICE_DISCONNECTED;

		const DWORD polled = _backend.Poll(slot);
		binding.nextEmptyProbe = polled == ERROR_DEVICE_NOT_CONNECTED ? now + EmptyProbeIntervalMs : 0;
		if (polled == ERROR_DEVICE_NOT_CONNECTED)
			return GAMEINPUT_E_DEVICE_DISCONNECTED;
		if (polled != ERROR_SUCCESS)
			return HRESULT_FROM_WIN32(polled);
		return StoreCapture(binding, *_backend.slots.Get(slot), retired);
	}

	// A modern client in the default single-device mode receives real immutable
	// snapshots. The v0 mutable legacy path and virtual enumeration stay intact.
	// All selection, generation and journal updates use the existing backend lock.
	HRESULT CaptureLegacy(ULONGLONG now, DeferredSnapshotDrops& retired) noexcept
	{
		int selected = _legacy.state.xinputSlot.load();
		DWORD polled = ERROR_DEVICE_NOT_CONNECTED;
		if (selected >= 0)
		{
			polled = _backend.Poll(selected);
			if (polled != ERROR_SUCCESS)
			{
				_legacy.state.xinputSlot = -1;
				_legacySampleSlot = -1;
				_legacy.nextEmptyProbe = 0;
				return polled == ERROR_DEVICE_NOT_CONNECTED ? GAMEINPUT_E_DEVICE_DISCONNECTED : HRESULT_FROM_WIN32(polled);
			}
		}
		else
		{
			if (now < _legacy.nextEmptyProbe)
				return GAMEINPUT_E_DEVICE_DISCONNECTED;
			DWORD firstError = ERROR_DEVICE_NOT_CONNECTED;
			for (int slot = 0; slot < static_cast<int>(XUSER_MAX_COUNT); ++slot)
			{
				polled = _backend.Poll(slot);
				if (polled == ERROR_SUCCESS) { selected = slot; break; }
				if (polled != ERROR_DEVICE_NOT_CONNECTED && firstError == ERROR_DEVICE_NOT_CONNECTED)
					firstError = polled;
			}
			if (selected < 0)
			{
				_legacySampleSlot = -1;
				_legacy.nextEmptyProbe = now + EmptyProbeIntervalMs;
				return firstError == ERROR_DEVICE_NOT_CONNECTED ? GAMEINPUT_E_DEVICE_DISCONNECTED : HRESULT_FROM_WIN32(firstError);
			}
			_legacy.state.xinputSlot = selected;
		}
		_legacy.nextEmptyProbe = 0;
		auto sample = *_backend.slots.Get(selected);
		const bool changedGeneration = selected != _legacySampleSlot || sample.generation != _legacySlotGeneration;
		if (changedGeneration || sample.order != _legacySampleOrder || !_legacy.latest)
		{
			// Use a virtual stream order independent of the physical slot's sequence.
			const auto generation = _legacyGeneration + (changedGeneration ? 1 : 0);
			const auto physicalOrder = sample.order, physicalGeneration = sample.generation;
			sample.order = sample.sequence = _legacyOrder + 1;
			sample.generation = generation;
			const HRESULT hr = StoreCapture(_legacy, sample, retired);
			if (FAILED(hr)) return hr;
			_legacyOrder = sample.order;
			_legacyGeneration = generation;
			_legacySampleSlot = selected;
			_legacySlotGeneration = physicalGeneration;
			_legacySampleOrder = physicalOrder;
		}
		return S_OK;
	}

	HRESULT JournalReading(ReadingDirection direction, IGameInputReading* referenceReading,
		GameInputKind kind, IGameInputDevice* device, IGameInputReading** result) noexcept
	{
		if ((kind & GameInputKindGamepad) == 0)
			return GAMEINPUT_E_READING_NOT_FOUND;
		DeviceBinding* filter = device ? FindBinding(device) : nullptr;
		if (device && !filter)
			return GAMEINPUT_E_DEVICE_NOT_FOUND;
		const bool next = direction == ReadingDirection::Next;
		const bool previous = direction == ReadingDirection::Previous;
		if ((next || previous) && !referenceReading)
			return E_POINTER;
		DispatchOnExit dispatch{_backend};
		DeferredSnapshotDrops retired;
		std::lock_guard<std::mutex> lock(_backend.ioMutex);
		uint64_t referenceOrder = 0;
		if (next || previous)
		{
			auto* reference = FindReference(referenceReading);
			if (!reference)
				return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
			referenceOrder = reference->Order();
		}

		const auto now = _tick();
		if (!_multi)
		{
			const HRESULT hr = CaptureLegacy(now, retired);
			if (FAILED(hr))
				return (!filter && hr == GAMEINPUT_E_DEVICE_DISCONNECTED) ? GAMEINPUT_E_READING_NOT_FOUND : hr;
		}
		else
		{
			HRESULT firstBackendError = S_OK;
			bool available = false;
			for (auto* binding : _fixed)
			{
				if (filter && binding != filter) continue;
				const HRESULT hr = Capture(*binding, !filter, now, retired);
				if (SUCCEEDED(hr)) available = true;
				else if (filter || hr == E_OUTOFMEMORY) return hr;
				else if (hr != GAMEINPUT_E_DEVICE_DISCONNECTED && SUCCEEDED(firstBackendError)) firstBackendError = hr;
			}
			if (!available && FAILED(firstBackendError)) return firstBackendError;
		}
		if (next)
		{
			if (!_multi && _evictedThrough[0] > referenceOrder) return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
			if (_multi)
				for (auto* binding : _fixed)
					if ((!filter || filter == binding) &&
						_evictedThrough[static_cast<unsigned>(binding->state.fixedSlot)] > referenceOrder)
						return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
		}

		GameInputReading* best = nullptr;
		auto consider = [&](GameInputReading* candidate) noexcept {
			if (!candidate) return;
			const int slot = candidate->Slot();
			if (filter && slot != filter->state.fixedSlot) return;
			if (!_multi)
			{
				if (slot >= 0 || candidate->Generation() != _legacyGeneration || _legacySampleSlot < 0) return;
			}
			else
			{
				const auto* current = _backend.slots.Get(slot);
				if (!current || !current->connected || candidate->Generation() != current->generation) return;
			}
			if (next)
			{
				if (candidate->Order() > referenceOrder && (!best || candidate->Order() < best->Order())) best = candidate;
			}
			else if (previous)
			{
				if (candidate->Order() < referenceOrder && (!best || candidate->Order() > best->Order())) best = candidate;
			}
			else if (!best || candidate->Order() > best->Order()) best = candidate;
		};
		if (_multi)
			for (auto* binding : _fixed) consider(binding->latest);
		else consider(_legacy.latest);
		if ((next && best) || previous)
			for (auto* saved : _history) consider(saved);
		if (previous)
		{
			// Do not skip a missing observation that could have been the nearest
			// predecessor. An evicted reference itself is handled above.
			const uint64_t bestOrder = best ? best->Order() : 0;
			auto lost = [&](unsigned index) noexcept {
				return _evictedThrough[index] > bestOrder; // conservative if the capture evicted across the reference
			};
			if (!_multi && lost(0)) return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
			if (_multi)
				for (auto* binding : _fixed)
					if ((!filter || filter == binding) && lost(static_cast<unsigned>(binding->state.fixedSlot)))
						return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
		}
		if (!best) return GAMEINPUT_E_READING_NOT_FOUND;
		best->RetainSnapshot();
		*result = best;
		return S_OK;
	}

	// Optional autonomous mode already pins the DLL. Capture actual readings
	// for active subscriptions on its existing worker; otherwise keep the old
	// cheap topology-only scan. No additional worker or loader-lock wait.
	void ScanIdle() noexcept
	{
		if (!_backend.callbacks.HasReadingActive()) { _backend.ScanIdle(); return; }
		DispatchOnExit dispatch{_backend};
		DeferredSnapshotDrops retired;
		std::unique_lock<std::mutex> lock(_backend.ioMutex, std::try_to_lock);
		if (!lock.owns_lock() || !_backend.callbacks.HasActive()) return;
		// Only autonomous discovery backs off confirmed empty slots. The
        // foreground device-specific path and transient failures still probe.
        const auto now = _tick();
        for (auto* binding : _fixed) Capture(*binding, true, now, retired);
	}

public:
#ifdef GAMEINPUT_SNAPSHOT_TEST
    // Exercise the real monitor scan synchronously with a deterministic clock.
    void ScanIdleForTest() noexcept { ScanIdle(); }
#endif
	explicit GameInputEngine(bool multi = false, XInputBackend::PollFn poll = XInputGetState,
		XInputBackend::OutputFn output = XInputSetState, TickFn tick = GetTickCount64,
		bool autonomous = false, unsigned monitorIntervalMs = 100)
		: _backend(poll, output), _multi(multi), _tick(tick),
		  _monitor(multi && autonomous, this,
			[](void* p) { return static_cast<GameInputEngine*>(p)->_backend.callbacks.HasActive(); },
			[](void* p) { static_cast<GameInputEngine*>(p)->ScanIdle(); }, monitorIntervalMs)
	{
		if (_multi)
			for (unsigned i = 0; i < _fixed.size(); ++i)
				_backend.devices[i] = &_fixed[i]->device;
	}

	~GameInputEngine()
	{
		// Explicit/test owners join before destroying devices and the backend.
		// The production autonomous singleton is pinned and never destructed.
		_monitor.Shutdown();
		_backend.callbacks.Clear();
		for (auto* saved : _history)
			if (saved) saved->DropSnapshot();
	}

	HRESULT STDMETHODCALLTYPE QueryInterface(const IID& riid, void** ppvObj) noexcept override
	{
		LOG_FUNCTION_CALL;
		return versioned::Query<IGameInput, gi1::IGameInput>(this, &_v1, riid, ppvObj);
	}

	ULONG STDMETHODCALLTYPE AddRef() noexcept override
	{
		LOG_FUNCTION_CALL;
		return com_lifetime::RetainAnchored(_references);
	}

	ULONG STDMETHODCALLTYPE Release() noexcept override
	{
		LOG_FUNCTION_CALL;
		return com_lifetime::ReleaseAnchored(_references);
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
		if (_multi)
			return JournalReading(ReadingDirection::Current, nullptr, inputKind, device, reading);

		if (auto* binding = FindBinding(device))
		{
			binding->reading.AddRef();
			*reading = &binding->reading;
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
		if (_multi)
			return JournalReading(ReadingDirection::Next, referenceReading, inputKind, device, reading);

		if (auto* binding = FindBinding(device))
		{
			// Keep the legacy latest-reading behavior unchanged.
			std::lock_guard<std::mutex> lock(binding->nextMutex);
			GameInputGamepadState gamepad_state = {};
			if (binding->reading.GetGamepadState(&gamepad_state))
			{
				const auto sequence = binding->reading.GetSequenceNumber(GameInputKindGamepad);
				if (std::exchange(binding->lastSequence, sequence) != sequence)
				{
					binding->reading.AddRef();
					*reading = &binding->reading;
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
		if (!reading) return E_POINTER;
		*reading = nullptr;
		if (!_multi) return E_NOTIMPL; // v0 legacy mutable stream has no history
		return JournalReading(ReadingDirection::Previous, referenceReading, inputKind, device, reading);
	}

	HRESULT ModernReading(ReadingDirection direction, IGameInputReading* reference, GameInputKind kind,
		IGameInputDevice* device, IGameInputReading** result) noexcept
	{
		if (!result) return E_POINTER;
		*result = nullptr;
		return JournalReading(direction, reference, kind, device, result);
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
		if (callbackToken) *callbackToken = 0;
		if (!_multi) return E_NOTIMPL; // retain v0 legacy contract
		if (!(analogThreshold >= 0.0f && analogThreshold <= 1.0f)) return E_INVALIDARG;
		if (analogThreshold != 0.0f) return E_NOTIMPL;
		return RegisterReadingCallbackImpl(device, inputKind, context, callbackFunc, callbackToken);
	}

	HRESULT RegisterReadingCallbackImpl(IGameInputDevice* device, GameInputKind kind, void* context,
		versioned::ReadingCallback callback, GameInputCallbackToken* token) noexcept
	{
		if (token) *token = 0;
		if (!token || !callback) return E_POINTER;
		if (!(kind & GameInputKindGamepad)) return E_NOTIMPL;
		if (device && !FindBinding(device)) return GAMEINPUT_E_DEVICE_NOT_FOUND;
		{
			std::lock_guard<std::mutex> lock(_backend.ioMutex);
			const HRESULT hr = _backend.callbacks.RegisterReading(device, context, callback, *token);
			if (FAILED(hr)) return hr;
		}
		if (_multi) _monitor.Wake();
		return S_OK;
	}

	HRESULT STDMETHODCALLTYPE RegisterDeviceCallback(IGameInputDevice* device, GameInputKind inputKind, GameInputDeviceStatus statusFilter, GameInputEnumerationKind enumerationKind, void* context, GameInputDeviceCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept override
	{
		return RegisterDeviceCallbackImpl(device, inputKind, statusFilter, enumerationKind, context, callbackFunc, callbackToken);
	}

	HRESULT RegisterDeviceCallbackImpl(IGameInputDevice* device, GameInputKind inputKind, GameInputDeviceStatus statusFilter, GameInputEnumerationKind enumerationKind, void* context, versioned::DeviceCallback callbackFunc, GameInputCallbackToken* callbackToken) noexcept
	{
		LOG_FUNCTION_CALL;

		if (callbackToken != nullptr)
			*callbackToken = 0;
		if (!callbackFunc)
			return E_POINTER;

		if ((inputKind & GameInputKindGamepad) != 0 && (statusFilter & GameInputDeviceConnected) != 0)
		{
			if (_multi && device != nullptr && !FindBinding(device))
				return GAMEINPUT_E_DEVICE_NOT_FOUND;
			if (!_multi)
			{
				const auto token = _nextCallbackToken.fetch_add(1);
				if (callbackToken != nullptr)
					*callbackToken = token;
				// Preserve the original single virtual device, even without hardware.
				// The callback borrows the device; a client retaining it must AddRef.
				callbackFunc(token, context, &_legacy.device, TimestampMicroseconds(), GameInputDeviceConnected, GameInputDeviceConnected);
				return S_OK;
			}
			if (enumerationKind != GameInputNoEnumeration &&
				enumerationKind != GameInputBlockingEnumeration &&
				enumerationKind != GameInputAsyncEnumeration)
				return E_INVALIDARG;
			if (!callbackToken) return E_POINTER;
			DispatchOnExit dispatch{_backend};
			GameInputCallbackToken token = 0;
			const bool enumerate = enumerationKind != GameInputNoEnumeration;
			std::array<bool, XUSER_MAX_COUNT> connected{};
			std::array<uint64_t, XUSER_MAX_COUNT> timestamps{};
			{
				std::lock_guard<std::mutex> lock(_backend.ioMutex);
				// Establish a baseline before registering. Existing subscribers
				// see any transitions observed during this scan, the new one
				// receives only its requested initial snapshot or later changes.
				for (unsigned i = 0; i < _fixed.size(); ++i)
				{
					if (!device || device == &_fixed[i]->device)
					{
						_backend.Poll(static_cast<int>(i));
						connected[i] = _backend.slots.Get(static_cast<int>(i))->topology.Current()
							== hotplug::Presence::Present;
						if (connected[i]) timestamps[i] = TimestampMicroseconds();
					}
				}
				const HRESULT registered = _backend.callbacks.Register(device, context, callbackFunc, token, enumerate);
				if (FAILED(registered)) return registered;
				*callbackToken = token;
			}
			if (enumerate)
			{
				// Initial snapshot on this thread. Newly queued transitions
				// cannot overtake it even with concurrent or reentrant polling.
				for (unsigned i = 0; i < _fixed.size(); ++i)
					if (connected[i])
						_backend.callbacks.Invoke(token, &_fixed[i]->device, timestamps[i],
							GameInputDeviceConnected, GameInputDeviceNoStatus);
				_backend.callbacks.FinishInitial(token);
			}
			if (!_monitor.Wake())
				LOG_SAFE(AixLog::Severity::warning, "idle monitor unavailable; call-driven notifications remain active");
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
		_backend.callbacks.Stop(callbackToken);
		if (_multi) _monitor.Wake();
	}

	bool STDMETHODCALLTYPE UnregisterCallback(GameInputCallbackToken callbackToken, uint64_t timeoutInMicroseconds) noexcept override
	{
		LOG_FUNCTION_CALL;
		const bool removed = _backend.callbacks.Unregister(callbackToken, timeoutInMicroseconds);
		if (_multi) _monitor.Wake();
		return removed;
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
		if (!device)
			return E_POINTER;
		*device = nullptr;
		if (!value)
			return E_POINTER;
		if (!_multi)
			return E_NOTIMPL;
		for (auto* binding : _fixed)
		{
			const auto* info = binding->device.GetDeviceInfo();
			if (std::memcmp(value, &info->deviceId, sizeof(*value)) == 0)
			{
				*device = &binding->device;
				(*device)->AddRef();
				return S_OK;
			}
		}
		return GAMEINPUT_E_DEVICE_NOT_FOUND;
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

HRESULT versioned::Input::GetCurrentReading(gi1::GameInputKind kind, gi1::IGameInputDevice* device, gi1::IGameInputReading** reading) noexcept
{
    if (!reading) return E_POINTER;
    *reading = nullptr;
    Ref<::IGameInputDevice> filter;
    if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    Ref<::IGameInputReading> result;
    const auto hr = static_cast<GameInputEngine&>(owner_).ModernReading(ReadingDirection::Current, nullptr,
        static_cast<::GameInputKind>(kind), filter.ptr, &result.ptr);
    return Transfer(hr, result, reading);
}

HRESULT versioned::Input::GetNextReading(gi1::IGameInputReading* reference, gi1::GameInputKind kind, gi1::IGameInputDevice* device, gi1::IGameInputReading** reading) noexcept
{
    if (!reading) return E_POINTER;
    *reading = nullptr;
    if (!reference) return E_POINTER;
    Ref<::IGameInputReading> old;
    if (FAILED(As(reference, &old.ptr))) return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
    Ref<::IGameInputDevice> filter;
    if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    Ref<::IGameInputReading> result;
    const auto hr = static_cast<GameInputEngine&>(owner_).ModernReading(ReadingDirection::Next, old.ptr,
        static_cast<::GameInputKind>(kind), filter.ptr, &result.ptr);
    return Transfer(hr, result, reading);
}

HRESULT versioned::Input::GetPreviousReading(gi1::IGameInputReading* reference, gi1::GameInputKind kind, gi1::IGameInputDevice* device, gi1::IGameInputReading** reading) noexcept
{
    if (!reading) return E_POINTER;
    *reading = nullptr;
    if (!reference) return E_POINTER;
    Ref<::IGameInputReading> old;
    if (FAILED(As(reference, &old.ptr))) return GAMEINPUT_E_REFERENCE_READING_TOO_OLD;
    Ref<::IGameInputDevice> filter;
    if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    Ref<::IGameInputReading> result;
    const auto hr = static_cast<GameInputEngine&>(owner_).ModernReading(ReadingDirection::Previous, old.ptr,
        static_cast<::GameInputKind>(kind), filter.ptr, &result.ptr);
    return Transfer(hr, result, reading);
}

HRESULT versioned::Input::RegisterReadingCallback(gi1::IGameInputDevice* device, gi1::GameInputKind kind, void* context,
    gi1::GameInputReadingCallback callback, gi1::GameInputCallbackToken* token) noexcept
{
    if (token) *token = 0;
    if (!callback || !token) return E_POINTER;
    Ref<::IGameInputDevice> filter;
    if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    return static_cast<GameInputEngine&>(owner_).RegisterReadingCallbackImpl(filter.ptr,
        static_cast<::GameInputKind>(kind), context, ReadingCallback(callback), token);
}

HRESULT versioned::Input::RegisterDeviceCallback(gi1::IGameInputDevice* device, gi1::GameInputKind kind,
    gi1::GameInputDeviceStatus status, gi1::GameInputEnumerationKind enumeration, void* context,
    gi1::GameInputDeviceCallback callback, gi1::GameInputCallbackToken* token) noexcept
{
    if (token) *token = 0;
    if (!callback) return E_POINTER;
    if (enumeration != gi1::GameInputNoEnumeration && enumeration != gi1::GameInputAsyncEnumeration &&
        enumeration != gi1::GameInputBlockingEnumeration) return E_INVALIDARG;
    if (!(kind & gi1::GameInputKindGamepad) || !(status & gi1::GameInputDeviceConnected)) return E_NOTIMPL;
    Ref<::IGameInputDevice> filter;
    if (FAILED(DeviceArg(device, filter))) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    if (legacyDevice_ && filter.ptr && filter.ptr != legacyDevice_) return GAMEINPUT_E_DEVICE_NOT_FOUND;
    // Legacy enumeration is deliberately one-shot, not an asynchronous subscription.
    if (legacyDevice_ && enumeration == gi1::GameInputNoEnumeration) return E_NOTIMPL;
    return static_cast<GameInputEngine&>(owner_).RegisterDeviceCallbackImpl(filter.ptr, GameInputKindGamepad,
        GameInputDeviceConnected, static_cast<GameInputEnumerationKind>(enumeration), context,
        DeviceCallback(callback), token);
}

// Export the undecorated GameInputCreate name on 32-bit Windows as well.
#if defined(_MSC_VER) && defined(_M_IX86)
#pragma comment(linker, "/EXPORT:GameInputCreate=_GameInputCreate@4")
#endif

extern "C" __declspec(dllexport) HRESULT __stdcall GameInputCreate(_COM_Outptr_ IGameInput** gameInput)
{
	LOG_FUNCTION_CALL;

	if (gameInput == nullptr)
		return E_POINTER;
	*gameInput = nullptr;

	// Keep the default compatible with games expecting one virtual controller.
	// Opt in before the first GameInputCreate call; restart to change modes.
	static const bool multi = configuration::Effective().multi;

	// The singleton keeps an internal anchor; it is not deleted by the last client Release.
	// Autonomous monitoring is opt-in and pins this DLL for the entire process.
	// An ordinary FreeLibrary must never unmap a running worker. Allocate a
	// process-lifetime instance so CRT DLL teardown cannot join it under the
	// loader lock. The default call-driven singleton remains unloadable.
	static GameInputEngine* autonomous = []() noexcept -> GameInputEngine* {
		if (!multi || !configuration::Effective().hotplug) return nullptr;
		GameInputEngine* instance = nullptr;
		try { instance = new GameInputEngine(true, XInputGetState, XInputSetState, GetTickCount64, true, configuration::Effective().interval); }
		catch (...) { return nullptr; }
		static int moduleAnchor;
		HMODULE module = nullptr;
		if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
			reinterpret_cast<LPCWSTR>(&moduleAnchor), &module))
		{
			delete instance; // no worker has been started
			LOG_SAFE(AixLog::Severity::warning, "DLL pin failed; autonomous hotplug disabled");
			return nullptr;
		}
		LOG_SAFE(AixLog::Severity::info, "autonomous hotplug enabled; DLL pinned until process exit");
		return instance;
	}();
	try
	{
		GameInputEngine* instance = autonomous;
		if (!instance)
		{
			static GameInputEngine gameInputSingleton{ multi };
			instance = &gameInputSingleton;
		}
		// Each successful factory call transfers one client-owned reference.
		instance->AddRef();
		*gameInput = instance;
		return S_OK;
	}
	catch (const std::bad_alloc&) { return E_OUTOFMEMORY; }
	catch (...) { return E_FAIL; }
}
