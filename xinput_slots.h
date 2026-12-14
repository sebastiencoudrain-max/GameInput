#pragma once
#include <windows.h>
#include <xinput.h>
#include <array>
#include <cstdint>

namespace xinput_slots
{
    // One state per logical XInput slot, NOT a persistent physical identity.
    // The owner serializes calls (including reads of the returned slot state).
    struct State
    {
        XINPUT_STATE sample{};
        bool connected = false;
        DWORD lastResult = ERROR_DEVICE_NOT_CONNECTED;
        std::uint64_t sequence = 0;
        std::uint64_t timestamp = 0;
        std::uint64_t order = 0; // total observation order, including equal QPC timestamps
        std::uint64_t generation = 0; // changes on each observed connection
    };

    class Bank
    {
        std::array<State, XUSER_MAX_COUNT> slots_{};
        std::uint64_t nextOrder_ = 0;

    public:
        static constexpr bool Valid(int slot) noexcept
        {
            return slot >= 0 && slot < static_cast<int>(XUSER_MAX_COUNT);
        }

        const State* Get(int slot) const noexcept
        {
            return Valid(slot) ? &slots_[static_cast<unsigned>(slot)] : nullptr;
        }

        // Inject the XInput and clock functions so tests need no hardware.
        template<class PollFunction, class Clock>
        DWORD Poll(int slot, PollFunction poll, Clock clock) noexcept
        {
            if (!Valid(slot))
                return ERROR_BAD_ARGUMENTS;
            auto& current = slots_[static_cast<unsigned>(slot)];
            XINPUT_STATE sample{};
            const DWORD result = poll(static_cast<DWORD>(slot), &sample);
            current.lastResult = result;
            if (result != ERROR_SUCCESS)
            {
                current.connected = false;
                current.sample = {};
                return result;
            }

            // First sample, reconnect, packet changes and counter wraparound.
            if (!current.connected)
                ++current.generation;
            if (!current.connected || current.sample.dwPacketNumber != sample.dwPacketNumber)
            {
                ++current.sequence;
                current.timestamp = clock();
                current.order = ++nextOrder_;
            }
            current.sample = sample;
            current.connected = true;
            return ERROR_SUCCESS;
        }

        template<class OutputFunction>
        DWORD Rumble(int slot, XINPUT_VIBRATION vibration, OutputFunction output) const noexcept
        {
            const State* current = Get(slot);
            if (!current)
                return ERROR_BAD_ARGUMENTS;
            if (!current->connected)
                return ERROR_DEVICE_NOT_CONNECTED;
            // Do not cache/deduplicate commands: explicit stop and refresh matter.
            return output(static_cast<DWORD>(slot), &vibration);
        }
    };
}
