#pragma once
#include "core.hpp"

namespace gi_sdl {
// Observations, not a physical test verdict. Snapshot counts exclude
// unchanged polls; first held values are not counted as transitions.
inline std::array<float,6> axes(const State& s) noexcept {
    return {{s.leftTrigger,s.rightTrigger,s.leftThumbstickX,s.leftThumbstickY,
             s.rightThumbstickX,s.rightThumbstickY}};
}
struct Coverage {
    std::uint32_t id{};
    std::uint64_t epoch{},snapshots{};
    std::uint32_t pressed{},transitions{},lastButtons{};
    std::array<float,6> minimum{},maximum{};
    void observe(const Snapshot& s) noexcept {
        const auto v=axes(s.state);
        if(!snapshots) {
            id=s.id;epoch=s.epoch;minimum=maximum=v;
        } else {
            transitions |= lastButtons ^ s.state.buttons;
            for(std::size_t i=0;i<v.size();++i) {
                minimum[i]=std::min(minimum[i],v[i]);
                maximum[i]=std::max(maximum[i],v[i]);
            }
        }
        pressed |= s.state.buttons;
        lastButtons=s.state.buttons;
        ++snapshots;
    }
};
class SessionCoverage {
    std::map<std::uint64_t,Coverage> records_;
    bool truncated_=false;
public:
    static constexpr std::size_t capacity=128;
    bool observe(const Snapshot& s) {
        if(!s.id||!s.epoch)return false;
        auto it=records_.find(s.epoch);
        if(it==records_.end()) {
            if(records_.size()>=capacity){truncated_=true;return false;}
            it=records_.emplace(s.epoch,Coverage{}).first;
        } else if(it->second.id!=s.id) {
            truncated_=true;return false; // conflicting identity
        }
        it->second.observe(s);
        return true;
    }
    const auto& records()const noexcept{return records_;}
    bool truncated()const noexcept{return truncated_;}
};
}
