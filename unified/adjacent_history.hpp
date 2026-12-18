#pragma once
#include "../backends/sdl3/sdl3_poc/history.hpp"
#include <cstdint>
#include <map>

namespace unified {
// The retained global journal is authoritative for sequential navigation.
// A quiet, freshly observed device can outlive that journal in latest.
// Only a forward query filtered to that exact generation proves that there
// cannot be a newer reading in the requested stream. Other filters/directions
// may cross evicted history; do not skip gaps or manufacture observations.
enum class AdjacentReason {
    retained_found, retained_end, quiet_current_end, current_other_filter,
    current_previous, current_unavailable, unknown_reference, count
};
template<class Value> struct AdjacentResult {
    const Value* value=nullptr;
    AdjacentReason reason=AdjacentReason::unknown_reference;
};
// 1.5: Accept filters entries by input kind (gamepad, controller, wheel...);
// skipped entries are other streams, never gaps of the requested one.
struct AcceptAll {template<class V> bool operator()(const V&) const noexcept {return true;}};
template<class Value,std::size_t Limit,class Reference,class Identity,class Accept=AcceptAll>
AdjacentResult<Value> findAdjacent(
    const gi_sdl::History<Value,Limit>& history,
    const std::map<std::uint64_t,Value>& latest,
    Reference reference,std::uint64_t epoch,bool next,bool filterReadable,Identity identity,Accept accept={}) noexcept {
    for(const auto& entry:history.entries())if(reference==identity(entry.value)){
        const auto* found=history.adjacent(entry.snapshot.order,epoch,next);
        while(found&&!accept(found->value))found=history.adjacent(found->snapshot.order,epoch,next);
        return found?AdjacentResult<Value>{&found->value,AdjacentReason::retained_found}
                    :AdjacentResult<Value>{nullptr,AdjacentReason::retained_end};
    }
    // Never dereference a caller-provided pointer. Only an exact identity
    // owned in latest is evidence. Disconnected generations leave latest.
    for(const auto& item:latest)if(reference==identity(item.second)){
        if(!epoch||epoch!=item.first)return {nullptr,AdjacentReason::current_other_filter};
        if(!next)return {nullptr,AdjacentReason::current_previous};
        if(!filterReadable)return {nullptr,AdjacentReason::current_unavailable};
        return {nullptr,AdjacentReason::quiet_current_end};
    }
    return {};
}
inline constexpr bool adjacentNoReading(AdjacentReason r) noexcept {
    return r==AdjacentReason::retained_end||r==AdjacentReason::quiet_current_end;
}
}
