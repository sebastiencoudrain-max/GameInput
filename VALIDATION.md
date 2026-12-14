# 1.1.0 — Validation checklist / Plan de recette

## Scope

Conservative XInput release, one emulated gamepad. No SDL3, new ABI, multiple controllers or COM lifetime redesign. The original working DLL remains the rollback reference.

## Automated checks (both x86 and x64)

- [x] Latest tested 1.1.0 build compiles in Release with MSVC v143 and /MT.
- [x] Input math tests pass (axes, both rumble channels, saturation, stops, clock).
- [x] All 65,536 XInput button masks and 256 values of each trigger pass.
- [x] DLL loads, exports GameInputCreate, handles supported API/error paths, and unloads with logging both on and off.
- [x] DUMPBIN import audit passes: KERNEL32.dll and XINPUT1_4.dll only, no dynamic CRT or unexpected imports.
- [x] File version 1.1.0.0, checksum, source link and notices present in packages.

The baseline static build, commit 26161d185edcebd00d8b66d294dd602bf2e35fb3, passed all then-existing CI checks on both architectures: https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49276754005 . The final pre-promotion 1.1.0 build at 7f4cc00aed44b271c0b8f5f5d3736d483ac8747d passed the complete x86/x64 suite: https://github.com/sebastiencoudrain-max/gameinput2xinput/actions/runs/49282925923 .

## Post-release controlled tests / Recette contrôlée après publication

Record the tested commit, Wine/Proton version, game, controller and result. Never overwrite the only working DLL.

- [ ] Back up the existing working gameinput.dll and preserve the game's existing Wine DLL overrides.
- [ ] Install the candidate matching the game architecture and verify SHA256.txt.
- [ ] RENNSPORT: start game and confirm controller input in menus and while driving (all buttons, sticks, triggers).
- [ ] Test classic low/high motor vibration, trigger effects folded into the corresponding main motors, simultaneous effects and stopping vibration when the game requests it. Confirm no vibration is routed to a different slot during disconnect/reconnect.
- [ ] Disconnect and reconnect a controller; verify polling resumes. This does not imply real hotplug callbacks or persistent device identity.
- [ ] Test USB and Bluetooth controllers separately; one controller at a time is supported.
- [ ] Start with no controller, then connect one during play; record whether the game's existing virtual-device discovery permits input.
- [ ] Verify game launch, normal exit and repeated launches with logging enabled and disabled.
- [ ] Compare with upstream 1.0.3 in RENNSPORT; test Stalker 2 and Kingdom Come: Deliverance II if available.
- [ ] Verify behavior in a clean compatible Wine prefix if possible; games may still require their own dependencies.
- [ ] Record any failures and restore the old DLL if needed.

## Release decision

On 14 December 2026 the maintainer explicitly accepted 1.1.0 as functional and authorized stable release on master. Controlled physical tests are intentionally deferred, not waived or reported as passed. Record each game/controller/transport/runner result in docs/COMPATIBILITY.md as supplied by the maintainer. Stable fixes require review; new features belong in dev.
