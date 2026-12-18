#pragma once
// Portable published state shared by Runtime and sanitizer tests.
// The owner alone mutates topology, history and latest readings.
//
// Invariants (identiques à 0.1.0) :
//  1. Seul le propriétaire (worker) MUTE devices/latest/readable/history.
//  2. Tout accès d'un autre thread passe par read() ou locked(), sous lock_.
//  3. Le propriétaire peut LIRE devices/latest/readable/history sans verrou
//     (ownerView) : lecture concurrente de lectures, pas de course.
//  4. counts et extra (moteurs en attente, crédits Held) sont mutés par les
//     lecteurs : jamais accessibles par ownerView, toujours sous lock_.
//  5. Aucune I/O, aucun callback utilisateur, aucune entrée backend dans une
//     fonction passée à read()/locked().
#include "adjacent_history.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <utility>
#include <type_traits>
#include <vector>

namespace unified {
// HRESULT injectés par la façade : l'en-tête reste portable.
struct ReadStatus {
    std::int32_t disconnected, readingNotFound, referenceTooOld, deviceNotFound, deviceDisconnected, stale;
};
// Compteurs de diagnostic (heartbeat). Mêmes règles qu'en 0.1.0.
struct ReadCounters {
    std::atomic<std::uint64_t> reads{0},errors{0},noReading{0},oldReference{0},
        missingDevice{0},staleFrame{0},other{0};
};
using AdjacentCounts=std::array<std::uint64_t,static_cast<std::size_t>(AdjacentReason::count)>;

template<class DevicePtr,class ReadingPtr,class Extra> class PublishedState {
public:
    struct Data {
        std::map<std::uint64_t,DevicePtr> devices;
        std::map<std::uint64_t,ReadingPtr> latest;
        std::vector<std::uint64_t> readable; // observations réussies du dernier poll publié
        gi_sdl::History<ReadingPtr> history;
        AdjacentCounts nextCounts{},previousCounts{};
        Extra extra{};
    };
    // Vue propriétaire sans verrou : uniquement les collections que seul le
    // propriétaire mute (invariant 3). counts/extra volontairement absents.
    struct OwnerView {
        const std::map<std::uint64_t,DevicePtr>& devices;
        const std::map<std::uint64_t,ReadingPtr>& latest;
        const std::vector<std::uint64_t>& readable;
        const gi_sdl::History<ReadingPtr>& history;
    };
    static constexpr std::uint64_t staleUs=500000u;
private:
    mutable std::mutex lock_;
    Data data_;
    std::atomic<bool> closed_{false};
    std::atomic<std::uint64_t> lastFrame_{0};
public:
    ReadCounters counters;

    bool closed() const noexcept {return closed_.load();}
    // Équivalent de `closed=true` (0.1.0 l. 766) : hors verrou, puis le
    // propriétaire vide l'état via locked(). Un lecteur déjà sous verrou
    // termine sur l'état encore cohérent ; les suivants voient closed.
    void close() noexcept {closed_=true;}

    // Section critique courte, n'importe quel thread (refresh, queueMotor,
    // drainHeld, shutdown). Retourne ce que retourne f.
    template<class F> decltype(auto) locked(F&& f) {
        static_assert(!std::is_reference_v<std::invoke_result_t<F,Data&>>, "Do not return a reference to protected state");
        std::lock_guard<std::mutex> guard(lock_);
        return std::forward<F>(f)(data_);
    }
    // À appeler par le propriétaire DANS locked(), à la fin de la publication
    // (0.1.0 l. 599).
    void markFrame(std::uint64_t stamp) noexcept {lastFrame_=stamp;}

    OwnerView ownerView() const noexcept {
        return {data_.devices,data_.latest,data_.readable,data_.history};
    }

    // Corps de Runtime::readDispatch (0.1.0 l. 333-348), inchangé :
    // fraîcheur 500 ms, classement des échecs, compteurs.
    template<class Now,class F> std::int32_t read(const ReadStatus& s,Now&& now,F&& f) {
        std::lock_guard<std::mutex> guard(lock_);
        if(closed_)return s.disconnected;
        const auto stamp=lastFrame_.load();
        if(!stamp||now()-stamp>staleUs){++counters.errors;++counters.staleFrame;return s.stale;}
        const std::int32_t result=std::forward<F>(f)(data_);
        if(result>=0)++counters.reads;
        else if(result==s.readingNotFound)++counters.noReading;
        else {
            ++counters.errors;
            if(result==s.referenceTooOld)++counters.oldReference;
            else if(result==s.deviceNotFound||result==s.deviceDisconnected)++counters.missingDevice;
            else ++counters.other;
        }
        return result;
    }
};

// ---- Sélections pures, appelées sous verrou (via read) ----------------------
// DeviceOf : lecture -> pointeur brut de son périphérique, SANS AddRef.
// En 0.1.0, epochFor appelait GetDevice (AddRef+Release atomiques) pour
// chaque entrée d'historique (jusqu'à 512) : même résultat, sans atomiques.
constexpr std::uint64_t unknownEpoch=UINT64_MAX;
template<class Data,class Raw,class DeviceOf>
std::uint64_t epochFor(const Data& d,const Raw* device,bool includeHistory,DeviceOf&& deviceOf) noexcept {
    if(!device)return 0;
    for(const auto& item:d.devices)if(device==static_cast<const Raw*>(item.second.get()))return item.first;
    if(includeHistory)for(const auto& e:d.history.entries())
        if(device==deviceOf(e.value))return e.snapshot.epoch;
    return unknownEpoch;
}
// 0.1.0 l. 635-637 : lecture la plus récente parmi les générations lisibles.
// 1.5: accept() restricts to readings of the requested input kinds.
template<class Data,class Accept=AcceptAll>
const typename decltype(Data::latest)::mapped_type* selectCurrent(const Data& d,std::uint64_t epoch,Accept accept={}) noexcept {
    const typename decltype(Data::latest)::mapped_type* result=nullptr;
    for(const auto& item:d.latest)
        if((!epoch||item.first==epoch)&&accept(item.second)&&std::find(d.readable.begin(),d.readable.end(),item.first)!=d.readable.end())
            if(!result||item.second->snapshot().order>(*result)->snapshot().order)result=&item.second;
    return result;
}
// 0.1.0 l. 653-656 : recherche adjacente + compteur de raison (sous verrou).
template<class Data,class Reference,class Identity,class Accept=AcceptAll>
auto selectAdjacent(Data& d,Reference reference,std::uint64_t epoch,bool next,bool count,Identity&& identity,Accept accept={}) noexcept {
    const bool fresh=epoch&&std::find(d.readable.begin(),d.readable.end(),epoch)!=d.readable.end();
    const auto result=findAdjacent(d.history,d.latest,reference,epoch,next,fresh,identity,accept);
    if(count)++(next?d.nextCounts:d.previousCounts)[static_cast<std::size_t>(result.reason)];
    return result;
}
// 0.1.0 l. 666-667 : temporel borné par la dernière observation confirmée.
template<class Data>
const typename decltype(Data::latest)::mapped_type* selectTemporal(const Data& d,std::uint64_t timestamp,std::uint64_t epoch) noexcept {
    const auto* found=d.history.atOrBefore(timestamp,epoch);
    if(!found||!found->value->permitsTemporal(timestamp))return nullptr;
    return &found->value;
}
}
