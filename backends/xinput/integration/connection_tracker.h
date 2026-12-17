#pragma once
#include <cstdint>

namespace hotplug
{
    // Physical presence is not knowable from a logical XInput slot.
    // These are the last *confirmed* observations, distinct from whether
    // the most recent attempt returned a usable input sample.
    enum class Presence : std::uint8_t { Unknown, Absent, Present };
    enum class Observation : std::uint8_t { Unavailable, Disconnected, Connected };
    struct Transition
    {
        Presence previous = Presence::Unknown;
        Presence current = Presence::Unknown;
        std::uint64_t timestamp = 0;
        std::uint64_t order = 0;
        std::uint64_t generation = 0;
    };

    class Tracker
    {
        Presence presence_ = Presence::Unknown;
        std::uint64_t generation_ = 0;
        Transition last_{};

    public:
        Presence Current() const noexcept { return presence_; }
        std::uint64_t Generation() const noexcept { return generation_; }
        const Transition& Last() const noexcept { return last_; }

        // Initial absence establishes a baseline, not a disconnect event.
        // Unknown/temporary backend errors never fabricate a transition.
        bool WouldNotify(Observation observation) const noexcept
        {
            if (observation == Observation::Connected)
                return presence_ != Presence::Present;
            if (observation == Observation::Disconnected)
                return presence_ == Presence::Present;
            return false;
        }

        // Owner serializes observation and provides a global order only when
        // WouldNotify is true. No allocation, locks, timers or callback here.
        bool Observe(Observation observation, std::uint64_t timestamp,
                     std::uint64_t order) noexcept
        {
            if (observation == Observation::Unavailable)
                return false;
            const auto next = observation == Observation::Connected
                ? Presence::Present : Presence::Absent;
            const auto previous = presence_;
            if (next == previous)
                return false;
            presence_ = next;
            if (next == Presence::Present)
                ++generation_;
            if (previous == Presence::Unknown && next == Presence::Absent)
                return false;
            last_ = {previous, next, timestamp, order, generation_};
            return true;
        }
    };
}
