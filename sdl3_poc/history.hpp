#pragma once
#include "core.hpp"
#include <deque>
#include <limits>
#include <utility>

namespace gi_sdl {
// Bounded globally ordered journal. Values may own immutable COM snapshots;
// the portable index knows only the observation identity and timestamp.
template<class T,std::size_t Limit=512> class History {
public:
    struct Entry { Snapshot snapshot; T value; };
private:
    static_assert(Limit>0);
    std::deque<Entry> entries_;
public:
    const auto& entries() const noexcept {return entries_;}
    bool append(Snapshot s,T value) {
        if(!s.order||(!entries_.empty()&&s.order<=entries_.back().snapshot.order))return false;
        entries_.push_back({s,std::move(value)});
        if(entries_.size()>Limit)entries_.pop_front();
        return true;
    }
    void clear() noexcept {entries_.clear();}
    const Entry* byOrder(std::uint64_t order) const noexcept {
        for(const auto& e:entries_)if(e.snapshot.order==order)return &e;
        return nullptr;
    }
    const Entry* adjacent(std::uint64_t order,std::uint64_t epoch,bool next) const noexcept {
        if(!byOrder(order))return nullptr;
        if(next){
            for(const auto& e:entries_)
                if(e.snapshot.order>order&&(!epoch||e.snapshot.epoch==epoch))return &e;
        }else{
            for(auto it=entries_.rbegin();it!=entries_.rend();++it)
                if(it->snapshot.order<order&&(!epoch||it->snapshot.epoch==epoch))return &*it;
        }
        return nullptr;
    }
    const Entry* atOrBefore(std::uint64_t timestamp,std::uint64_t epoch) const noexcept {
        for(auto it=entries_.rbegin();it!=entries_.rend();++it)
            if(it->snapshot.epoch==epoch&&it->snapshot.timestamp<=timestamp)return &*it;
        return nullptr;
    }
};
}
