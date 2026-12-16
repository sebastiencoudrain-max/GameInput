#pragma once
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <memory>
#include <thread>
#include <type_traits>
#include <utility>

namespace gi_sdl {
enum class DispatchStatus { ok,full,closed };
template<class R> struct DispatchReply { DispatchStatus status=DispatchStatus::closed;R value{}; };

// A bounded synchronous mailbox. The worker exclusively owns the backend.
// Caller-owned input/output memory remains valid until invoke returns; no
// timed-out operation is left queued. No mailbox lock spans user work.
template<std::size_t Limit=128> class OwnerLoop {
    static_assert(Limit>0);
    using Clock=std::chrono::steady_clock;
    std::mutex lock_;
    std::condition_variable changed_;
    std::deque<std::function<void()>> queue_;
    std::thread worker_;
    bool accepting_=false,ready_=false,started_=false;
    inline static thread_local const OwnerLoop* current_=nullptr;
public:
    OwnerLoop()=default;
    OwnerLoop(const OwnerLoop&)=delete;
    OwnerLoop& operator=(const OwnerLoop&)=delete;
    ~OwnerLoop(){stop();}
    bool owns() const noexcept {return current_==this;}
    // Lifecycle calls are serialized externally. Init/finish run on owner;
    // a throwing initializer is a failed startup and may not publish state.
    bool start(std::chrono::milliseconds period,std::function<bool()> init,
        std::function<void()> tick,std::function<void()> finish) {
        if(worker_.joinable()||started_||period.count()<=0)return false;
        started_=true;
        worker_=std::thread([this,period,init=std::move(init),tick=std::move(tick),finish=std::move(finish)]{
            current_=this;
            bool initialized=false;
            try{initialized=init();}catch(...){}
            {
                std::lock_guard<std::mutex> guard(lock_);
                accepting_=initialized;ready_=true;
            }
            changed_.notify_all();
            if(initialized){
                auto next=Clock::now()+period;
                for(;;){
                    std::function<void()> task;
                    bool pump=false;
                    {
                        std::unique_lock<std::mutex> guard(lock_);
                        changed_.wait_until(guard,next,[&]{return !accepting_||!queue_.empty();});
                        if(!accepting_&&queue_.empty())break;
                        // Interleave periodic work with requests, even when
                        // the mailbox is continuously populated.
                        if(accepting_&&Clock::now()>=next)pump=true;
                        if(!queue_.empty()){
                            task=std::move(queue_.front());queue_.pop_front();
                            changed_.notify_all();
                        }
                    }
                    if(pump){try{tick();}catch(...){}next=Clock::now()+period;}
                    if(task)task(); // packaged_task captures caller exceptions
                }
                try{finish();}catch(...){}
            }
            current_=nullptr;
        });
        bool ok=false;
        {
            std::unique_lock<std::mutex> guard(lock_);
            changed_.wait(guard,[&]{return ready_;});ok=accepting_;
        }
        if(!ok)worker_.join();
        return ok;
    }
    template<class F,class R=std::invoke_result_t<F>> DispatchReply<R> invoke(F&& f,bool waitForRoom=false) {
        static_assert(!std::is_void_v<R>);
        if(owns())return {DispatchStatus::ok,std::forward<F>(f)()};
        auto work=std::make_shared<std::packaged_task<R()>>(std::forward<F>(f));
        auto result=work->get_future();
        {
            std::unique_lock<std::mutex> guard(lock_);
            if(waitForRoom)changed_.wait(guard,[&]{return !accepting_||queue_.size()<Limit;});
            if(!accepting_)return {DispatchStatus::closed,{}};
            if(queue_.size()>=Limit)return {DispatchStatus::full,{}};
            queue_.emplace_back([work]{(*work)();});
        }
        changed_.notify_one();
        return {DispatchStatus::ok,result.get()};
    }
    bool stop() noexcept {
        if(owns())return false;
        {
            std::lock_guard<std::mutex> guard(lock_);
            accepting_=false;
        }
        changed_.notify_all();
        if(worker_.joinable())worker_.join();
        return true;
    }
};
}
