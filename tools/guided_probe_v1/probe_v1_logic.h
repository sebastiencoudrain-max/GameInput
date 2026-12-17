// Portable decision rules of the v1 probe (no Windows, no SDK header).
// Kept separate so the verdict policy is unit-tested on Linux.
#pragma once
#include "../guided_probe/guided_probe_core.h"

namespace guided_v1
{
    using guided::Tally;
    using guided::Verdict;

    // Interface-level step (load, factory, QI, identity, timestamp): a failure
    // is always a failure, whatever hardware is connected.
    inline Verdict interfaceStep(bool ok) { return ok ? Verdict::Pass : Verdict::Fail; }

    // Device-level step: with no controller the step cannot be judged, so it is
    // skipped (reason "no_device"), never failed. With a controller, it must succeed.
    inline Verdict deviceStep(bool devicePresent, bool ok)
    {
        if (!devicePresent) return Verdict::Skip;
        return ok ? Verdict::Pass : Verdict::Fail;
    }

    // Factory exported by name and by ordinal 1 must be the very same function.
    inline Verdict factoryOrdinal(bool nameFound, bool ordinalFound, bool sameAddress)
    {
        return (nameFound && ordinalFound && sameAddress) ? Verdict::Pass : Verdict::Fail;
    }

    // Step that depends on an earlier interface step that failed.
    inline Verdict dependency(bool prerequisiteOk, Verdict whenOk)
    {
        return prerequisiteOk ? whenOk : Verdict::Skip;
    }

    // 0 no failure, 1 DLL could not be loaded, 2 argument error, 3 at least one failure.
    inline int exitCode(const Tally& t, bool loadFailed, bool argumentError)
    {
        if (argumentError) return 2;
        if (loadFailed) return 1;
        return t.fail ? 3 : 0;
    }

    inline const char* skipReason(bool devicePresent, bool prerequisiteOk)
    {
        if (!prerequisiteOk) return "dependency";
        if (!devicePresent) return "no_device";
        return "";
    }
}
