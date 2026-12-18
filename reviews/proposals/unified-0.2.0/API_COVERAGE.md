# Couverture de la façade unifiée v0/v1 (générée)

Générée par `api_coverage.py` sur `unified/gameinput_unified.cpp` de `main` @ 0757fab (0.1.1-rc.1 intégrée par de6e3e5 ; même classement qu'en 0.1.0 be22f52). Ne pas éditer à la main. La colonne Preuves liste les fichiers de `tests/unified/` qui appellent une méthode de ce nom ; c'est un indice de couverture, pas une preuve de comportement, et elle ne distingue pas v0 de v1.

| Interface | Version | Méthode | État | Restriction | Preuves (tests du dépôt) |
|---|---|---|---|---|---|
| IGameInput | v0 | `CreateAggregateDevice` | not_implemented |  | — |
| IGameInput | v0 | `CreateDispatcher` | not_implemented |  | — |
| IGameInput | v1 | `CreateDispatcher` | not_implemented |  | — |
| IGameInput | v0 | `EnableOemDeviceSupport` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp` |
| IGameInput | v1 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp` |
| IGameInput | v0 | `FindDeviceFromObject` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromPlatformHandle` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v1 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v0 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+3) |
| IGameInput | v1 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+3) |
| IGameInput | v0 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v1 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v0 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` |
| IGameInput | v1 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` |
| IGameInput | v0 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp` |
| IGameInput | v1 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp` |
| IGameInput | v0 | `GetTemporalReading` | partial | borné par la dernière observation confirmée | `partial_facade_probe.cpp` |
| IGameInput | v0 | `RegisterDeviceCallback` | partial | Gamepad seulement ; autres kinds -> E_NOTIMPL | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v1 | `RegisterDeviceCallback` | partial | Gamepad seulement ; autres kinds -> E_NOTIMPL | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v0 | `RegisterGuideButtonCallback` | not_implemented |  | — |
| IGameInput | v0 | `RegisterKeyboardLayoutCallback` | not_implemented |  | — |
| IGameInput | v1 | `RegisterKeyboardLayoutCallback` | not_implemented |  | — |
| IGameInput | v0 | `RegisterReadingCallback` | partial | Gamepad, seuil 0 seulement (v0) | — |
| IGameInput | v1 | `RegisterReadingCallback` | partial | Gamepad, seuil 0 seulement (v0) | — |
| IGameInput | v1 | `RegisterSystemButtonCallback` | not_implemented |  | — |
| IGameInput | v0 | `SetFocusPolicy` | stub |  | — |
| IGameInput | v1 | `SetFocusPolicy` | stub |  | — |
| IGameInput | v0 | `StopCallback` | implemented |  | `facade_probe_v1.cpp` |
| IGameInput | v1 | `StopCallback` | implemented |  | `facade_probe_v1.cpp` |
| IGameInput | v0 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v1 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInputDevice | v0 | `AcquireExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `CreateForceFeedbackEffect` | not_implemented |  | — |
| IGameInputDevice | v1 | `CreateForceFeedbackEffect` | not_implemented |  | — |
| IGameInputDevice | v0 | `CreateRawDeviceReport` | not_implemented |  | — |
| IGameInputDevice | v0 | `ExecuteRawDeviceIoControl` | not_implemented |  | — |
| IGameInputDevice | v0 | `GetBatteryState` | partial | répond toujours Unknown | — |
| IGameInputDevice | v0 | `GetDeviceInfo` | partial | famille HID, usage 1/5, identité de session, labels Xbox | `facade_probe_v0.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `GetDeviceInfo` | partial | famille HID, usage 1/5, identité de session, labels Xbox | `facade_probe_v0.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v0 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `hybrid_facade_probe.cpp` |
| IGameInputDevice | v0 | `GetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `IsForceFeedbackMotorPoweredOn` | stub |  | — |
| IGameInputDevice | v1 | `IsForceFeedbackMotorPoweredOn` | stub |  | — |
| IGameInputDevice | v0 | `PowerOff` | stub |  | — |
| IGameInputDevice | v0 | `ReleaseExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `SendInputSynchronizationHint` | stub |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutput` | not_implemented |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutputWithResponse` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetForceFeedbackMotorGain` | stub |  | — |
| IGameInputDevice | v1 | `SetForceFeedbackMotorGain` | stub |  | — |
| IGameInputDevice | v0 | `SetHapticMotorState` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetInputSynchronizationState` | stub |  | — |
| IGameInputDevice | v0 | `SetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputReading | v0 | `GetArcadeStickState` | stub |  | — |
| IGameInputReading | v1 | `GetArcadeStickState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerAxisCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerAxisCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerAxisState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerAxisState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerButtonCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerButtonCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerButtonState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerButtonState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerSwitchCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerSwitchCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerSwitchState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerSwitchState` | stub |  | — |
| IGameInputReading | v0 | `GetDevice` | implemented |  | `facade_probe_v0.cpp` |
| IGameInputReading | v1 | `GetDevice` | implemented |  | `facade_probe_v0.cpp` |
| IGameInputReading | v0 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v1 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v0 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `history_facade_probe.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInputReading | v1 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `history_facade_probe.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInputReading | v0 | `GetInputKind` | implemented |  | — |
| IGameInputReading | v1 | `GetInputKind` | implemented |  | — |
| IGameInputReading | v0 | `GetKeyCount` | stub |  | — |
| IGameInputReading | v1 | `GetKeyCount` | stub |  | — |
| IGameInputReading | v0 | `GetKeyState` | stub |  | — |
| IGameInputReading | v1 | `GetKeyState` | stub |  | — |
| IGameInputReading | v0 | `GetMotionState` | stub |  | — |
| IGameInputReading | v0 | `GetMouseState` | stub |  | — |
| IGameInputReading | v1 | `GetMouseState` | stub |  | — |
| IGameInputReading | v0 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v1 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v0 | `GetRawReport` | stub |  | — |
| IGameInputReading | v0 | `GetSequenceNumber` | implemented |  | — |
| IGameInputReading | v0 | `GetTimestamp` | implemented |  | `partial_facade_probe.cpp` |
| IGameInputReading | v1 | `GetTimestamp` | implemented |  | `partial_facade_probe.cpp` |
| IGameInputReading | v0 | `GetTouchCount` | stub |  | — |
| IGameInputReading | v0 | `GetTouchState` | stub |  | — |
| IGameInputReading | v0 | `GetUiNavigationState` | stub |  | — |
| IGameInputReading | v1 | `GetUiNavigationState` | stub |  | — |

Totaux : implemented 17, not_implemented 21, partial 18, stub 41
