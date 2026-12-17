#pragma once
#include <algorithm>
#include <cstdint>

namespace unified {
enum class ObservationNotice { none, unavailable, recovered };
struct ObservationDiagnostic { ObservationNotice notice=ObservationNotice::none; std::uint64_t durationUs=0; };
// Separate change time (immutable journal) from successful poll time.
// One instance per logical device generation, read/written under stateLock.
class Observation {
    std::uint64_t last_=0;
    bool fresh_=false,seen_=false;
    bool missing_=false,reported_=false;
    std::uint64_t missingSince_=0;
public:
    void invalidate() noexcept {fresh_=false;}
    void confirm(std::uint64_t now) noexcept {
        last_=std::max(last_,now);fresh_=true;seen_=true;
    }
    // Called after the completed publication pass, never between invalidate
    // and confirm. One warning per continuous gap, one recovery notice.
    ObservationDiagnostic diagnose(std::uint64_t now) noexcept {
        constexpr std::uint64_t thresholdUs=2000000;
        if(fresh_){
            const auto duration=missing_&&now>=missingSince_?now-missingSince_:0;
            const bool recovered=reported_;
            missing_=reported_=false;
            return recovered?ObservationDiagnostic{ObservationNotice::recovered,duration}:ObservationDiagnostic{};
        }
        if(!missing_){missing_=true;missingSince_=now;}
        const auto duration=now>=missingSince_?now-missingSince_:0;
        if(!reported_&&duration>=thresholdUs){
            reported_=true;return {ObservationNotice::unavailable,duration};
        }
        return {};
    }
    bool permitsTemporal(std::uint64_t requested) const noexcept {
        // A current, confirmed device can hold an unchanged state for hours.
        // An unavailable or retired generation must not extrapolate its last
        // known state past its final successful observation.
        return seen_&&(fresh_||requested<=last_);
    }
};
}
