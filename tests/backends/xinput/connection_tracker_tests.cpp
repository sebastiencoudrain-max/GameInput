#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/xinput_slots.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace hotplug;
    xinput_slots::Bank bank;
    DWORD results[4] = {ERROR_DEVICE_NOT_CONNECTED, ERROR_DEVICE_NOT_CONNECTED,
                        ERROR_DEVICE_NOT_CONNECTED, ERROR_DEVICE_NOT_CONNECTED};
    std::uint64_t now = 100;
    unsigned clockCalls = 0;
    auto clock = [&]() noexcept { ++clockCalls; return now; };
    auto poll = [&](DWORD slot, XINPUT_STATE* sample) noexcept -> DWORD {
        *sample = {};
        sample->dwPacketNumber = 7; // identical before/after reconnect
        sample->Gamepad.wButtons = XINPUT_GAMEPAD_A;
        return results[slot];
    };
    auto sample = [&](int slot) { return bank.Get(slot); };
    auto observe = [&](int slot, DWORD result) {
        results[slot] = result;
        assert(bank.Poll(slot, poll, clock) == result);
    };

    assert(sample(0)->topology.Current() == Presence::Unknown);
    observe(0, ERROR_ACCESS_DENIED);
    assert(sample(0)->topology.Current() == Presence::Unknown);
    observe(0, ERROR_DEVICE_NOT_CONNECTED);
    assert(sample(0)->topology.Current() == Presence::Absent);
    assert(sample(0)->topology.Last().order == 0 && clockCalls == 0);
    for (int i = 1; i < 4; ++i) observe(i, ERROR_DEVICE_NOT_CONNECTED);

    // Independent slots, simultaneous timestamps and deterministic order.
    for (int i = 0; i < 4; ++i)
    {
        observe(i, ERROR_SUCCESS);
        const auto& t = sample(i)->topology.Last();
        assert(t.previous == Presence::Absent && t.current == Presence::Present);
        assert(t.order == static_cast<unsigned>(i+1) && t.timestamp == 100);
        assert(t.generation == 1 && sample(i)->sequence == 1);
    }
    assert(clockCalls == 4); // no extra QPC calls on connect
    for (int n = 0; n < 1000; ++n) observe(0, ERROR_SUCCESS);
    assert(clockCalls == 4 && sample(0)->topology.Last().order == 1);

    // Unexpected backend errors invalidate data, but do not claim unplug.
    now = 150;
    observe(0, ERROR_GEN_FAILURE);
    assert(!sample(0)->connected && sample(0)->sample.Gamepad.wButtons == 0);
    assert(sample(0)->topology.Current() == Presence::Present);
    assert(sample(0)->topology.Last().order == 1);
    unsigned outputs = 0;
    auto output = [&](DWORD, XINPUT_VIBRATION*) noexcept -> DWORD {
        ++outputs; return ERROR_SUCCESS;
    };
    assert(bank.Rumble(0, {}, output) == ERROR_DEVICE_NOT_CONNECTED);
    assert(outputs == 0);
    observe(0, ERROR_SUCCESS);
    assert(sample(0)->generation == 2 && sample(0)->sequence == 2);
    assert(sample(0)->topology.Generation() == 1);
    assert(sample(0)->topology.Last().order == 1);

    // Confirmed disconnect even after an error; repeated absence is silent.
    now = 200;
    observe(0, ERROR_ACCESS_DENIED);
    observe(0, ERROR_DEVICE_NOT_CONNECTED);
    const auto lost = sample(0)->topology.Last();
    assert(lost.previous == Presence::Present && lost.current == Presence::Absent);
    assert(lost.order == 5 && lost.timestamp == 200 && lost.generation == 1);
    for (int n = 0; n < 1000; ++n) observe(0, ERROR_DEVICE_NOT_CONNECTED);
    observe(0, ERROR_GEN_FAILURE);
    assert(sample(0)->topology.Last().order == lost.order);
    assert(sample(0)->topology.Current() == Presence::Absent);
    now = 300;
    observe(0, ERROR_SUCCESS);
    const auto& back = sample(0)->topology.Last();
    assert(back.previous == Presence::Absent && back.current == Presence::Present);
    assert(back.order == 6 && back.generation == 2 && back.timestamp == 300);
    assert(sample(0)->sequence == 3 && sample(0)->generation == 3);
    for (int i = 1; i < 4; ++i)
        assert(sample(i)->topology.Generation() == 1 && sample(i)->topology.Last().order == static_cast<unsigned>(i+1));

    // First successful observation without an absent baseline is also a connect.
    xinput_slots::Bank fresh;
    assert(fresh.Poll(0, poll, clock) == ERROR_SUCCESS);
    assert(fresh.Get(0)->topology.Last().previous == Presence::Unknown);
    assert(fresh.Get(0)->topology.Last().current == Presence::Present);
    assert(fresh.Get(0)->topology.Last().order == 1);
    // Thousands of observed plug/unplug cycles, no duplicate events.
    for (unsigned i = 0; i < 10000; ++i)
    {
        observe(2, ERROR_DEVICE_NOT_CONNECTED);
        auto order = sample(2)->topology.Last().order;
        observe(2, ERROR_DEVICE_NOT_CONNECTED);
        assert(sample(2)->topology.Last().order == order);
        observe(2, ERROR_SUCCESS);
        assert(sample(2)->topology.Last().order == order+1);
    }
    assert(sample(2)->topology.Generation() == 10001);
    std::puts("Connection transition model: 4 slots, temporary errors, duplicate suppression, reconnect and 10000 cycles passed");
}
