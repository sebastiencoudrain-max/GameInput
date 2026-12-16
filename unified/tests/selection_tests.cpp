#include "../selection.hpp"
#include <iostream>
using namespace unified;
int main() {
    static_assert(parseMode(L"XInput")==Mode::xinput);
    static_assert(parseMode(L"sdl3")==Mode::sdl3);
    static_assert(parseMode(L"SDL3")==Mode::sdl3);
    static_assert(parseMode(L"")==Mode::invalid);
    static_assert(parseMode(L"auto")==Mode::invalid);
    static_assert(parseMode(L"hybrid")==Mode::invalid);
    static_assert(parseMode(L"xinput,sdl3")==Mode::invalid);
    std::cout<<"exclusive backend mode parsing PASS\n";
}
