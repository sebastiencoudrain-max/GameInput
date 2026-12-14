// Compile the actual implementation into this test executable; no mock exports
// or injection hooks are added to the distributed DLL.
#include "../dllmain.cpp"
#include <cassert>
#include <cstdio>

namespace
{
    bool online[4] = {true, true, true, true};
    XINPUT_STATE physical[4] = {};
    XINPUT_VIBRATION motors[4] = {};
    unsigned outputCalls[4] = {};

    DWORD WINAPI MockPoll(DWORD slot, XINPUT_STATE* state)
    {
        assert(slot < 4);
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
    GameInput legacy(false, MockPoll, MockOutput);
    const auto single = Enumerate(legacy);
    assert(single.count == 1);
    IGameInputReading* legacyReading = nullptr;
    assert(SUCCEEDED(legacy.GetCurrentReading(GameInputKindGamepad, single.devices[0], &legacyReading)));
    GameInputGamepadState state{};
    assert(legacyReading->GetGamepadState(&state) && state.buttons == GameInputGamepadA);

    GameInput multi(true, MockPoll, MockOutput);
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
        assert(SUCCEEDED(multi.GetNextReading(readings[i], GameInputKindGamepad, device, &next)));
        assert(next == readings[i]);
        assert(multi.GetNextReading(readings[i], GameInputKindGamepad, device, &next) == GAMEINPUT_E_READING_NOT_FOUND);
        assert(next == nullptr);
        GameInputRumbleParams vibration{};
        vibration.lowFrequency = static_cast<float>(i + 1) / 4.0f;
        device->SetRumbleState(&vibration);
        assert(outputCalls[i] == 1);
        assert(motors[i].wLeftMotorSpeed == input_math::MotorSpeed(vibration.lowFrequency, 0));
        assert(motors[i].wRightMotorSpeed == 0);
    }
    physical[2].dwPacketNumber++;
    physical[2].Gamepad.sThumbLX = -12000;
    assert(readings[2]->GetGamepadState(&state));
    assert(readings[2]->GetSequenceNumber(GameInputKindGamepad) == 2);
    for (unsigned i : {0u, 1u, 3u})
    {
        assert(readings[i]->GetGamepadState(&state));
        assert(readings[i]->GetSequenceNumber(GameInputKindGamepad) == 1);
    }
    online[1] = false;
    assert(!readings[1]->GetGamepadState(&state));
    assert(devices.devices[1]->GetDeviceStatus() == GameInputDeviceNoStatus);
    devices.devices[1]->SetRumbleState(nullptr);
    assert(outputCalls[1] == 1);
    assert(Enumerate(multi).count == 3);
    assert(Enumerate(multi, devices.devices[1]).count == 0);
    online[1] = true;
    const auto again = Enumerate(multi);
    assert(again.count == 4 && again.devices[1] == devices.devices[1]);
    assert(readings[1]->GetGamepadState(&state));
    assert(readings[1]->GetSequenceNumber(GameInputKindGamepad) == 2);
    devices.devices[2]->SetRumbleState(nullptr);
    assert(outputCalls[2] == 2 && motors[2].wLeftMotorSpeed == 0 && motors[2].wRightMotorSpeed == 0);
    assert(outputCalls[0] == 1 && outputCalls[1] == 1 && outputCalls[3] == 1);
    assert(motors[0].wLeftMotorSpeed != 0 && motors[3].wLeftMotorSpeed != 0);
    IGameInputReading* invalid = readings[0];
    assert(multi.GetCurrentReading(GameInputKindGamepad, single.devices[0], &invalid) == E_NOTIMPL);
    assert(!invalid);
    APP_LOCAL_DEVICE_ID unknown{};
    IGameInputDevice* found = devices.devices[0];
    assert(multi.FindDeviceFromId(&unknown, &found) == GAMEINPUT_E_DEVICE_NOT_FOUND && !found);
    for (auto& connected : online) connected = false;
    assert(Enumerate(multi).count == 0);
    assert(Enumerate(legacy).count == 1);
    std::puts("Legacy and four-device GameInput enumeration, IDs, readings, routing and reconnect tests passed");
}
