// Deterministic production engine with mock XInput, exercising both views.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <cstdio>

namespace
{
    DWORD packet = 0;
    bool connected = true;
    XINPUT_VIBRATION last{};
    unsigned writes = 0;
    DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* state)
    {
        if (slot != 0 || !connected) return ERROR_DEVICE_NOT_CONNECTED;
        *state = {};
        state->dwPacketNumber = ++packet;
        state->Gamepad.wButtons = (packet & 1) ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_B;
        state->Gamepad.bLeftTrigger = 255;
        return ERROR_SUCCESS;
    }
    DWORD WINAPI Output(DWORD slot, XINPUT_VIBRATION* value)
    { assert(slot == 0); last = *value; ++writes; return ERROR_SUCCESS; }
    struct Events { gi1::IGameInputDevice* device = nullptr; unsigned count = 0; };
    void CALLBACK Enumerate(gi1::GameInputCallbackToken, void* ctx, gi1::IGameInputDevice* device,
        uint64_t, gi1::GameInputDeviceStatus current, gi1::GameInputDeviceStatus)
    {
        auto& events = *static_cast<Events*>(ctx);
        if (!events.device)
        {
            assert(current == gi1::GameInputDeviceConnected);
            device->AddRef();
            events.device = device;
        }
        assert(device == events.device);
        ++events.count;
    }
    void Test(bool multi)
    {
        connected = true;
        GameInputEngine engine(multi, Poll, Output);
        versioned::Ref<gi1::IGameInput> input;
        assert(versioned::As(&engine, &input.ptr) == S_OK);
        Events events;
        gi1::GameInputCallbackToken token = 0;
        assert(input.ptr->RegisterDeviceCallback(nullptr, gi1::GameInputKindGamepad, gi1::GameInputDeviceConnected,
            gi1::GameInputBlockingEnumeration, &events, Enumerate, &token) == S_OK && token && events.count == 1);
        const gi1::GameInputDeviceInfo* info = nullptr;
        assert(events.device->GetDeviceInfo(&info) == S_OK && info->gamepadInfo);
        versioned::Ref<gi1::IGameInputDevice> found;
        assert(input.ptr->FindDeviceFromId(&info->deviceId, &found.ptr) == S_OK && found.ptr == events.device);
        versioned::Ref<gi1::IGameInputReading> reading;
        assert(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, nullptr, &reading.ptr) == S_OK);
        gi1::GameInputGamepadState state{};
        assert(reading.ptr->GetGamepadState(&state) && state.leftTrigger == 1.0f);
        assert(state.buttons == gi1::GameInputGamepadA || state.buttons == gi1::GameInputGamepadB);
        versioned::Ref<::IGameInputReading> legacy;
        assert(versioned::As(reading.ptr, &legacy.ptr) == S_OK);
        {
            ::GameInputGamepadState same{};
            assert(legacy.ptr->GetGamepadState(&same) && static_cast<unsigned>(same.buttons) == static_cast<unsigned>(state.buttons));
        }
        versioned::Ref<gi1::IGameInputReading> next;
        assert(input.ptr->GetNextReading(reading.ptr, gi1::GameInputKindGamepad, events.device, &next.ptr) == S_OK);
        assert(next.ptr != reading.ptr && next.ptr->GetTimestamp() >= reading.ptr->GetTimestamp());
        versioned::Ref<gi1::IGameInputReading> previous;
        assert(input.ptr->GetPreviousReading(next.ptr, gi1::GameInputKindGamepad, events.device, &previous.ptr) == S_OK && previous.ptr == reading.ptr);
        gi1::GameInputGamepadState unchanged{};
        assert(reading.ptr->GetGamepadState(&unchanged) && unchanged.buttons == state.buttons);
        versioned::Ref<gi1::IGameInputDevice> owner;
        reading.ptr->GetDevice(&owner.ptr);
        assert(owner.ptr == events.device);
        const gi1::GameInputRumbleParams vibration{1, 0, 0, 0};
        unsigned initial = writes;
        events.device->SetRumbleState(&vibration);
        assert(writes == initial + 1 && last.wLeftMotorSpeed == 65535 && !last.wRightMotorSpeed);
        events.device->SetRumbleState(nullptr);
        assert(writes == initial + 2 && !last.wLeftMotorSpeed && !last.wRightMotorSpeed);
        if (multi)
        {
            connected = false;
            assert(events.device->GetDeviceStatus() == gi1::GameInputDeviceNoStatus && events.count == 2);
            connected = true;
            assert(events.device->GetDeviceStatus() == gi1::GameInputDeviceConnected && events.count == 3);
            input.ptr->StopCallback(token);
            assert(input.ptr->UnregisterCallback(token));
            connected = false;
            events.device->GetDeviceStatus();
            assert(events.count == 3);
        }
        events.device->Release();
    }
}
int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    Test(false);
    Test(true);
    std::puts("v1 simulated gamepad reading, v0 snapshot conversion, rumble, typed hotplug and cancellation passed.");
}
