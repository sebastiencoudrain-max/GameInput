#pragma once
// Shared C++17 value/lifecycle contract, imported verbatim with the pinned SDL3
// source. This header requires neither the SDL SDK nor a Windows import library.
// Keep the upstream types identical until a reviewed extraction in both branches.
#include "../backends/sdl3/sdl3_poc/backend_contract.hpp"
namespace gameinput_backend = gi_sdl;
