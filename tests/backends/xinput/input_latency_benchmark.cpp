// Optimized synthetic API service-time benchmark. Not a hardware input-lag test.
// Compiles the production implementation into the benchmark; no DLL test exports.
#include "../../../backends/xinput/integration/dllmain.cpp"
#include "../../../tools/test_center/latency_metrics.h"
#include <cassert>
#include <cstdio>

namespace
{
    XINPUT_STATE states[4]{};
    bool online[4] = {true, true, true, true};
    volatile DWORD observedPacket = 0;
    unsigned pollCalls[4]{};
    __declspec(noinline) DWORD WINAPI BenchPoll(DWORD slot, XINPUT_STATE* state)
    {
        if (slot >= 4) return ERROR_BAD_ARGUMENTS;
        ++pollCalls[slot];
        if (!online[slot]) return ERROR_DEVICE_NOT_CONNECTED;
        *state = states[slot];
        return ERROR_SUCCESS;
    }
    DWORD WINAPI NoOutput(DWORD, XINPUT_VIBRATION*)
    {
        assert(false && "benchmark must not vibrate");
        return ERROR_GEN_FAILURE;
    }
    struct Inventory { IGameInputDevice* first = nullptr; };
    void CALLBACK Enumerated(GameInputCallbackToken, void* context, IGameInputDevice* device,
        uint64_t, GameInputDeviceStatus, GameInputDeviceStatus)
    {
        auto& inv = *static_cast<Inventory*>(context);
        if (!inv.first) inv.first = device;
    }
    IGameInputDevice* First(GameInputEngine& input)
    {
        Inventory inv;
        GameInputCallbackToken token = 0;
        assert(SUCCEEDED(input.RegisterDeviceCallback(nullptr, GameInputKindGamepad,
            GameInputDeviceConnected, GameInputBlockingEnumeration, &inv, Enumerated, &token)));
        assert(inv.first);
        input.StopCallback(token);
        input.UnregisterCallback(token, 1000000);
        return inv.first;
    }
    constexpr unsigned Samples = 20000;
    template<class Operation>
    void Bench(const char* label, Operation operation)
    {
        latency::Measurements measured;
        assert(latency::Measure(Samples, operation, [] { return false; }, measured));
        assert(measured.success.size() == Samples && measured.unsuccessful.empty());
        latency::Print(label, measured);
    }
    bool Read(GameInputEngine& input, IGameInputDevice* device, bool verifyChanged)
    {
        IGameInputReading* reading = nullptr;
        if (FAILED(input.GetCurrentReading(GameInputKindGamepad, device, &reading)) || !reading)
            return false;
        GameInputGamepadState state{};
        const bool available = reading->GetGamepadState(&state);
        const auto sequence = reading->GetSequenceNumber(GameInputKindGamepad);
        const auto timestamp = reading->GetTimestamp();
        reading->Release();
        return available && sequence > 0 && timestamp > 0 &&
            (!verifyChanged || state.buttons == ((states[0].Gamepad.wButtons & XINPUT_GAMEPAD_A)
                ? GameInputGamepadA : GameInputGamepadNone));
    }
}

int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    const auto summary = latency::Summarize({1, 2, 3, 4, 5});
    assert(summary.mean == 3 && summary.p50 == 3 && summary.p95 == 5 && summary.p99 == 5 && summary.maximum == 5);
    assert(latency::Summarize({}).mean == 0);
    std::puts("Synthetic service-time benchmark; QPC microseconds, optimized build, 128 warmup calls.");
    std::puts("No physical input, driver, Bluetooth/USB or display latency. No hard timing gate on shared CI runners.");
    Bench("Timer harness / empty operation", [] { return true; });
    Bench("Direct simulated XInput (one slot)", [] {
        XINPUT_STATE state{};
        const auto result = BenchPoll(0, &state);
        observedPacket = state.dwPacketNumber;
        return result == ERROR_SUCCESS;
    });
    GameInputEngine legacy(false, BenchPoll, NoOutput);
    auto* legacyDevice = First(legacy);
    Bench("Legacy filtered, unchanged packet", [&] { return Read(legacy, legacyDevice, false); });
    GameInputEngine multi(true, BenchPoll, NoOutput);
    auto* first = First(multi);
    Bench("Multi filtered, unchanged packet", [&] { return Read(multi, first, false); });
    Bench("Multi unfiltered, four connected, unchanged", [&] { return Read(multi, nullptr, false); });
    Bench("Multi filtered, changed packet", [&] {
        ++states[0].dwPacketNumber;
        states[0].Gamepad.wButtons ^= XINPUT_GAMEPAD_A;
        return Read(multi, first, true);
    });
    Bench("Multi unfiltered, four connected, changed slot 0", [&] {
        ++states[0].dwPacketNumber;
        states[0].Gamepad.wButtons ^= XINPUT_GAMEPAD_A;
        return Read(multi, nullptr, true);
    });
    IGameInputReading* reference = nullptr;
    assert(SUCCEEDED(multi.GetCurrentReading(GameInputKindGamepad, nullptr, &reference)));
    Bench("Multi unfiltered GetNextReading, changed slot 0", [&] {
        ++states[0].dwPacketNumber;
        states[0].Gamepad.wButtons ^= XINPUT_GAMEPAD_A;
        IGameInputReading* next = nullptr;
        if (FAILED(multi.GetNextReading(reference, GameInputKindGamepad, nullptr, &next)) || !next)
            return false;
        reference->Release();
        reference = next;
        GameInputGamepadState state{};
        return next->GetGamepadState(&state) &&
            state.buttons == ((states[0].Gamepad.wButtons & XINPUT_GAMEPAD_A) ? GameInputGamepadA : GameInputGamepadNone);
    });
    reference->Release();
    online[1] = online[2] = online[3] = false;
    const unsigned before[4] = {pollCalls[0], pollCalls[1], pollCalls[2], pollCalls[3]};
    Bench("Multi unfiltered, one connected, three unavailable", [&] { return Read(multi, nullptr, false); });
    std::printf("Poll calls including warmup: active=%u empty=%u/%u/%u\n",
        pollCalls[0] - before[0], pollCalls[1] - before[1],
        pollCalls[2] - before[2], pollCalls[3] - before[3]);
    std::puts("All synthetic benchmark correctness checks passed.");
}
