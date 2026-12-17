// Compile the actual implementation into this test executable; no mock exports
// or injection hooks are added to the distributed DLL.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <cstdio>
#include <thread>

namespace
{
    bool online[4] = {true, true, true, true};
    XINPUT_STATE physical[4] = {};
    XINPUT_VIBRATION motors[4] = {};
    unsigned outputCalls[4] = {};
    unsigned pollCalls[4] = {};
    DWORD injectedError[4] = {};
    ULONGLONG fakeTick = 1000;
    ULONGLONG WINAPI MockTick() { return fakeTick; }

    DWORD WINAPI MockPoll(DWORD slot, XINPUT_STATE* state)
    {
        assert(slot < 4);
        ++pollCalls[slot];
        if (injectedError[slot]) return injectedError[slot];
        if (!online[slot]) return ERROR_DEVICE_NOT_CONNECTED;
        *state = physical[slot];
        return ERROR_SUCCESS;
    }
    DWORD WINAPI MockOutput(DWORD slot, XINPUT_VIBRATION* value)
    {
        assert(slot < 4 && online[slot]);
        motors[slot] = *value;
        ++outputCalls[slot];
        return ERROR_SUCCESS;
    }

    struct Inventory
    {
        IGameInputDevice* devices[4] = {};
        unsigned count = 0;
        GameInputCallbackToken token = 0;
    };
    void CALLBACK Enumerated(GameInputCallbackToken token, void* context,
        IGameInputDevice* device, uint64_t, GameInputDeviceStatus current,
        GameInputDeviceStatus)
    {
        auto& inv = *static_cast<Inventory*>(context);
        assert(inv.count < 4 && (current & GameInputDeviceConnected));
        inv.devices[inv.count++] = device;
        inv.token = token;
        // Reentrant device call must not deadlock during enumeration.
        assert(device->GetDeviceStatus() == GameInputDeviceConnected);
    }
    Inventory Enumerate(IGameInput& input, IGameInputDevice* filter = nullptr,
        GameInputEnumerationKind kind = GameInputBlockingEnumeration)
    {
        Inventory inv;
        GameInputCallbackToken token = 0;
        assert(SUCCEEDED(input.RegisterDeviceCallback(filter, GameInputKindGamepad,
            GameInputDeviceConnected, kind, &inv, Enumerated, &token)));
        assert(token != 0 && (!inv.count || inv.token == token));
        input.StopCallback(token);
        input.UnregisterCallback(token, 1000000); // legacy still returns false
        return inv;
    }
}

int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    for (unsigned i = 0; i < 4; ++i)
    {
        physical[i].dwPacketNumber = 7;
        physical[i].Gamepad.wButtons = static_cast<WORD>(XINPUT_GAMEPAD_A << i);
        physical[i].Gamepad.sThumbLX = static_cast<SHORT>((i + 1) * 4000);
    }
    // Existing single-device mode remains available even without hardware.
    GameInputEngine legacy(false, MockPoll, MockOutput);
    const auto single = Enumerate(legacy);
    assert(single.count == 1);
    IGameInputReading* legacyReading = nullptr;
    assert(SUCCEEDED(legacy.GetCurrentReading(GameInputKindGamepad, single.devices[0], &legacyReading)));
    GameInputGamepadState state{};
    assert(legacyReading->GetGamepadState(&state) && state.buttons == GameInputGamepadA);

    GameInputEngine multi(true, MockPoll, MockOutput, MockTick);
    const auto devices = Enumerate(multi);
    assert(devices.count == 4);
    assert(Enumerate(multi, nullptr, GameInputNoEnumeration).count == 0);
    assert(Enumerate(multi, devices.devices[2]).count == 1);
    IGameInputReading* readings[4] = {};
    for (unsigned i = 0; i < 4; ++i)
    {
        auto* device = devices.devices[i];
        const auto* info = device->GetDeviceInfo();
        for (unsigned j = 0; j < i; ++j)
        {
            assert(device != devices.devices[j]);
            assert(std::memcmp(&info->deviceId, &devices.devices[j]->GetDeviceInfo()->deviceId,
                sizeof(info->deviceId)) != 0);
        }
        IGameInputDevice* found = nullptr;
        assert(SUCCEEDED(multi.FindDeviceFromId(&info->deviceId, &found)) && found == device);
        assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, device, &readings[i])));
        for (unsigned j = 0; j < i; ++j) assert(readings[i] != readings[j]);
        IGameInputDevice* owner = nullptr;
        readings[i]->GetDevice(&owner);
        assert(owner == device);
        assert(readings[i]->GetGamepadState(&state));
        assert(state.leftThumbstickX == input_math::NormalizeAxis(physical[i].Gamepad.sThumbLX));
        assert(readings[i]->GetSequenceNumber(GameInputKindGamepad) == 1);
        IGameInputReading* next = nullptr;
        assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, device, &next)));
        assert(next == readings[i]); // same sample, same reference-counted object
        next->Release();
        assert(multi.GetNextReading(readings[i], GameInputKindGamepad, device, &next) == GAMEINPUT_E_READING_NOT_FOUND);
        assert(next == nullptr);
        void* queried = nullptr;
        assert(SUCCEEDED(readings[i]->QueryInterface(__uuidof(IGameInputReading), &queried)));
        assert(queried == readings[i]);
        static_cast<IGameInputReading*>(queried)->Release();
        owner->Release();
        found->Release();
        GameInputRumbleParams vibration{};
        vibration.lowFrequency = static_cast<float>(i + 1) / 4.0f;
        device->SetRumbleState(&vibration);
        assert(outputCalls[i] == 1);
        assert(motors[i].wLeftMotorSpeed == input_math::MotorSpeed(vibration.lowFrequency, 0));
        assert(motors[i].wRightMotorSpeed == 0);
    }
    IGameInputReading* latest = nullptr;
    assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &latest)));
    assert(latest == readings[3]); // initial scan order
    physical[2].dwPacketNumber++;
    physical[2].Gamepad.sThumbLX = -12000;
    IGameInputReading* changed = nullptr;
    assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &changed)));
    assert(changed != readings[2]);
    assert(changed->GetGamepadState(&state) && state.leftThumbstickX == input_math::NormalizeAxis(-12000));
    assert(changed->GetSequenceNumber(GameInputKindGamepad) == 2);
    assert(readings[2]->GetGamepadState(&state) && state.leftThumbstickX == input_math::NormalizeAxis(12000));
    assert(readings[2]->GetSequenceNumber(GameInputKindGamepad) == 1);
    assert(changed->GetTimestamp() >= readings[2]->GetTimestamp());
    IGameInputReading* next = nullptr;
    assert(SUCCEEDED(multi.GetNextReading(latest, GameInputKindGamepad, nullptr, &next)));
    assert(next == changed);
    next->Release();
    // Two consumers with the same reference must not steal readings from each other.
    assert(SUCCEEDED(multi.GetNextReading(latest, GameInputKindGamepad, nullptr, &next)));
    assert(next == changed);
    next->Release();
    assert(multi.GetNextReading(changed, GameInputKindGamepad, nullptr, &next) == GAMEINPUT_E_READING_NOT_FOUND);
    assert(next == nullptr);
    assert(multi.GetNextReading(nullptr, GameInputKindGamepad, nullptr, &next) == E_POINTER);
    assert(multi.GetNextReading(legacyReading, GameInputKindGamepad, nullptr, &next) == GAMEINPUT_E_REFERENCE_READING_TOO_OLD);
    assert(multi.GetCurrentReading(GameInputKindKeyboard, nullptr, &next) == GAMEINPUT_E_READING_NOT_FOUND);
    // Simultaneous changes are traversed in deterministic observation order.
    ++physical[0].dwPacketNumber;
    ++physical[3].dwPacketNumber;
    IGameInputReading* newest = nullptr;
    assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &newest)));
    IGameInputDevice* selected = nullptr;
    newest->GetDevice(&selected);
    assert(selected == devices.devices[3]);
    selected->Release();
    assert(SUCCEEDED(multi.GetNextReading(changed, GameInputKindGamepad, nullptr, &next)));
    next->GetDevice(&selected);
    assert(selected == devices.devices[0]);
    selected->Release();
    IGameInputReading* following = nullptr;
    assert(SUCCEEDED(multi.GetNextReading(next, GameInputKindGamepad, nullptr, &following)));
    assert(following == newest);
    following->Release();
    next->Release();
    // Concurrent callers reuse the same immutable latest snapshot safely.
    std::thread readers[4];
    for (auto& worker : readers)
        worker = std::thread([&] {
            for (unsigned i = 0; i < 100; ++i)
            {
                IGameInputReading* current = nullptr;
                assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &current)));
                assert(current == newest);
                GameInputGamepadState sample{};
                assert(current->GetGamepadState(&sample));
                current->Release();
            }
        });
    for (auto& worker : readers) worker.join();
    online[1] = false;
    IGameInputReading* absent = nullptr;
    assert(multi.GetCurrentReading(GameInputKindGamepad, devices.devices[1], &absent) == GAMEINPUT_E_DEVICE_DISCONNECTED);
    assert(absent == nullptr);
    assert(readings[1]->GetGamepadState(&state)); // old snapshot remains valid
    assert(devices.devices[1]->GetDeviceStatus() == GameInputDeviceNoStatus);
    devices.devices[1]->SetRumbleState(nullptr);
    assert(outputCalls[1] == 1);
    assert(Enumerate(multi).count == 3);
    assert(Enumerate(multi, devices.devices[1]).count == 0);
    online[1] = true;
    const auto again = Enumerate(multi);
    assert(again.count == 4 && again.devices[1] == devices.devices[1]);
    IGameInputReading* reconnected = nullptr;
    assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, devices.devices[1], &reconnected)));
    assert(reconnected != readings[1] && reconnected->GetSequenceNumber(GameInputKindGamepad) == 2);
    assert(readings[1]->GetSequenceNumber(GameInputKindGamepad) == 1);
    reconnected->Release();
    devices.devices[2]->SetRumbleState(nullptr);
    assert(outputCalls[2] == 2 && motors[2].wLeftMotorSpeed == 0 && motors[2].wRightMotorSpeed == 0);
    assert(outputCalls[0] == 1 && outputCalls[1] == 1 && outputCalls[3] == 1);
    assert(motors[0].wLeftMotorSpeed != 0 && motors[3].wLeftMotorSpeed != 0);
    IGameInputReading* invalid = readings[0];
    assert(multi.GetCurrentReading(GameInputKindGamepad, single.devices[0], &invalid) == GAMEINPUT_E_DEVICE_NOT_FOUND);
    assert(!invalid);
    APP_LOCAL_DEVICE_ID unknown{};
    IGameInputDevice* found = devices.devices[0];
    assert(multi.FindDeviceFromId(&unknown, &found) == GAMEINPUT_E_DEVICE_NOT_FOUND && !found);
    // A held snapshot is still readable after eviction, but no longer
    // necessarily usable as a stream reference.
    for (unsigned i = 0; i < 80; ++i)
    {
        ++physical[2].dwPacketNumber;
        IGameInputReading* sample = nullptr;
        assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, devices.devices[2], &sample)));
        sample->Release();
    }
    assert(readings[2]->GetGamepadState(&state));
    assert(multi.GetNextReading(readings[2], GameInputKindGamepad, nullptr, &next) == GAMEINPUT_E_REFERENCE_READING_TOO_OLD);
    assert(next == nullptr);
    for (auto& connected : online) connected = false;
    assert(Enumerate(multi).count == 0);
    assert(Enumerate(legacy).count == 1);
    assert(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &next) == GAMEINPUT_E_READING_NOT_FOUND);
    assert(next == nullptr);
    for (auto* reading : readings) reading->Release();
    latest->Release();
    changed->Release();
    newest->Release();
    legacyReading->Release();
    // Deterministic polling budget: no real sleeps or timing assumptions.
    online[0] = true;
    GameInputEngine optimized(true, MockPoll, MockOutput, MockTick);
    const auto only = Enumerate(optimized);
    assert(only.count == 1);
    IGameInputReading* quiet = nullptr;
    assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &quiet)));
    unsigned before[4]{};
    for (unsigned i = 0; i < 4; ++i) before[i] = pollCalls[i];
    for (unsigned i = 0; i < 200; ++i)
    {
        IGameInputReading* reading = nullptr;
        assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &reading)));
        reading->Release();
        assert(optimized.GetNextReading(quiet, GameInputKindGamepad, nullptr, &reading) == GAMEINPUT_E_READING_NOT_FOUND);
        assert(!reading);
    }
    assert(pollCalls[0] == before[0] + 400);
    for (unsigned i = 1; i < 4; ++i) assert(pollCalls[i] == before[i]);
    online[1] = true;
    fakeTick += 99;
    assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &next)));
    assert(next == quiet);
    next->Release();
    ++fakeTick;
    assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &next)));
    assert(next != quiet);
    next->Release();
    assert(pollCalls[1] == before[1] + 1);
    // Explicit lookup/read bypasses the empty-slot cooldown.
    online[2] = true;
    const auto more = Enumerate(optimized);
    assert(more.count == 3);
    online[2] = false;
    assert(optimized.GetCurrentReading(GameInputKindGamepad, more.devices[2], &next) == GAMEINPUT_E_DEVICE_DISCONNECTED);
    online[2] = true;
    assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, more.devices[2], &next)));
    next->Release();
    // Unexpected backend errors are not mistaken for unplugging. Healthy
    // slots remain usable and an explicitly failed slot reports its error.
    injectedError[2] = ERROR_GEN_FAILURE;
    assert(optimized.GetCurrentReading(GameInputKindGamepad, more.devices[2], &next) == HRESULT_FROM_WIN32(ERROR_GEN_FAILURE));
    assert(!next);
    assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &next)));
    next->Release();
    injectedError[2] = 0;
    // The quiet reference remains cached, but global traversal must report
    // the lost history. A filtered stream on the quiet slot is unaffected.
    for (unsigned i = 0; i < 80; ++i)
    {
        ++physical[1].dwPacketNumber;
        assert(SUCCEEDED(optimized.GetCurrentReading(GameInputKindGamepad, more.devices[1], &next)));
        next->Release();
    }
    assert(quiet->GetGamepadState(&state));
    assert(optimized.GetNextReading(quiet, GameInputKindGamepad, nullptr, &next) == GAMEINPUT_E_REFERENCE_READING_TOO_OLD);
    assert(!next);
    assert(optimized.GetNextReading(quiet, GameInputKindGamepad, only.devices[0], &next) == GAMEINPUT_E_READING_NOT_FOUND);
    assert(!next);
    quiet->Release();
    online[0] = online[1] = online[2] = false;
    injectedError[0] = ERROR_ACCESS_DENIED;
    assert(optimized.GetCurrentReading(GameInputKindGamepad, nullptr, &next) == E_ACCESSDENIED);
    assert(!next);
    injectedError[0] = 0;
    std::puts("Legacy and multidevice API, immutable snapshots, ordered reads, reconnect, concurrent readers, empty-slot budget and history expiry passed");
}
