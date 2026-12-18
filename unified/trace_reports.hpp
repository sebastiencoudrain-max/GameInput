#pragma once
#include "published_state.hpp"

// Diagnostic-only serializers used by Runtime and golden-string tests.
// Keep rc5 field names/order; never include host paths or raw input samples.
namespace unified {
inline unsigned long long traceU64(std::uint64_t value) noexcept {return static_cast<unsigned long long>(value);}
struct ApiReadReport {
    std::uint64_t current,currentGlobal,next,previous,temporal,v1Current,v1Next,v1Previous;
};
struct HistoryDeviceReport {
    unsigned id;
    std::uint64_t epoch,sequence,order,ageMs;
    unsigned retained;
    bool latestInRing,readable;
};
struct HeartbeatReport {
    unsigned devices,history;
    std::uint64_t reads,errors,noReading,oldReference,missingDevice,staleFrame,other,partialFrames;
};
template<class Emit>
void traceAdjacentReport(Emit emit,const char* direction,const AdjacentCounts& c,bool final) noexcept {
    emit("adjacent direction=%s retained_found=%llu retained_end=%llu quiet_current_end=%llu current_other_filter=%llu current_previous=%llu current_unavailable=%llu unknown_reference=%llu final=%u",
        direction,traceU64(c[0]),traceU64(c[1]),traceU64(c[2]),traceU64(c[3]),traceU64(c[4]),traceU64(c[5]),traceU64(c[6]),static_cast<unsigned>(final));
}
template<class Emit>
void traceApiReport(Emit emit,const ApiReadReport& c,bool final) noexcept {
    emit("api_reads core_current=%llu core_current_global=%llu core_next=%llu core_previous=%llu core_temporal=%llu v1_current=%llu v1_next=%llu v1_previous=%llu final=%u",
        traceU64(c.current),traceU64(c.currentGlobal),traceU64(c.next),traceU64(c.previous),traceU64(c.temporal),traceU64(c.v1Current),traceU64(c.v1Next),traceU64(c.v1Previous),static_cast<unsigned>(final));
}
template<class Emit>
void traceHistoryWindowReport(Emit emit,unsigned size,std::uint64_t oldest,std::uint64_t newest,bool final) noexcept {
    emit("history_window size=%u capacity=512 oldest_order=%llu newest_order=%llu final=%u",
        size,traceU64(oldest),traceU64(newest),static_cast<unsigned>(final));
}
template<class Emit>
void traceHistoryDeviceReport(Emit emit,const HistoryDeviceReport& c,bool final) noexcept {
    emit("history_device id=%u epoch=%llu sequence=%llu latest_order=%llu age_ms=%llu retained=%u latest_in_ring=%u readable=%u final=%u",
        c.id,traceU64(c.epoch),traceU64(c.sequence),traceU64(c.order),traceU64(c.ageMs),c.retained,static_cast<unsigned>(c.latestInRing),static_cast<unsigned>(c.readable),static_cast<unsigned>(final));
}
template<class Emit>
void traceHeartbeatReport(Emit emit,const HeartbeatReport& c,bool final) noexcept {
    emit("heartbeat devices=%u history=%u reads=%llu errors=%llu no_reading=%llu legacy_errors=%llu old_reference=%llu missing_device=%llu stale_frame=%llu other=%llu partial_frames=%llu final=%u",
        c.devices,c.history,traceU64(c.reads),traceU64(c.errors),traceU64(c.noReading),traceU64(c.errors+c.noReading),traceU64(c.oldReference),traceU64(c.missingDevice),traceU64(c.staleFrame),traceU64(c.other),traceU64(c.partialFrames),static_cast<unsigned>(final));
}
}
