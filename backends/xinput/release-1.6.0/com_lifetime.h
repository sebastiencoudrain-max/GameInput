#pragma once

#include <unknwn.h>
#include <atomic>
#include <limits>

// Internal ownership helpers for the v0 implementation. A singleton or a
// device/legacy reading embedded in a binding retains one owner reference.
// Client references cannot destroy those objects. Heap snapshots retain their
// existing independent zero-deletes-this counter in dllmain.cpp.
namespace com_lifetime
{
    inline ULONG RetainAnchored(std::atomic<ULONG>& refs) noexcept
    {
        constexpr ULONG maximum = (std::numeric_limits<ULONG>::max)();
        ULONG count = refs.load(std::memory_order_relaxed);
        for (;;)
        {
            // Saturation is defensive: never wrap to zero if a client leaks
            // an unreasonable number of references. A saturated count is sticky.
            if (count == maximum) return maximum;
            if (refs.compare_exchange_weak(count, count + 1,
                    std::memory_order_relaxed, std::memory_order_relaxed))
                return count + 1;
        }
    }

    inline ULONG ReleaseAnchored(std::atomic<ULONG>& refs) noexcept
    {
        constexpr ULONG maximum = (std::numeric_limits<ULONG>::max)();
        ULONG count = refs.load(std::memory_order_relaxed);
        for (;;)
        {
            // The internal owner reference is never released by client code.
            if (count <= 1 || count == maximum) return count;
            if (refs.compare_exchange_weak(count, count - 1,
                    std::memory_order_acq_rel, std::memory_order_relaxed))
                return count - 1;
        }
    }

    template<typename Interface>
    HRESULT QuerySingleInterface(Interface* object, REFIID iid, void** result) noexcept
    {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (IsEqualIID(iid, __uuidof(IUnknown)))
            *result = static_cast<IUnknown*>(object);
        else if (IsEqualIID(iid, __uuidof(Interface)))
            *result = object;
        else
            return E_NOINTERFACE;
        object->AddRef();
        return S_OK;
    }
}
