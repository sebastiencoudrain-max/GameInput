// Exercise the real diagnostic cursor with the actual simulated GameInputEngine implementation.
#define wmain diagnostic_wmain
#include "../../../tools/test_center/gameinput_test.cpp"
#undef wmain
#include "../../../backends/xinput/integration/dllmain.cpp"
#include <cassert>

namespace
{
    bool online[4] = {true, true, true, true};
    XINPUT_STATE states[4]{};
    DWORD WINAPI DiagnosticPoll(DWORD slot, XINPUT_STATE* state)
    {
        assert(slot < 4);
        if (!online[slot]) return ERROR_DEVICE_NOT_CONNECTED;
        *state = states[slot];
        return ERROR_SUCCESS;
    }
    DWORD WINAPI DiagnosticOutput(DWORD, XINPUT_VIBRATION*)
    {
        assert(false && "read-only diagnostic must never send rumble");
        return ERROR_GEN_FAILURE;
    }
}

int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    GameInputEngine input(true, DiagnosticPoll, DiagnosticOutput);
    Inventory inventory;
    GameInputCallbackToken token = 0;
    assert(SUCCEEDED(input.RegisterDeviceCallback(nullptr, GameInputKindGamepad,
        GameInputDeviceConnected, GameInputBlockingEnumeration, &inventory, OnDevice, &token)));
    assert(inventory.count == 4);
    input.StopCallback(token);
    assert(input.UnregisterCallback(token, 1000000));
    StreamCursor cursor;
    assert(cursor.Advance(&input) == S_OK);
    assert(DeviceIndex(inventory, cursor.Current()) == 4);
    assert(cursor.Advance(&input) == GAMEINPUT_E_READING_NOT_FOUND);
    ++states[0].dwPacketNumber;
    states[0].Gamepad.wButtons = XINPUT_GAMEPAD_A;
    ++states[2].dwPacketNumber;
    assert(cursor.Advance(&input) == S_OK);
    assert(DeviceIndex(inventory, cursor.Current()) == 1);
    StreamStats stats;
    auto* csv = std::tmpfile();
    assert(csv);
    assert(StreamSample(inventory, cursor.Current(), 10, stats, csv));
    assert(stats.samples == 1 && stats.perDevice[0] == 1);
    std::rewind(csv);
    char row[256]{};
    assert(std::fgets(row, sizeof(row), csv));
    assert(std::strncmp(row, "10,1,2,", 7) == 0);
    std::fclose(csv);
    assert(cursor.Advance(&input) == S_OK);
    assert(DeviceIndex(inventory, cursor.Current()) == 3);
    assert(cursor.Advance(&input) == GAMEINPUT_E_READING_NOT_FOUND);
    // Expire the stream reference, then resume at the latest observation.
    for (unsigned i = 0; i < 80; ++i)
    {
        ++states[2].dwPacketNumber;
        IGameInputReading* reading = nullptr;
        assert(SUCCEEDED(input.GetCurrentReading(GameInputKindGamepad, nullptr, &reading)));
        reading->Release();
    }
    assert(cursor.Advance(&input) == GAMEINPUT_E_REFERENCE_READING_TOO_OLD);
    assert(!cursor.Current());
    assert(cursor.Advance(&input) == S_OK);
    assert(DeviceIndex(inventory, cursor.Current()) == 3);
    // Empty and legacy modes must be distinguished.
    for (auto& connected : online) connected = false;
    StreamCursor empty;
    assert(empty.Advance(&input) == GAMEINPUT_E_READING_NOT_FOUND);
    GameInputEngine legacy(false, DiagnosticPoll, DiagnosticOutput);
    assert(empty.Advance(&legacy) == E_NOTIMPL);
    std::puts("Diagnostic cursor, device attribution, CSV sample, expiration and legacy tests passed");
}
