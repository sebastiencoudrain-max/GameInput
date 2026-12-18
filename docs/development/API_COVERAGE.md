| Interface | Version | Méthode | État | Restriction | Preuves (tests du dépôt) |
|---|---|---|---|---|---|
| IGameInput | v0 | `CreateAggregateDevice` | not_implemented |  | `stress_facade_probe.cpp` |
| IGameInput | v0 | `CreateDispatcher` | partial | 1.1 : aucune tâche en file ; rappels sur le thread propriétaire | `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInput | v1 | `CreateDispatcher` | partial | 1.1 : aucune tâche en file ; rappels sur le thread propriétaire | `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInput | v0 | `EnableOemDeviceSupport` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp` |
| IGameInput | v1 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp` |
| IGameInput | v0 | `FindDeviceFromObject` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromPlatformHandle` | not_implemented |  | `stress_facade_probe.cpp` |
| IGameInput | v0 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v1 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v0 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+4) |
| IGameInput | v1 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+4) |
| IGameInput | v0 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v1 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v0 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v1 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v0 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v1 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v0 | `GetTemporalReading` | partial | borné par la dernière observation confirmée | `partial_facade_probe.cpp` |
| IGameInput | v0 | `RegisterDeviceCallback` | partial | Gamepad ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v1 | `RegisterDeviceCallback` | partial | Gamepad ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v0 | `RegisterGuideButtonCallback` | partial | 1.2 : accepté, jeton réel, jamais déclenché (bouton non lu) | `facade_probe_v0.cpp` |
| IGameInput | v0 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v1 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v0 | `RegisterReadingCallback` | partial | Gamepad ; seuil analogique filtré, autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp` |
| IGameInput | v1 | `RegisterReadingCallback` | partial | Gamepad ; seuil analogique filtré, autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp` |
| IGameInput | v1 | `RegisterSystemButtonCallback` | partial | 1.2 : accepté, jeton réel, jamais déclenché (boutons non lus) | `facade_probe_v1.cpp` |
| IGameInput | v0 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open), INI Ignore ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp` |
| IGameInput | v1 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open), INI Ignore ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp` |
| IGameInput | v0 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v1 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v0 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInput | v1 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `held_facade_probe.cpp`, `history_facade_probe.cpp` (+2) |
| IGameInputDevice | v0 | `AcquireExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `CreateForceFeedbackEffect` | not_implemented |  | — |
| IGameInputDevice | v1 | `CreateForceFeedbackEffect` | not_implemented |  | — |
| IGameInputDevice | v0 | `CreateRawDeviceReport` | not_implemented |  | — |
| IGameInputDevice | v0 | `ExecuteRawDeviceIoControl` | not_implemented |  | — |
| IGameInputDevice | v0 | `GetBatteryState` | partial | répond toujours Unknown | `stress_facade_probe.cpp` |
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
| IGameInputDevice | v0 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v1 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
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
| IGameInputReading | v0 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v1 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v0 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v1 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v0 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `history_facade_probe.cpp`, `hybrid_facade_probe.cpp` (+2) |
| IGameInputReading | v1 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `history_facade_probe.cpp`, `hybrid_facade_probe.cpp` (+2) |
| IGameInputReading | v0 | `GetInputKind` | implemented |  | — |
| IGameInputReading | v1 | `GetInputKind` | implemented |  | — |
| IGameInputReading | v0 | `GetKeyCount` | stub |  | `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v1 | `GetKeyCount` | stub |  | `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v0 | `GetKeyState` | stub |  | — |
| IGameInputReading | v1 | `GetKeyState` | stub |  | — |
| IGameInputReading | v0 | `GetMotionState` | stub |  | — |
| IGameInputReading | v0 | `GetMouseState` | stub |  | — |
| IGameInputReading | v1 | `GetMouseState` | stub |  | — |
| IGameInputReading | v0 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v1 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v0 | `GetRawReport` | stub |  | — |
| IGameInputReading | v0 | `GetSequenceNumber` | implemented |  | `facade_probe_v0.cpp` |
| IGameInputReading | v0 | `GetTimestamp` | implemented |  | `partial_facade_probe.cpp`, `stress_facade_common.hpp` |
| IGameInputReading | v1 | `GetTimestamp` | implemented |  | `partial_facade_probe.cpp`, `stress_facade_common.hpp` |
| IGameInputReading | v0 | `GetTouchCount` | stub |  | — |
| IGameInputReading | v0 | `GetTouchState` | stub |  | — |
| IGameInputReading | v0 | `GetUiNavigationState` | stub |  | — |
| IGameInputReading | v1 | `GetUiNavigationState` | stub |  | — |
| IGameInputDispatcher | v0 | `Dispatch` | partial | renvoie false (aucune tâche en file), quota ignoré | `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInputDispatcher | v1 | `Dispatch` | partial | renvoie false (aucune tâche en file), quota ignoré | `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInputDispatcher | v0 | `OpenWaitHandle` | implemented |  | `stress_facade_common.hpp` |
| IGameInputDispatcher | v1 | `OpenWaitHandle` | implemented |  | `stress_facade_common.hpp` |

Totaux : implemented 19, not_implemented 17, partial 26, stub 39
