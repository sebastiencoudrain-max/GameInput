#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "../../../backends/xinput/integration/gamepad_conversion.h"
#include <cassert>
#include <cmath>
#include <cstdio>

int main()
{
    const struct { WORD xinput; GameInputGamepadButtons gameinput; } buttons[] = {
        {XINPUT_GAMEPAD_A, GameInputGamepadA},
        {XINPUT_GAMEPAD_B, GameInputGamepadB},
        {XINPUT_GAMEPAD_X, GameInputGamepadX},
        {XINPUT_GAMEPAD_Y, GameInputGamepadY},
        {XINPUT_GAMEPAD_START, GameInputGamepadMenu},
        {XINPUT_GAMEPAD_BACK, GameInputGamepadView},
        {XINPUT_GAMEPAD_DPAD_UP, GameInputGamepadDPadUp},
        {XINPUT_GAMEPAD_DPAD_DOWN, GameInputGamepadDPadDown},
        {XINPUT_GAMEPAD_DPAD_LEFT, GameInputGamepadDPadLeft},
        {XINPUT_GAMEPAD_DPAD_RIGHT, GameInputGamepadDPadRight},
        {XINPUT_GAMEPAD_LEFT_SHOULDER, GameInputGamepadLeftShoulder},
        {XINPUT_GAMEPAD_RIGHT_SHOULDER, GameInputGamepadRightShoulder},
        {XINPUT_GAMEPAD_LEFT_THUMB, GameInputGamepadLeftThumbstick},
        {XINPUT_GAMEPAD_RIGHT_THUMB, GameInputGamepadRightThumbstick}
    };
    XINPUT_STATE source = {};
    GameInputGamepadState target = {};
    // All possible input masks, including reserved bits and simultaneous buttons.
    for (unsigned mask = 0; mask <= 0xffff; ++mask)
    {
        source.Gamepad.wButtons = static_cast<WORD>(mask);
        GameInputGamepadButtons expected = GameInputGamepadNone;
        for (const auto& button : buttons)
            if ((mask & button.xinput) != 0)
                expected |= button.gameinput;
        ConvertXInputToGameInput(source, &target);
        assert(target.buttons == expected);
    }
    source.Gamepad.wButtons = 0;
    source.Gamepad.sThumbLX = -32768;
    source.Gamepad.sThumbLY = 32767;
    source.Gamepad.sThumbRX = -16384;
    source.Gamepad.sThumbRY = 0;
    ConvertXInputToGameInput(source, &target);
    assert(target.buttons == GameInputGamepadNone);
    assert(target.leftThumbstickX == -1.0f);
    assert(target.leftThumbstickY == 1.0f);
    assert(target.rightThumbstickX == -0.5f);
    assert(target.rightThumbstickY == 0.0f);
    for (unsigned i = 0; i <= 255; ++i)
    {
        source.Gamepad.bLeftTrigger = static_cast<BYTE>(i);
        source.Gamepad.bRightTrigger = static_cast<BYTE>(255 - i);
        ConvertXInputToGameInput(source, &target);
        assert(std::fabs(target.leftTrigger - i / 255.0f) < 0.000001f);
        assert(std::fabs(target.rightTrigger - (255 - i) / 255.0f) < 0.000001f);
    }
    std::puts("Gamepad conversion tests passed (65536 button masks, 256 trigger values)");
    return 0;
}
