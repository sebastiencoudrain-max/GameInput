#pragma once
#include <algorithm>
#include <cstdint>

namespace unified {
// Separate change time (immutable journal) from successful poll time.
// One instance per logical device generation, read/written under stateLock.
class Observation {
    std::uint64_t last_=0;
    bool fresh_=false,seen_=false;
public:
    void invalidate() noexcept {fresh_=false;}
    void confirm(std::uint64_t now) noexcept {
        last_=std::max(last_,now);fresh_=true;seen_=true;
    }
    bool permitsTemporal(std::uint64_t requested) const noexcept {
        // A current, confirmed device can hold an unchanged state for hours.
        // An unavailable or retired generation must not extrapolate its last
        // known state past its final successful observation.
        return seen_&&(fresh_||requested<=last_);
    }
};
}
