// Thread-safe record of device-callback arrivals (portable, template over the
// device type so it is unit-tested on Linux with a fake device).
// Rules: the retained device pointer is published under a mutex; counters and
// statuses are read as one consistent snapshot; no device method (AddRef/Release)
// is called while the mutex is held; the retained reference is released exactly
// once, by releaseRetained(), after the callback is known to be unregistered.
#pragma once
#include <atomic>
#include <mutex>

namespace guided_v1
{
    template <class Device>
    class ArrivalBook
    {
    public:
        struct Snapshot
        {
            unsigned count = 0;
            unsigned long thread = 0;
            unsigned lastStatus = 0;
            unsigned previousStatus = 0;
            Device* device = nullptr; // borrowed from the book; do not Release
        };

        // Called from the GameInput callback thread (any thread, any time).
        void onArrival(Device* device, unsigned current, unsigned previous,
            unsigned long thread, bool connected)
        {
            if (!device) return;
            bool tookRef = false;
            if (connected && !hasDevice_.load(std::memory_order_acquire))
            {
                device->AddRef(); // outside the lock
                tookRef = true;
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                ++count_;
                thread_ = thread;
                last_ = current;
                previous_ = previous;
                if (tookRef && !device_)
                {
                    device_ = device;
                    hasDevice_.store(true, std::memory_order_release);
                    tookRef = false;
                }
            }
            if (tookRef) device->Release(); // lost the race: drop the extra reference
        }

        Snapshot snapshot() const
        {
            std::lock_guard<std::mutex> lock(mutex_);
            Snapshot s;
            s.count = count_; s.thread = thread_; s.lastStatus = last_;
            s.previousStatus = previous_; s.device = device_;
            return s;
        }

        // Call only once the callback registration is gone (or never existed).
        void releaseRetained()
        {
            Device* d = nullptr;
            {
                std::lock_guard<std::mutex> lock(mutex_);
                d = device_;
                device_ = nullptr;
                hasDevice_.store(false, std::memory_order_release);
            }
            if (d) d->Release();
        }

    private:
        mutable std::mutex mutex_;
        unsigned count_ = 0;
        unsigned long thread_ = 0;
        unsigned last_ = 0, previous_ = 0;
        Device* device_ = nullptr;
        std::atomic<bool> hasDevice_{false};
    };
}
