#pragma once
#include <algorithm>
#include <cstdint>
#include <limits>

namespace unified {
struct HeldConfig {
    bool enabled=false;
    std::uint32_t livenessMs=300,capMs=30000;
};
// Owner-thread policy. One episode per native connection generation.
// An automatic expiry/fault latches until an explicit zero acknowledged
// by the backend (or retirement of the exact native generation).
class HeldEpisode {
    enum class State { idle,active,locked };
    State state_=State::idle;
    std::uint64_t issued_=0,deadline_=0,cap_=0;
    static constexpr std::uint64_t addMs(std::uint64_t t,std::uint32_t ms) noexcept {
        const auto delta=static_cast<std::uint64_t>(ms)*1000u;
        return t>std::numeric_limits<std::uint64_t>::max()-delta?
            std::numeric_limits<std::uint64_t>::max():t+delta;
    }
public:
    bool active()const noexcept{return state_==State::active;}
    bool locked()const noexcept{return state_==State::locked;}
    std::uint64_t deadline()const noexcept{return deadline_;}
    void lock() noexcept{state_=State::locked;}
    void reset() noexcept{*this={};}
    bool expired(std::uint64_t now)const noexcept{return active()&&now>=deadline_;}
    bool request(std::uint64_t issued,std::uint64_t now,std::uint32_t pulse,HeldConfig cfg) noexcept {
        if(locked()||issued>now||!pulse)return false;
        if(active()){
            if(expired(now)){lock();return false;}
            return true; // changed and repeated motor commands never extend either deadline
        }
        issued_=issued;cap_=addMs(issued,cfg.capMs);
        deadline_=std::min(addMs(issued,pulse),cap_);
        if(now>=deadline_){lock();return false;}
        state_=State::active;return true;
    }
    bool credit(std::uint64_t returned,std::uint64_t now,HeldConfig cfg) noexcept {
        if(!active()||returned<issued_||returned>now||expired(now))return false;
        const auto next=std::min(cap_,std::max(deadline_,addMs(returned,cfg.livenessMs)));
        if(next==deadline_)return false;
        deadline_=next;return true;
    }
};
}
