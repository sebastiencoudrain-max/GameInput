// Independent compare with the historical SDK checked into this branch.
// No factory, COM or DLL ABI is claimed by this value-layout check.
#define NOMINMAX
#include <windows.h>
#include "../gameinput.h"
#include "core.hpp"
#include <cstddef>
using namespace gi_sdl;
static_assert(sizeof(State)==sizeof(GameInputGamepadState));
static_assert(alignof(State)==alignof(GameInputGamepadState));
#define SAME(field) static_assert(offsetof(State,field)==offsetof(GameInputGamepadState,field))
SAME(buttons);SAME(leftTrigger);SAME(rightTrigger);SAME(leftThumbstickX);SAME(leftThumbstickY);
SAME(rightThumbstickX);SAME(rightThumbstickY);
#undef SAME
#define BIT(bit,sdk) static_assert(static_cast<unsigned>(bit)==static_cast<unsigned>(sdk))
BIT(Menu,GameInputGamepadMenu);BIT(View,GameInputGamepadView);
BIT(A,GameInputGamepadA);BIT(B,GameInputGamepadB);BIT(X,GameInputGamepadX);BIT(Y,GameInputGamepadY);
BIT(Up,GameInputGamepadDPadUp);BIT(Down,GameInputGamepadDPadDown);
BIT(Left,GameInputGamepadDPadLeft);BIT(Right,GameInputGamepadDPadRight);
BIT(LShoulder,GameInputGamepadLeftShoulder);BIT(RShoulder,GameInputGamepadRightShoulder);
BIT(LStick,GameInputGamepadLeftThumbstick);BIT(RStick,GameInputGamepadRightThumbstick);
#undef BIT
int main(){return 0;}
