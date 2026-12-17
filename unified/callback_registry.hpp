#pragma once
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

namespace unified {
// Unified-specific lifecycle contract for archived GameInput v0/v1.
// Derived from the pinned SDL3 registry; the imported subtree is untouched.
// Delivery remains owner-thread serialized; cancellation may come from
// another client thread. No registry lock is held during user callbacks.
template<class Event,std::size_t Limit=128> class CallbackRegistry {
public:
    using Scope=std::shared_ptr<int>;
    using Function=std::function<void(std::uint64_t,const Event&)>;
    struct WaitDiagnostic {
        void (*report)(std::uint64_t token,std::uint64_t elapsedMs,void* context) noexcept=nullptr;
        void* context=nullptr;
        std::chrono::milliseconds first{5000},repeat{30000};
    };
private:
    struct Entry {std::weak_ptr<int> scope;Function fn;bool active=true;bool retire=false;};
    mutable std::mutex lock_;
    std::condition_variable changed_;
    std::map<std::uint64_t,std::shared_ptr<Entry>> entries_;
    std::uint64_t next_=0,current_=0;
    bool busy_=false,quotaReported_=false;
    std::thread::id delivering_;
    void prune() {
        for(auto it=entries_.begin();it!=entries_.end();)
            if(it->first!=current_&&it->second->scope.expired())it=entries_.erase(it);else ++it;
    }
    std::uint64_t resolve(std::uint64_t token)const noexcept {
        return token==UINT64_MAX?(delivering_==std::this_thread::get_id()?current_:0):token;
    }
    bool call(std::uint64_t token,const std::shared_ptr<Entry>& entry,const Event& event) noexcept {
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(!entry->active||entry->scope.expired())return true;
            current_=token;
        }
        bool ok=true;
        try{entry->fn(token,event);}catch(...){ok=false;}
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(!ok)entry->active=false;
            current_=0;
            if(entry->retire||entry->scope.expired())entries_.erase(token);
        }
        changed_.notify_all();return ok;
    }
    struct Guard {
        CallbackRegistry& owner;
        explicit Guard(CallbackRegistry& r):owner(r){}
        ~Guard(){std::lock_guard<std::mutex> guard(owner.lock_);owner.busy_=false;owner.delivering_={};}
    };
public:
    bool busy()const noexcept{std::lock_guard<std::mutex> guard(lock_);return busy_;}
    std::uint64_t add(const Scope& scope,Function fn,bool* quotaWarning=nullptr) {
        std::lock_guard<std::mutex> guard(lock_);
        if(quotaWarning)*quotaWarning=false;
        if(busy_||!scope||!fn)return 0;
        prune();
        if(entries_.size()>=Limit){
            if(quotaWarning)*quotaWarning=!quotaReported_;
            quotaReported_=true;return 0;
        }
        quotaReported_=false;
        if(next_==UINT64_MAX-1)return 0;
        auto token=++next_;
        entries_.emplace(token,std::make_shared<Entry>(Entry{scope,std::move(fn),true,false}));
        return token;
    }
    void stop(const Scope& scope,std::uint64_t token) noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        const auto it=entries_.find(resolve(token));
        if(it!=entries_.end()&&it->second->scope.lock()==scope)it->second->active=false;
    }
private:
    bool removeImpl(const Scope& scope,std::uint64_t token,std::uint64_t timeoutUs,bool indefinite,WaitDiagnostic diagnostic={}) noexcept {
        std::unique_lock<std::mutex> guard(lock_);
        // The archived v0/v1 API requires unregistration outside a callback.
        // Stop is available from inside the callback, including CURRENT token.
        if(current_&&delivering_==std::this_thread::get_id())return false;
        token=resolve(token);
        auto it=entries_.find(token);
        if(it==entries_.end()||it->second->scope.lock()!=scope)return false;
        it->second->active=false;
        if(token==current_){
            const auto done=[&]{return token!=current_;};
            if(indefinite){
                if(!diagnostic.report)changed_.wait(guard,done);
                else{
                    using Clock=std::chrono::steady_clock;
                    const auto started=Clock::now();
                    auto interval=std::max(diagnostic.first,std::chrono::milliseconds(1));
                    while(!done()&&!changed_.wait_for(guard,interval,done)){
                        const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-started).count();
                        // Diagnostics must not hold the registry lock or change
                        // cancellation semantics, even if logging is slow.
                        guard.unlock();
                        diagnostic.report(token,static_cast<std::uint64_t>(elapsed),diagnostic.context);
                        guard.lock();
                        interval=std::max(diagnostic.repeat,std::chrono::milliseconds(1));
                    }
                }
            }
            else{
                // Respect the entire requested timeout, including UINT64_MAX.
                // Bounded wait slices avoid chrono overflow with huge inputs.
                using Clock=std::chrono::steady_clock;
                const auto started=Clock::now();
                while(!done()){
                    const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-started).count();
                    const auto spent=elapsed>0?static_cast<std::uint64_t>(elapsed):0u;
                    if(spent>=timeoutUs)return false;
                    const auto slice=std::min<std::uint64_t>(timeoutUs-spent,1000000u);
                    changed_.wait_for(guard,std::chrono::microseconds(static_cast<std::int64_t>(slice)),done);
                }
            }
        }
        // A timed-out unregister retains the inactive token for a later retry.
        // Concurrent duplicate unregisters cannot both claim success.
        return entries_.erase(token)!=0;
    }
public:
    bool remove(const Scope& scope,std::uint64_t token,std::uint64_t timeoutUs=0) noexcept {
        return removeImpl(scope,token,timeoutUs,false);
    }
    bool removeWait(const Scope& scope,std::uint64_t token,WaitDiagnostic diagnostic={}) noexcept {
        return removeImpl(scope,token,0,true,diagnostic);
    }
    bool deliver(const Event& event) {
        std::vector<std::pair<std::uint64_t,std::shared_ptr<Entry>>> snapshot;
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(busy_)return false;
            prune();snapshot.assign(entries_.begin(),entries_.end());
            busy_=true;delivering_=std::this_thread::get_id();
        }
        Guard guard(*this);
        bool ok=true;
        for(const auto& item:snapshot)if(!call(item.first,item.second,event))ok=false;
        return ok;
    }
    bool enumerate(std::uint64_t token,const Event& event) noexcept {
        std::shared_ptr<Entry> entry;
        {
            std::lock_guard<std::mutex> guard(lock_);
            if(busy_)return false;
            auto it=entries_.find(token);
            if(it==entries_.end())return true;
            entry=it->second;busy_=true;delivering_=std::this_thread::get_id();
        }
        Guard guard(*this);return call(token,entry,event);
    }
    bool removeScope(const Scope& scope) noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        bool admitted=false;
        for(auto it=entries_.begin();it!=entries_.end();){
            if(it->second->scope.lock()!=scope){++it;continue;}
            it->second->active=false;
            // The in-flight invocation holds its entry until its epilogue.
            if(it->first==current_){admitted=true;it->second->retire=true;++it;continue;}
            it=entries_.erase(it);
        }
        return admitted;
    }
    void clear() noexcept {
        std::lock_guard<std::mutex> guard(lock_);
        if(!busy_)entries_.clear();
    }
};
}
