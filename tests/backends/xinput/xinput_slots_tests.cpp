#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/xinput_slots.h"
#include <cassert>
#include <cstdio>

int main()
{
    using namespace xinput_slots;
    Bank bank;
    bool connected[4] = {true, true, true, true};
    XINPUT_STATE physical[4] = {};
    unsigned pollCalls[4] = {};
    unsigned outputCalls[4] = {};
    XINPUT_VIBRATION output[4] = {};
    std::uint64_t now = 100;
    auto clock = [&]() noexcept { return ++now; };
    auto poll = [&](DWORD slot, XINPUT_STATE* sample) noexcept -> DWORD {
        assert(slot < 4);
        ++pollCalls[slot];
        if (!connected[slot]) return ERROR_DEVICE_NOT_CONNECTED;
        *sample = physical[slot];
        return ERROR_SUCCESS;
    };
    auto rumble = [&](DWORD slot, XINPUT_VIBRATION* value) noexcept -> DWORD {
        assert(slot < 4);
        ++outputCalls[slot];
        output[slot] = *value;
        return ERROR_SUCCESS;
    };
    assert(!bank.Get(-1) && !bank.Get(4));
    assert(bank.Poll(-1, poll, clock) == ERROR_BAD_ARGUMENTS);
    assert(bank.Rumble(4, {}, rumble) == ERROR_BAD_ARGUMENTS);
    assert(bank.Rumble(0, {}, rumble) == ERROR_DEVICE_NOT_CONNECTED);
    for (int i = 0; i < 4; ++i)
    {
        physical[i].dwPacketNumber = 7; // identical packets must remain independent
        physical[i].Gamepad.wButtons = static_cast<WORD>(1u << i);
        physical[i].Gamepad.sThumbLX = static_cast<SHORT>(100 * (i + 1));
        assert(bank.Poll(i, poll, clock) == ERROR_SUCCESS);
        assert(bank.Get(i)->sequence == 1 && bank.Get(i)->connected);
        assert(bank.Get(i)->sample.Gamepad.sThumbLX == 100 * (i + 1));
        assert(bank.Get(i)->timestamp == 101u + i);
        assert(bank.Get(i)->order == 1u + i && bank.Get(i)->generation == 1);
    }
    const auto t = bank.Get(1)->timestamp;
    assert(bank.Poll(1, poll, clock) == ERROR_SUCCESS);
    assert(bank.Get(1)->sequence == 1 && bank.Get(1)->timestamp == t);
    physical[1].dwPacketNumber = 0xffffffffu;
    assert(bank.Poll(1, poll, clock) == ERROR_SUCCESS);
    physical[1].dwPacketNumber = 0;
    assert(bank.Poll(1, poll, clock) == ERROR_SUCCESS);
    assert(bank.Get(1)->sequence == 3);
    for (int i : {0, 2, 3}) assert(bank.Get(i)->sequence == 1);
    connected[1] = false;
    assert(bank.Poll(1, poll, clock) == ERROR_DEVICE_NOT_CONNECTED);
    assert(!bank.Get(1)->connected && bank.Get(1)->sample.Gamepad.wButtons == 0);
    assert(bank.Get(1)->lastResult == ERROR_DEVICE_NOT_CONNECTED);
    assert(bank.Get(1)->sequence == 3);
    assert(bank.Rumble(1, {100, 200}, rumble) == ERROR_DEVICE_NOT_CONNECTED);
    assert(outputCalls[1] == 0);
    connected[1] = true;
    assert(bank.Poll(1, poll, clock) == ERROR_SUCCESS);
    assert(bank.Get(1)->sequence == 4); // same packet after reconnect is a new sample
    assert(bank.Get(1)->generation == 2 && bank.Get(1)->order == 7);
    // Distinct changes observed at the same clock tick remain ordered.
    const auto frozenClock = []() noexcept -> std::uint64_t { return 200; };
    ++physical[0].dwPacketNumber;
    ++physical[3].dwPacketNumber;
    assert(bank.Poll(0, poll, frozenClock) == ERROR_SUCCESS);
    assert(bank.Poll(3, poll, frozenClock) == ERROR_SUCCESS);
    assert(bank.Get(0)->timestamp == bank.Get(3)->timestamp);
    assert(bank.Get(0)->order < bank.Get(3)->order);
    for (int i = 0; i < 4; ++i)
    {
        assert(bank.Rumble(i, {static_cast<WORD>(1000 + i), static_cast<WORD>(2000 + i)}, rumble) == ERROR_SUCCESS);
        assert(output[i].wLeftMotorSpeed == 1000 + i && output[i].wRightMotorSpeed == 2000 + i);
        assert(outputCalls[i] == 1);
    }
    assert(bank.Rumble(2, {}, rumble) == ERROR_SUCCESS);
    assert(bank.Rumble(2, {}, rumble) == ERROR_SUCCESS);
    assert(outputCalls[2] == 3 && output[2].wLeftMotorSpeed == 0 && output[2].wRightMotorSpeed == 0);
    assert(outputCalls[0] == 1 && outputCalls[1] == 1 && outputCalls[3] == 1);
    assert(output[0].wLeftMotorSpeed == 1000 && output[3].wRightMotorSpeed == 2003);
    auto failedOutput = [](DWORD, XINPUT_VIBRATION*) noexcept -> DWORD { return ERROR_GEN_FAILURE; };
    assert(bank.Rumble(0, {}, failedOutput) == ERROR_GEN_FAILURE);
    assert(bank.Get(0)->connected);
    std::puts("Four-slot state, packet wrap, reconnect and independent rumble routing tests passed");
}
