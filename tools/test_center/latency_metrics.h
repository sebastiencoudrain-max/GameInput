#pragma once
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>
#include <vector>

namespace latency
{
    struct Distribution
    {
        double mean = 0, p50 = 0, p95 = 0, p99 = 0, maximum = 0;
    };

    // Nearest-rank percentiles. Samples are microseconds.
    inline Distribution Summarize(std::vector<double> values)
    {
        if (values.empty()) return {};
        std::sort(values.begin(), values.end());
        auto percentile = [&](double fraction) {
            return values[static_cast<size_t>(std::ceil(fraction * values.size())) - 1];
        };
        return {std::accumulate(values.begin(), values.end(), 0.0) / values.size(),
            percentile(0.50), percentile(0.95), percentile(0.99), values.back()};
    }

    struct Measurements
    {
        std::vector<double> success;
        std::vector<double> unsuccessful;
    };

    template<class Operation, class Stop>
    bool Measure(unsigned count, Operation operation, Stop stop, Measurements& result)
    {
        LARGE_INTEGER frequency{};
        if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0)
            return false;
        result.success.clear();
        result.unsuccessful.clear();
        result.success.reserve(count);
        result.unsuccessful.reserve(count);
        // Warm the execution path without including it in the distribution.
        for (unsigned i = 0; i < 128 && !stop(); ++i)
            operation();
        for (unsigned i = 0; i < count && !stop(); ++i)
        {
            LARGE_INTEGER begin{}, end{};
            if (!QueryPerformanceCounter(&begin)) return false;
            const bool available = operation();
            if (!QueryPerformanceCounter(&end) || end.QuadPart < begin.QuadPart)
                return false;
            const double us = (end.QuadPart - begin.QuadPart) * 1000000.0 / frequency.QuadPart;
            (available ? result.success : result.unsuccessful).push_back(us);
        }
        return true;
    }

    inline void PrintDistribution(const char* label, const std::vector<double>& values)
    {
        if (values.empty())
        {
            std::printf("  %s: n=0 (no samples)\n", label);
            return;
        }
        const auto d = Summarize(values);
        std::printf("  %s: n=%zu mean=%.3f us p50=%.3f us p95=%.3f us p99=%.3f us max=%.3f us\n",
            label, values.size(), d.mean, d.p50, d.p95, d.p99, d.maximum);
    }

    inline void Print(const char* label, const Measurements& result)
    {
        std::printf("%s\n", label);
        PrintDistribution("successful", result.success);
        PrintDistribution("no reading / unsuccessful", result.unsuccessful);
    }
}
