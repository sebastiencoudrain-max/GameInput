// GameInput v0/v1 journal, callback ownership and cancellation regression.
#define GAMEINPUT_SNAPSHOT_TEST
#include "../dllmain.cpp"
#include <cstdlib>
#include <cstdio>
#include <thread>
#include <condition_variable>

// Always evaluate checks, including expressions with side effects, under NDEBUG.
#define CHECK(expression) do { if (!(expression)) { \
    std::fprintf(stderr, "journal check failed at %s:%d: %s\n", __FILE__, __LINE__, #expression); \
    std::abort(); } } while (false)

namespace {
DWORD packet = 1;
std::array<unsigned,4> probes{};
DWORD slot1Result = ERROR_DEVICE_NOT_CONNECTED;
bool online = true;
DWORD WINAPI Poll(DWORD slot, XINPUT_STATE* state)
{
    ++probes[slot];
    if (slot == 1 && slot1Result != ERROR_SUCCESS) return slot1Result;
    if ((slot != 0 && slot != 1) || !online) return ERROR_DEVICE_NOT_CONNECTED;
    *state = {};
    state->dwPacketNumber = packet;
    state->Gamepad.wButtons = (packet & 1) ? XINPUT_GAMEPAD_A : XINPUT_GAMEPAD_B;
    return ERROR_SUCCESS;
}
DWORD WINAPI Output(DWORD, XINPUT_VIBRATION*) { return ERROR_SUCCESS; }
ULONGLONG timeMs = 1000;
ULONGLONG WINAPI TestTick() { return timeMs; }

struct State
{
    gi1::IGameInput* input = nullptr;
    gi1::IGameInputReading* held = nullptr;
    unsigned count = 0;
    unsigned depth = 0;
    bool stop = false;
};
void CALLBACK Read(gi1::GameInputCallbackToken token, void* context, gi1::IGameInputReading* sample)
{
    auto& state = *static_cast<State*>(context);
    CHECK(++state.depth == 1);
    ++state.count;
    gi1::GameInputGamepadState pad{};
    CHECK(sample->GetTimestamp() && sample->GetGamepadState(&pad));
    if (!state.held) { sample->AddRef(); state.held = sample; }
    // Reentrant lookup uses the cached immutable snapshot, no recursive delivery.
    gi1::IGameInputReading* current = nullptr;
    CHECK(state.input->GetCurrentReading(gi1::GameInputKindGamepad, nullptr, &current) == S_OK);
    current->Release();
    if (state.stop) { state.input->StopCallback(token); CHECK(!state.input->UnregisterCallback(token)); }
    --state.depth;
}
void CALLBACK OldRead(GameInputCallbackToken, void* ctx, IGameInputReading* sample, bool overrun)
{
    CHECK(!overrun && sample && sample->GetTimestamp());
    ++*static_cast<unsigned*>(ctx);
}
void Check(bool multi)
{
    packet = 1; online = true; timeMs = 1000;
    GameInputEngine engine(multi, Poll, Output, TestTick);
    versioned::Ref<gi1::IGameInput> input;
    CHECK(versioned::As(&engine, &input.ptr) == S_OK);
    const APP_LOCAL_DEVICE_ID id = {static_cast<uint8_t>(multi ? 2 : 1)};
    versioned::Ref<gi1::IGameInputDevice> device;
    CHECK(input.ptr->FindDeviceFromId(&id, &device.ptr) == S_OK);
    State callback; callback.input = input.ptr;
    gi1::GameInputCallbackToken token = 99;
    CHECK(input.ptr->RegisterReadingCallback(nullptr, gi1::GameInputKindGamepad, nullptr, nullptr, &token) == E_POINTER && !token);
    CHECK(input.ptr->RegisterReadingCallback(device.ptr, gi1::GameInputKindGamepad, &callback, Read, &token) == S_OK && token);
    unsigned oldCount = 0; GameInputCallbackToken v0token = 0;
    if (multi)
    {
        CHECK(engine.RegisterReadingCallback(nullptr, GameInputKindGamepad, 0.1f, &oldCount, OldRead, &v0token) == E_NOTIMPL && !v0token);
        CHECK(engine.RegisterReadingCallback(nullptr, GameInputKindGamepad, 0.0f, &oldCount, OldRead, &v0token) == S_OK && v0token != token);
    }
    versioned::Ref<gi1::IGameInputReading> first;
    CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, nullptr, &first.ptr) == S_OK);
    CHECK(callback.count == 1 && callback.held == first.ptr);
    const auto timestamp = first.ptr->GetTimestamp();
    versioned::Ref<gi1::IGameInputReading> same;
    CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, device.ptr, &same.ptr) == S_OK && same.ptr == first.ptr && callback.count == 1);
    gi1::IGameInputReading* missing = reinterpret_cast<gi1::IGameInputReading*>(1);
    CHECK(input.ptr->GetNextReading(first.ptr, gi1::GameInputKindGamepad, device.ptr, &missing) == GAMEINPUT_E_READING_NOT_FOUND && !missing);
    CHECK(input.ptr->GetPreviousReading(first.ptr, gi1::GameInputKindGamepad, device.ptr, &missing) == GAMEINPUT_E_READING_NOT_FOUND && !missing);
    ++packet;
    versioned::Ref<gi1::IGameInputReading> second;
    CHECK(input.ptr->GetNextReading(first.ptr, gi1::GameInputKindGamepad, device.ptr, &second.ptr) == S_OK && second.ptr != first.ptr);
    CHECK(callback.count == 2);
    versioned::Ref<gi1::IGameInputReading> previous;
    CHECK(input.ptr->GetPreviousReading(second.ptr, gi1::GameInputKindGamepad, nullptr, &previous.ptr) == S_OK && previous.ptr == first.ptr);
    gi1::GameInputGamepadState pad{};
    CHECK(first.ptr->GetGamepadState(&pad) && pad.buttons == gi1::GameInputGamepadA && first.ptr->GetTimestamp() == timestamp);
    CHECK(second.ptr->GetGamepadState(&pad) && pad.buttons == gi1::GameInputGamepadB);
    if (multi) { CHECK(oldCount == 2); engine.StopCallback(v0token); CHECK(engine.UnregisterCallback(v0token, 0)); }
    callback.stop = true;
    ++packet;
    gi1::IGameInputReading* current = nullptr;
    CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, device.ptr, &current) == S_OK); current->Release();
    CHECK(callback.count == 3 && input.ptr->UnregisterCallback(token));
    for (unsigned i = 0; i < 80; ++i)
    {
        ++packet;
        CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, device.ptr, &current) == S_OK);
        current->Release();
    }
    CHECK(callback.count == 3 && (!multi || oldCount == 2));
    CHECK(input.ptr->GetNextReading(first.ptr, gi1::GameInputKindGamepad, device.ptr, &missing) == GAMEINPUT_E_REFERENCE_READING_TOO_OLD && !missing);
    CHECK(callback.held->GetTimestamp() == timestamp && callback.held->GetGamepadState(&pad) && pad.buttons == gi1::GameInputGamepadA);
    callback.held->Release();
    online = false;
    CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, device.ptr, &missing) == GAMEINPUT_E_DEVICE_DISCONNECTED && !missing);
    online = true; timeMs += 200; ++packet;
    CHECK(input.ptr->GetCurrentReading(gi1::GameInputKindGamepad, device.ptr, &current) == S_OK);
    const HRESULT prev = input.ptr->GetPreviousReading(current, gi1::GameInputKindGamepad, device.ptr, &missing);
    CHECK(FAILED(prev) && !missing);
    current->Release();
}
struct Gate
{
    std::mutex mutex;
    std::condition_variable cv;
    bool entered = false, proceed = false;
    unsigned calls = 0;
};
void CALLBACK Block(GameInputCallbackToken, void* ctx, IGameInputReading*, bool)
{
    auto& gate = *static_cast<Gate*>(ctx);
    std::unique_lock<std::mutex> lock(gate.mutex);
    ++gate.calls; gate.entered = true; gate.cv.notify_all();
    gate.cv.wait(lock, [&]{ return gate.proceed; });
}
void AutonomousReadingBackoff()
{
    packet = 1; online = true; timeMs = 1000; probes.fill(0);
    GameInputEngine engine(true, Poll, Output, TestTick);
    unsigned count = 0; GameInputCallbackToken token = 0;
    CHECK(engine.RegisterReadingCallback(nullptr, GameInputKindGamepad, 0.0f, &count, OldRead, &token) == S_OK);
    for (unsigned i = 0; i < 125; ++i)
    {
        timeMs = 1000 + i * 8;
        engine.ScanIdleForTest();
    }
    CHECK(probes[0] == 125 && probes[1] == 10 && probes[2] == 10 && probes[3] == 10);
    CHECK(count == 1);
    // Expired confirmed-empty slot is probed, transient failure is NOT backed off.
    slot1Result = ERROR_GEN_FAILURE; timeMs += 101;
    engine.ScanIdleForTest();
    const auto afterError = probes[1]; timeMs += 8;
    engine.ScanIdleForTest(); CHECK(probes[1] == afterError + 1);
    slot1Result = ERROR_SUCCESS; timeMs += 8;
    engine.ScanIdleForTest(); CHECK(count == 2 && probes[1] == afterError + 2);
    // Confirmed disconnect restarts the backoff.
    slot1Result = ERROR_DEVICE_NOT_CONNECTED; timeMs += 8;
    engine.ScanIdleForTest();
    const auto afterDisconnect = probes[1]; timeMs += 8;
    engine.ScanIdleForTest(); CHECK(probes[1] == afterDisconnect);
    engine.StopCallback(token); CHECK(engine.UnregisterCallback(token,0));
}
void ConcurrentCancel()
{
    packet = 1; online = true;
    GameInputEngine engine(true, Poll, Output, TestTick);
    Gate gate; GameInputCallbackToken token = 0;
    CHECK(engine.RegisterReadingCallback(nullptr, GameInputKindGamepad, 0.0f, &gate, Block, &token) == S_OK);
    std::thread delivery([&]{
        IGameInputReading* r = nullptr;
        CHECK(engine.GetCurrentReading(GameInputKindGamepad, nullptr, &r) == S_OK); r->Release();
    });
    { std::unique_lock<std::mutex> lock(gate.mutex); gate.cv.wait(lock, [&]{return gate.entered;}); }
    for (unsigned i = 0; i < 8; ++i)
    {
        ++packet;
        IGameInputReading* r = nullptr;
        CHECK(engine.GetCurrentReading(GameInputKindGamepad, nullptr, &r) == S_OK); r->Release();
    }
    CHECK(!engine.UnregisterCallback(token, 0)); // cancels queued deliveries while callback in flight
    { std::lock_guard<std::mutex> lock(gate.mutex); gate.proceed = true; gate.cv.notify_all(); }
    delivery.join();
    CHECK(engine.UnregisterCallback(token, UINT64_MAX));
    CHECK(gate.calls == 1);
}
}
int main()
{
    SetEnvironmentVariableW(L"GAMEINPUT2XINPUT_LOG", L"0");
    CHECK(liveSnapshots == 0);
    for (unsigned i = 0; i < 20; ++i) { Check(false); Check(true); CHECK(liveSnapshots == 0); }
    AutonomousReadingBackoff(); CHECK(liveSnapshots == 0);
    ConcurrentCancel(); CHECK(liveSnapshots == 0);
    std::puts("40 journal/callback cycles, retained immutable samples, previous/next, disconnect, reentry and concurrent cancel passed.");
}
