#include "../../../backends/xinput/integration/input_math.h"
#include <cassert>
#include <limits>

using namespace input_math;

int main()
{
    static_assert(NormalizeAxis(-32768) == -1.0f, "negative endpoint");
    static_assert(NormalizeAxis(32767) == 1.0f, "positive endpoint");
    static_assert(NormalizeAxis(0) == 0.0f, "center");
    static_assert(NormalizeAxis(-16384) == -0.5f, "negative midpoint");
    static_assert(MotorSpeed(0.0f, 0.0f) == 0, "stop");
    static_assert(MotorSpeed(0.5f, 0.5f) == 65535, "combined motors");
    static_assert(MotorSpeed(0.8f, 0.8f) == 65535, "saturation");
    static_assert(MotorSpeed(-1.0f, 1.0f) == 65535, "negative input");
    static_assert(MotorSpeed(0.5f, 0.0f) == 32768, "rounding");
    static_assert(ClassicRumble(0, 0, 0, 0).low == 0 && ClassicRumble(0, 0, 0, 0).high == 0, "stop both motors");
    static_assert(ClassicRumble(1, 0, 0, 0).low == 65535 && ClassicRumble(1, 0, 0, 0).high == 0, "low motor only");
    static_assert(ClassicRumble(0, 1, 0, 0).low == 0 && ClassicRumble(0, 1, 0, 0).high == 65535, "high motor only");
    static_assert(ClassicRumble(0, 0, 1, 0).low == 65535 && ClassicRumble(0, 0, 1, 0).high == 0, "left trigger folds left");
    static_assert(ClassicRumble(0, 0, 0, 1).low == 0 && ClassicRumble(0, 0, 0, 1).high == 65535, "right trigger folds right");
    static_assert(ClassicRumble(1, 1, 1, 1).low == 65535 && ClassicRumble(1, 1, 1, 1).high == 65535, "both saturate");
    static_assert(CounterToMicroseconds(15, 10) == 1500000, "clock conversion");
    static_assert(CounterToMicroseconds(1, 0) == 0, "invalid frequency");
    static_assert(CounterToMicroseconds(10000001, 10000000) == 1000000, "fraction");
    assert(MotorSpeed(std::numeric_limits<float>::quiet_NaN(), 0.0f) == 0);
    assert(MotorSpeed(std::numeric_limits<float>::infinity(), 0.0f) == 65535);
    assert(MotorSpeed(-std::numeric_limits<float>::infinity(), 0.0f) == 0);
    const auto asymmetric = ClassicRumble(0.25f, 0.5f, 0.25f, 0.0f);
    assert(asymmetric.low == 32768 && asymmetric.high == 32768);
    const auto invalid = ClassicRumble(std::numeric_limits<float>::quiet_NaN(), -1.0f, 1.0f, 0.0f);
    assert(invalid.low == 65535 && invalid.high == 0);
    float previous = -1.0f;
    for (int i = -32768; i <= 32767; ++i)
    {
        const auto axis = NormalizeAxis(static_cast<std::int16_t>(i));
        assert(axis >= -1.0f && axis <= 1.0f);
        assert(axis >= previous);
        previous = axis;
    }
    return 0;
}
