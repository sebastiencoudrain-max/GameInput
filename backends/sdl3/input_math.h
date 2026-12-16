#pragma once
#include <cstdint>

namespace input_math
{
    constexpr float NormalizeAxis(std::int16_t value) noexcept
    {
        return value < 0 ? value / 32768.0f : value / 32767.0f;
    }

    // Treat NaN and negative values as zero; saturate values above one.
    constexpr float ClampUnit(float value) noexcept
    {
        return !(value > 0.0f) ? 0.0f : (value >= 1.0f ? 1.0f : value);
    }

    constexpr std::uint16_t MotorSpeed(float mainMotor, float triggerMotor) noexcept
    {
        return static_cast<std::uint16_t>(
            ClampUnit(ClampUnit(mainMotor) + ClampUnit(triggerMotor)) * 65535.0f + 0.5f);
    }

    constexpr std::uint64_t CounterToMicroseconds(std::uint64_t counter,
                                                  std::uint64_t frequency) noexcept
    {
        // Split seconds and remainder to avoid multiplying the entire QPC value.
        return frequency == 0 ? 0 :
            (counter / frequency) * 1000000ULL +
            ((counter % frequency) * 1000000ULL) / frequency;
    }
}
