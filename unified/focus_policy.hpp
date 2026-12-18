#pragma once
// GameInput unified 1.3: IGameInput::SetFocusPolicy, portable decision part.
//
// Microsoft (GameInputFocusPolicy): when a game is not in focus it receives a
// neutral "rest" report, "as though the user is not interacting with the
// device", unless it asked for GameInputEnableBackgroundInput (0x40); haptics
// are disabled while unfocused. Earlier runtimes delivered background input
// by default, which is what this DLL did until 1.2.
//
// Cautious policy adopted for 1.3 (maintainer decision, 18/12/2026):
//  - nothing changes unless the game actually called SetFocusPolicy;
//  - the [Input] FocusPolicy=Ignore INI setting disables the feature;
//  - "background" is only believed when another process owns the foreground
//    window (an unknown/absent foreground means "in focus", fail-open);
//  - nothing is suppressed until this process has been seen in the
//    foreground at least once, so a focus query that never works under a
//    given Wine/compositor setup cannot silence the controller from launch.
// Exclusive* and Guide/Share flags are accepted: this runtime has no
// cross-process sharing and does not read those buttons.
//
// request() may be called from any game thread; everything else runs on the
// owner thread. No I/O, no allocation.
#include <atomic>
#include <cstdint>

namespace unified {
namespace focus_flags {
constexpr std::uint32_t disableBackgroundInput=0x00000001u;
constexpr std::uint32_t enableBackgroundInput=0x00000040u;
}
enum class FocusMode : unsigned {honor,ignore};
enum class Foreground : unsigned {foreground,background,unknown};
enum class FocusChange : unsigned {none,entered,left};

class FocusGate {
    const FocusMode mode_;
    std::atomic<std::uint32_t> policy_{0};
    std::atomic<bool> requested_{false};
    std::atomic<std::uint64_t> requests_{0};
    // Owner thread only.
    bool seenForeground_=false,suppressed_=false;
    std::uint64_t transitions_=0,suppressedSince_=0,suppressedUs_=0,suppressedPolls_=0;
    struct Reported {std::uint32_t policy=0;std::uint64_t requests=0,transitions=0,suppressedMs=0;bool seen=false,suppressed=false;bool any=false;};
    Reported reported_{};
public:
    explicit FocusGate(FocusMode mode) noexcept:mode_(mode){}
    FocusMode mode() const noexcept {return mode_;}
    // Any thread. Returns the 1-based request ordinal (bounds trace lines).
    std::uint64_t request(std::uint32_t policy) noexcept {
        policy_.store(policy,std::memory_order_relaxed);
        requested_.store(true,std::memory_order_release);
        return requests_.fetch_add(1,std::memory_order_relaxed)+1;
    }
    bool requested() const noexcept {return requested_.load(std::memory_order_acquire);}
    std::uint32_t policy() const noexcept {return policy_.load(std::memory_order_relaxed);}
    bool suppressed() const noexcept {return suppressed_;}
    bool seenForeground() const noexcept {return seenForeground_;}
    // Pure decision, exposed for tests.
    static bool wantsSuppression(FocusMode mode,bool requested,std::uint32_t policy,bool seenForeground,Foreground now) noexcept {
        return mode==FocusMode::honor&&requested&&!(policy&focus_flags::enableBackgroundInput)&&
            seenForeground&&now==Foreground::background;
    }
    // Owner thread, once per poll.
    FocusChange update(Foreground now,std::uint64_t nowUs) noexcept {
        if(now==Foreground::foreground)seenForeground_=true;
        const bool want=wantsSuppression(mode_,requested(),policy(),seenForeground_,now);
        if(suppressed_)++suppressedPolls_;
        if(want==suppressed_)return FocusChange::none;
        suppressed_=want;
        if(want){++transitions_;suppressedSince_=nowUs;return FocusChange::entered;}
        if(nowUs>suppressedSince_)suppressedUs_+=nowUs-suppressedSince_;
        return FocusChange::left;
    }
    // Owner only. One line when something changed, and at final; nothing if
    // the game never called SetFocusPolicy.
    template<class Emit> void report(Emit emit,std::uint64_t nowUs,bool final) noexcept {
        if(!requested())return;
        Reported r;
        r.policy=policy();r.requests=requests_.load(std::memory_order_relaxed);r.transitions=transitions_;
        r.suppressedMs=(suppressedUs_+(suppressed_&&nowUs>suppressedSince_?nowUs-suppressedSince_:0))/1000u;
        r.seen=seenForeground_;r.suppressed=suppressed_;r.any=true;
        const bool same=reported_.any&&r.policy==reported_.policy&&r.requests==reported_.requests&&
            r.transitions==reported_.transitions&&r.seen==reported_.seen&&r.suppressed==reported_.suppressed;
        if(same&&!final)return;
        reported_=r;
        emit("focus policy=0x%08x requests=%llu mode=%s seen_foreground=%u background=%u background_transitions=%llu background_ms=%llu final=%u",
            static_cast<unsigned>(r.policy),static_cast<unsigned long long>(r.requests),mode_==FocusMode::honor?"honor":"ignore",
            static_cast<unsigned>(r.seen),static_cast<unsigned>(r.suppressed),static_cast<unsigned long long>(r.transitions),
            static_cast<unsigned long long>(r.suppressedMs),static_cast<unsigned>(final));
    }
};
}
