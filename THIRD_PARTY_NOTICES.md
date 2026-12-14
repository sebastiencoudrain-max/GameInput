# Third-party notices / Mentions relatives aux composants tiers

This document records the licenses and provenance identified in the source tree. It is not a blanket grant of rights to redistribute Microsoft components.

Ce document recense les licences et la provenance identifiées dans les sources. Il ne constitue pas une autorisation générale de redistribution des composants Microsoft.

## GameInput2XInput

- Upstream: https://github.com/andrew-ld/gameinput2xinput
- Project license: GNU General Public License, version 3 (see [LICENSE](LICENSE)).
- This fork retains upstream copyright notices and records modifications in [CHANGELOG.md](CHANGELOG.md). The matching source revision is identified in each CI package by SOURCE.txt.

## AixLog 1.5.0

- File: `aixlog.hpp` (header-only logging library).
- Upstream: https://github.com/badaix/aixlog
- License text at the referenced release: https://github.com/badaix/aixlog/blob/v1.5.0/LICENSE

The complete MIT license notice follows.

```text
MIT License

Copyright (c) 2017-2021 Johannes Pohl

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Special K

The XInput-to-GameInput conversion in `gamepad_conversion.h` (previously `dllmain.cpp`) acknowledges code from Special K. The referenced source revision carries GNU GPL version 3; see the project [LICENSE](LICENSE) and original sources:

- https://github.com/SpecialKO/SpecialK/blob/245e0c06b4cc2785972a35adbe0b4d1552a83b5b/src/input/game_input.cpp#L1859
- https://github.com/SpecialKO/SpecialK/blob/245e0c06b4cc2785972a35adbe0b4d1552a83b5b/LICENSE

## Microsoft GameInput declarations

The inherited `gameinput.h` starts with: Copyright (c) Microsoft Corporation. All rights reserved.

The precise origin, version and redistribution terms of this specific inherited file have not yet been established. New Microsoft.GameInput NuGet releases identify their public headers and static import library as MIT-licensed, but that does not establish the terms for this particular older copy. Do not silently relabel it or replace it with a newer ABI in the 1.1.0 stabilization branch.

- https://www.nuget.org/packages/Microsoft.GameInput
- https://learn.microsoft.com/en-us/gaming/gdk/docs/features/common/input/overviews/input-version-interop

This compatibility DLL does not bundle Microsoft's official GameInput runtime.

## Microsoft Visual C++ / Windows SDK / XInput

Release builds use Microsoft Visual Studio 2022 (MSVC v143) with the C/C++ runtime statically linked (/MT). Windows SDK declarations and the XInput import library are used at build time. XInput and other Windows system DLLs remain external runtime components supplied by Windows or Wine/Proton; they are not shipped in our packages.

Microsoft components remain subject to their own terms, including applicable Visual Studio redistribution terms. The project maintainer has confirmed that the applicable redistribution conditions are considered satisfied for this project (14 December 2026). This is a maintainer assertion, not an independent legal determination; the original copyright notices and applicable license terms remain in effect.

- https://learn.microsoft.com/en-us/visualstudio/releases/2022/redistribution
- https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files

## Scope

SDL2 and SDL3 are not included in the 1.1.0 XInput build. Any future SDL3 dependency and its notices belong to the separate `gameinput2sdl3` branch.

## Experimental Steam Input adapter (gameinput2steaminput branch)

Inspired by Monkatraz's proposal: https://github.com/andrew-ld/gameinput2xinput/pull/6 . The adapter uses separately declared public flat API signatures, not bundled Steamworks SDK source or DLLs. Steam and Steam Input remain governed by Valve's applicable terms. Public API documentation: https://partner.steamgames.com/doc/api/ISteamInput .
