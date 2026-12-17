// Production implementation with test-only lifetime counters.
#define GAMEINPUT_SNAPSHOT_TEST
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>
#include <thread>
#include <cstdio>

namespace {
    DWORD packets[4]{};
    DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* state)
    {
        assert(slot < 4);
        // All backend calls are serialized by the actual production I/O mutex.
        *state = {};
        state->dwPacketNumber = ++packets[slot];
        state->Gamepad.wButtons = (packets[slot] & 1) ? XINPUT_GAMEPAD_A : 0;
        return ERROR_SUCCESS;
    }
    DWORD WINAPI Output(DWORD, XINPUT_VIBRATION*) { assert(false); return ERROR_GEN_FAILURE; }
}
int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    assert(liveSnapshots == 0);
    {
        GameInputEngine input(true, Poll, Output);
        IGameInputReading* held = nullptr;
        assert(SUCCEEDED(input.GetCurrentReading(GameInputKindGamepad, nullptr, &held)));
        GameInputGamepadState original{};
        assert(held->GetGamepadState(&original));
        const auto seq = held->GetSequenceNumber(GameInputKindGamepad);
        const auto timestamp = held->GetTimestamp();
        std::thread workers[4];
        for (auto& worker : workers)
            worker = std::thread([&] {
                for (unsigned i = 0; i < 50000; ++i)
                {
                    IGameInputReading* reading = nullptr;
                    assert(SUCCEEDED(input.GetCurrentReading(GameInputKindGamepad, nullptr, &reading)));
                    GameInputGamepadState state{};
                    assert(reading->GetGamepadState(&state));
                    assert(reading->GetSequenceNumber(GameInputKindGamepad) >= seq);
                    reading->Release();
                }
            });
        for (auto& worker : workers) worker.join();
        GameInputGamepadState still{};
        assert(held->GetGamepadState(&still) && still.buttons == original.buttons);
        assert(held->GetSequenceNumber(GameInputKindGamepad) == seq && held->GetTimestamp() == timestamp);
        assert(liveSnapshots <= 69); // 64 journal + 4 cache + 1 caller
        held->Release();
        assert(liveSnapshots <= 68);
    }
    assert(liveSnapshots == 0);
    // Repeated instance destruction must reclaim all internal snapshots.
    for (unsigned i = 0; i < 100; ++i)
    {
        { GameInputEngine input(true, Poll, Output);
          IGameInputReading* sample = nullptr;
          assert(SUCCEEDED(input.GetCurrentReading(GameInputKindGamepad, nullptr, &sample)));
          sample->Release(); }
        assert(liveSnapshots == 0);
    }
    std::puts("200000 concurrent acquisitions, retained sample, cache bounds and 100 teardown cycles passed.");
}
