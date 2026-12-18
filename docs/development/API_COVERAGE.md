| Interface | Version | Méthode | État | Restriction | Preuves (tests du dépôt) |
|---|---|---|---|---|---|
| IGameInput | v0 | `CreateAggregateDevice` | not_implemented |  | `stress_facade_probe.cpp` |
| IGameInput | v0 | `CreateDispatcher` | partial | 1.1 : aucune tâche en file ; rappels sur le thread propriétaire | `facade_probe_v2.cpp`, `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInput | v1 | `CreateDispatcher` | partial | 1.1 : aucune tâche en file ; rappels sur le thread propriétaire | `facade_probe_v2.cpp`, `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInput | v2 | `CreateDispatcher` | partial | 1.1 : aucune tâche en file ; rappels sur le thread propriétaire | `facade_probe_v2.cpp`, `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInput | v0 | `EnableOemDeviceSupport` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v1 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v2 | `FindDeviceFromId` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v0 | `FindDeviceFromObject` | not_implemented |  | — |
| IGameInput | v0 | `FindDeviceFromPlatformHandle` | not_implemented |  | `stress_facade_probe.cpp` |
| IGameInput | v0 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v1 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v2 | `FindDeviceFromPlatformString` | not_implemented |  | — |
| IGameInput | v0 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+5) |
| IGameInput | v1 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+5) |
| IGameInput | v2 | `GetCurrentReading` | partial | Gamepad seulement ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+5) |
| IGameInput | v0 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v1 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v2 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v0 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v1 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v2 | `GetNextReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v0 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v1 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v2 | `GetPreviousReading` | partial | Gamepad seulement ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v0 | `GetTemporalReading` | partial | borné par la dernière observation confirmée | `partial_facade_probe.cpp` |
| IGameInput | v0 | `RegisterDeviceCallback` | partial | Gamepad ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInput | v1 | `RegisterDeviceCallback` | partial | Gamepad ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInput | v2 | `RegisterDeviceCallback` | partial | Gamepad ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInput | v0 | `RegisterGuideButtonCallback` | partial | 1.5 : Guide lu par XInputGetStateEx ou SDL3 ; sans source, jeton réel jamais déclenché | `facade_probe_v0.cpp` |
| IGameInput | v0 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v1 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v2 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v0 | `RegisterReadingCallback` | partial | Gamepad ; seuil analogique filtré, autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v1 | `RegisterReadingCallback` | partial | Gamepad ; seuil analogique filtré, autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v2 | `RegisterReadingCallback` | partial | Gamepad ; seuil analogique filtré, autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v1 | `RegisterSystemButtonCallback` | partial | 1.5 : Guide (XInputGetStateEx/SDL3) et Share (SDL3) filtrés ; sans source, jamais déclenché | `facade_probe_v1.cpp` |
| IGameInput | v2 | `RegisterSystemButtonCallback` | partial | 1.5 : Guide (XInputGetStateEx/SDL3) et Share (SDL3) filtrés ; sans source, jamais déclenché | `facade_probe_v1.cpp` |
| IGameInput | v0 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v1 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v2 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v0 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v1 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v2 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v0 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInput | v1 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInput | v2 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+3) |
| IGameInputDevice | v0 | `AcquireExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `CreateForceFeedbackEffect` | not_implemented |  | `facade_probe_v2.cpp` |
| IGameInputDevice | v1 | `CreateForceFeedbackEffect` | not_implemented |  | `facade_probe_v2.cpp` |
| IGameInputDevice | v2 | `CreateForceFeedbackEffect` | not_implemented |  | `facade_probe_v2.cpp` |
| IGameInputDevice | v0 | `CreateRawDeviceReport` | not_implemented |  | — |
| IGameInputDevice | v2 | `DirectInputEscape` | not_implemented |  | `facade_probe_v2.cpp` |
| IGameInputDevice | v0 | `ExecuteRawDeviceIoControl` | not_implemented |  | — |
| IGameInputDevice | v0 | `GetBatteryState` | partial | 1.5 : XInput (4 niveaux estimés) ou SDL3 (pourcentage) ; capacités en fraction, Unknown sans source | `facade_probe_v0.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v0 | `GetDeviceInfo` | partial | famille HID, usage 1/5, identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `GetDeviceInfo` | partial | famille HID, usage 1/5, identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v2 | `GetDeviceInfo` | partial | famille HID, usage 1/5, identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v0 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v2 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v2 | `GetHapticInfo` | partial | 1.4 : aucun haptique avancé -> GAMEINPUT_E_HAPTIC_INFO_NOT_FOUND | `facade_probe_v2.cpp` |
| IGameInputDevice | v0 | `GetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `IsForceFeedbackMotorPoweredOn` | stub |  | — |
| IGameInputDevice | v1 | `IsForceFeedbackMotorPoweredOn` | stub |  | — |
| IGameInputDevice | v2 | `IsForceFeedbackMotorPoweredOn` | stub |  | — |
| IGameInputDevice | v0 | `PowerOff` | stub |  | — |
| IGameInputDevice | v0 | `ReleaseExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `SendInputSynchronizationHint` | stub |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutput` | not_implemented |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutputWithResponse` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetForceFeedbackMotorGain` | stub |  | — |
| IGameInputDevice | v1 | `SetForceFeedbackMotorGain` | stub |  | — |
| IGameInputDevice | v2 | `SetForceFeedbackMotorGain` | stub |  | — |
| IGameInputDevice | v0 | `SetHapticMotorState` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetInputSynchronizationState` | stub |  | — |
| IGameInputDevice | v0 | `SetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v1 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v2 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v0 | `GetArcadeStickState` | stub |  | — |
| IGameInputReading | v1 | `GetArcadeStickState` | stub |  | — |
| IGameInputReading | v2 | `GetArcadeStickState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerAxisCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerAxisCount` | stub |  | — |
| IGameInputReading | v2 | `GetControllerAxisCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerAxisState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerAxisState` | stub |  | — |
| IGameInputReading | v2 | `GetControllerAxisState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerButtonCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerButtonCount` | stub |  | — |
| IGameInputReading | v2 | `GetControllerButtonCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerButtonState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerButtonState` | stub |  | — |
| IGameInputReading | v2 | `GetControllerButtonState` | stub |  | — |
| IGameInputReading | v0 | `GetControllerSwitchCount` | stub |  | — |
| IGameInputReading | v1 | `GetControllerSwitchCount` | stub |  | — |
| IGameInputReading | v2 | `GetControllerSwitchCount` | stub |  | — |
| IGameInputReading | v0 | `GetControllerSwitchState` | stub |  | — |
| IGameInputReading | v1 | `GetControllerSwitchState` | stub |  | — |
| IGameInputReading | v2 | `GetControllerSwitchState` | stub |  | — |
| IGameInputReading | v0 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v1 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v2 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v0 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v1 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v2 | `GetFlightStickState` | stub |  | — |
| IGameInputReading | v0 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+3) |
| IGameInputReading | v1 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+3) |
| IGameInputReading | v2 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+3) |
| IGameInputReading | v0 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp` |
| IGameInputReading | v1 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp` |
| IGameInputReading | v2 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp` |
| IGameInputReading | v0 | `GetKeyCount` | stub |  | `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v1 | `GetKeyCount` | stub |  | `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v2 | `GetKeyCount` | stub |  | `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v0 | `GetKeyState` | stub |  | — |
| IGameInputReading | v1 | `GetKeyState` | stub |  | — |
| IGameInputReading | v2 | `GetKeyState` | stub |  | — |
| IGameInputReading | v0 | `GetMotionState` | stub |  | — |
| IGameInputReading | v0 | `GetMouseState` | stub |  | — |
| IGameInputReading | v1 | `GetMouseState` | stub |  | — |
| IGameInputReading | v2 | `GetMouseState` | stub |  | — |
| IGameInputReading | v0 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v1 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v2 | `GetRacingWheelState` | stub |  | — |
| IGameInputReading | v0 | `GetRawReport` | stub |  | — |
| IGameInputReading | v2 | `GetSensorsState` | partial | 1.5 : accéléromètre et gyroscope via SDL3, échantillonnés à la première demande v2 ; pas de boussole ni d'orientation | `facade_probe_v2.cpp` |
| IGameInputReading | v0 | `GetSequenceNumber` | implemented |  | `facade_probe_v0.cpp` |
| IGameInputReading | v0 | `GetTimestamp` | implemented |  | `facade_probe_v2.cpp`, `partial_facade_probe.cpp`, `stress_facade_common.hpp` |
| IGameInputReading | v1 | `GetTimestamp` | implemented |  | `facade_probe_v2.cpp`, `partial_facade_probe.cpp`, `stress_facade_common.hpp` |
| IGameInputReading | v2 | `GetTimestamp` | implemented |  | `facade_probe_v2.cpp`, `partial_facade_probe.cpp`, `stress_facade_common.hpp` |
| IGameInputReading | v0 | `GetTouchCount` | stub |  | — |
| IGameInputReading | v0 | `GetTouchState` | stub |  | — |
| IGameInputReading | v0 | `GetUiNavigationState` | stub |  | — |
| IGameInputReading | v1 | `GetUiNavigationState` | stub |  | — |
| IGameInputReading | v2 | `GetUiNavigationState` | stub |  | — |
| IGameInputDispatcher | v0 | `Dispatch` | partial | renvoie false (aucune tâche en file), quota ignoré | `facade_probe_v2.cpp`, `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInputDispatcher | v1 | `Dispatch` | partial | renvoie false (aucune tâche en file), quota ignoré | `facade_probe_v2.cpp`, `stress_facade_common.hpp`, `stress_facade_probe.cpp` |
| IGameInputDispatcher | v0 | `OpenWaitHandle` | implemented |  | `stress_facade_common.hpp` |
| IGameInputDispatcher | v1 | `OpenWaitHandle` | implemented |  | `stress_facade_common.hpp` |

Totaux : implemented 27, not_implemented 21, partial 39, stub 54
