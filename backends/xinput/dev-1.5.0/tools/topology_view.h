#pragma once
#include <array>
#include <cstdint>

namespace topology_view
{
    enum class State { Unknown, Absent, Present, Error };
    enum class Kind { Connected, Disconnected, Reconnected, Error, Recovered };
    struct Port
    {
        State shown = State::Unknown;
        State confirmed = State::Unknown;
        unsigned connections = 0;
        unsigned reconnects = 0;
    };
    struct Event
    {
        unsigned index = 0;
        Kind kind = Kind::Connected;
        std::uint64_t time = 0; // arrival time, milliseconds
    };
    // Index 0..3 = XInput direct, 4..19 = stable GUI inventory index.
    // The owner serializes access. No hardware identity is inferred.
    class Journal
    {
    public:
        static constexpr unsigned Ports = 20;
        static constexpr unsigned Capacity = 64;
    private:
        std::array<Port, Ports> ports_{};
        std::array<Event, Capacity> events_{};
        unsigned next_ = 0, count_ = 0;
        std::uint64_t revision_ = 0, total_ = 0;
        void Append(unsigned index, Kind kind, std::uint64_t time) noexcept
        {
            events_[next_] = {index,kind,time};
            next_ = (next_+1)%Capacity;
            if(count_<Capacity) ++count_;
            ++total_;
        }
    public:
        bool Observe(unsigned index,State state,std::uint64_t time) noexcept
        {
            if(index>=Ports || state==State::Unknown)return false;
            auto& port=ports_[index];
            if(port.shown==state)return false;
            const auto prior=port.shown;
            port.shown=state;
            ++revision_;
            if(state==State::Error){Append(index,Kind::Error,time);return true;}
            if(state==port.confirmed)
            {
                if(prior==State::Error)Append(index,Kind::Recovered,time);
                return true;
            }
            const auto confirmed=port.confirmed;
            port.confirmed=state;
            if(state==State::Present)
            {
                const bool reconnect=port.connections!=0;
                ++port.connections;
                if(reconnect)++port.reconnects;
                Append(index,reconnect?Kind::Reconnected:Kind::Connected,time);
            }
            else if(confirmed==State::Present)Append(index,Kind::Disconnected,time);
            return true;
        }
        const Port& Get(unsigned index) const noexcept { return ports_[index]; }
        unsigned Count() const noexcept {return count_;}
        std::uint64_t Revision() const noexcept {return revision_;}
        std::uint64_t Total() const noexcept {return total_;}
        Event Newest(unsigned offset) const noexcept
        {
            return offset<count_?events_[(next_+Capacity-1-offset)%Capacity]:Event{};
        }
        void ClearEvents() noexcept {next_=count_=0;++revision_;}
    };
}
