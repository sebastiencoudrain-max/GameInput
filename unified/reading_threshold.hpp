#pragma once
// GameInput unified 1.2: analogThreshold of IGameInput::RegisterReadingCallback.
//
// Until 1.1 any nonzero threshold made registration fail with E_NOTIMPL. The
// SDK names the parameter analogThreshold: the minimum change of an analog
// value (triggers, thumbsticks) that warrants a callback. This filter keeps,
// per registration and per logical device generation, the last state actually
// delivered and admits a new reading when
//   - it is the first reading seen for that generation, or
//   - any digital button changed, or
//   - any analog axis moved by strictly more than the threshold since the
//     last delivered reading (slow drift therefore accumulates).
// A threshold of 0 (or invalid: negative, NaN) means "every reading", which
// is exactly the 1.1 behaviour and bypasses the filter entirely.
//
// Owner thread only (callbacks are delivered serially there): no lock.
// Bounded by the number of generations a registration ever sees; entries for
// retired generations are dropped by forget().
#include <cmath>
#include <cstdint>
#include <map>

namespace unified {
// Negative and NaN thresholds are accepted and treated as 0 rather than
// failing registration; +infinity means "digital changes only".
inline float readingThreshold(float requested) noexcept {return requested>0.0f?requested:0.0f;}

template<class State> class ReadingThresholdFilter {
    float threshold_;
    std::map<std::uint64_t,State> last_;
    static bool moved(float a,float b,float threshold) noexcept {return std::fabs(a-b)>threshold;}
public:
    explicit ReadingThresholdFilter(float threshold) noexcept:threshold_(readingThreshold(threshold)){}
    float threshold() const noexcept {return threshold_;}
    bool active() const noexcept {return threshold_>0.0f;}
    // Returns true when the reading must be delivered; records it as the
    // reference for the next comparison.
    bool admit(std::uint64_t generation,const State& now) {
        if(!active())return true;
        const auto found=last_.find(generation);
        if(found==last_.end()){last_.emplace(generation,now);return true;}
        const State& was=found->second;
        const bool changed=was.buttons!=now.buttons||
            moved(was.leftTrigger,now.leftTrigger,threshold_)||moved(was.rightTrigger,now.rightTrigger,threshold_)||
            moved(was.leftThumbstickX,now.leftThumbstickX,threshold_)||moved(was.leftThumbstickY,now.leftThumbstickY,threshold_)||
            moved(was.rightThumbstickX,now.rightThumbstickX,threshold_)||moved(was.rightThumbstickY,now.rightThumbstickY,threshold_);
        if(changed)found->second=now;
        return changed;
    }
    void forget(std::uint64_t generation) noexcept {last_.erase(generation);}
    std::size_t tracked() const noexcept {return last_.size();}
};
}
