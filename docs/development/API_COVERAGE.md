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
| IGameInput | v0 | `GetCurrentReading` | partial | manettes, joysticks SDL3 (1.5), clavier/souris si activés (1.8) ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+9) |
| IGameInput | v1 | `GetCurrentReading` | partial | manettes, joysticks SDL3 (1.5), clavier/souris si activés (1.8) ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+9) |
| IGameInput | v2 | `GetCurrentReading` | partial | manettes, joysticks SDL3 (1.5), clavier/souris si activés (1.8) ; autres kinds -> READING_NOT_FOUND | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+9) |
| IGameInput | v0 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v1 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v2 | `GetCurrentTimestamp` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `partial_facade_probe.cpp` |
| IGameInput | v0 | `GetNextReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v1 | `GetNextReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v2 | `GetNextReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v0.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `hybrid_facade_probe.cpp` (+1) |
| IGameInput | v0 | `GetPreviousReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v1 | `GetPreviousReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v2 | `GetPreviousReading` | partial | mêmes kinds ; historique global 512 | `facade_probe_v2.cpp`, `history_facade_probe.cpp`, `history_facade_probe_v1.cpp`, `stress_facade_common.hpp` |
| IGameInput | v0 | `GetTemporalReading` | partial | borné par la dernière observation confirmée | `partial_facade_probe.cpp` |
| IGameInput | v0 | `RegisterDeviceCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInput | v1 | `RegisterDeviceCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInput | v2 | `RegisterDeviceCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; autres kinds acceptés sans périphérique signalé (1.2) | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInput | v0 | `RegisterGuideButtonCallback` | partial | 1.5 : Guide lu par XInputGetStateEx ou SDL3 ; sans source, jeton réel jamais déclenché | `facade_probe_v0.cpp` |
| IGameInput | v0 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v1 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v2 | `RegisterKeyboardLayoutCallback` | not_implemented |  | `stress_facade_probe_v1.cpp` |
| IGameInput | v0 | `RegisterReadingCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; seuil analogique filtré (manettes), autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInput | v1 | `RegisterReadingCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; seuil analogique filtré (manettes), autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInput | v2 | `RegisterReadingCallback` | partial | manettes, joysticks, clavier/souris (1.8) ; seuil analogique filtré (manettes), autres kinds acceptés sans rappel (1.2) | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInput | v1 | `RegisterSystemButtonCallback` | partial | 1.5 : Guide (XInputGetStateEx/SDL3) et Share (SDL3) filtrés ; sans source, jamais déclenché | `facade_probe_v1.cpp` |
| IGameInput | v2 | `RegisterSystemButtonCallback` | partial | 1.5 : Guide (XInputGetStateEx/SDL3) et Share (SDL3) filtrés ; sans source, jamais déclenché | `facade_probe_v1.cpp` |
| IGameInput | v0 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v1 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v2 | `SetFocusPolicy` | partial | 1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet | `facade_probe_v0.cpp`, `facade_probe_v2.cpp` |
| IGameInput | v0 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v1 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v2 | `StopCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp` |
| IGameInput | v0 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInput | v1 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInput | v2 | `UnregisterCallback` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `held_facade_probe.cpp` (+6) |
| IGameInputDevice | v0 | `AcquireExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `CreateForceFeedbackEffect` | partial | 1.5 : joysticks SDL3 avec retour haptique (11 effets selon le matériel) ; manettes : E_NOTIMPL | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp` |
| IGameInputDevice | v1 | `CreateForceFeedbackEffect` | partial | 1.5 : joysticks SDL3 avec retour haptique (11 effets selon le matériel) ; manettes : E_NOTIMPL | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp` |
| IGameInputDevice | v2 | `CreateForceFeedbackEffect` | partial | 1.5 : joysticks SDL3 avec retour haptique (11 effets selon le matériel) ; manettes : E_NOTIMPL | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp` |
| IGameInputDevice | v0 | `CreateRawDeviceReport` | not_implemented |  | — |
| IGameInputDevice | v2 | `DirectInputEscape` | not_implemented |  | `facade_probe_v2.cpp` |
| IGameInputDevice | v0 | `ExecuteRawDeviceIoControl` | not_implemented |  | — |
| IGameInputDevice | v0 | `GetBatteryState` | partial | 1.5 : XInput (4 niveaux estimés) ou SDL3 (pourcentage) ; capacités en fraction, Unknown sans source | `facade_probe_v0.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v0 | `GetDeviceInfo` | partial | famille HID, usage 1/5 (1/6 clavier, 1/2 souris en 1.8), identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` (+4) |
| IGameInputDevice | v1 | `GetDeviceInfo` | partial | famille HID, usage 1/5 (1/6 clavier, 1/2 souris en 1.8), identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` (+4) |
| IGameInputDevice | v2 | `GetDeviceInfo` | partial | famille HID, usage 1/5 (1/6 clavier, 1/2 souris en 1.8), identité de session, labels Xbox | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` (+4) |
| IGameInputDevice | v0 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v1 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v2 | `GetDeviceStatus` | partial | Connected/InputEnabled seulement | `facade_probe_v2.cpp`, `hybrid_facade_probe.cpp` |
| IGameInputDevice | v2 | `GetHapticInfo` | partial | 1.4 : aucun haptique avancé -> GAMEINPUT_E_HAPTIC_INFO_NOT_FOUND | `facade_probe_v2.cpp` |
| IGameInputDevice | v0 | `GetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `IsForceFeedbackMotorPoweredOn` | partial | 1.5 : vrai pour le moteur 0 d'un joystick haptique connecté | `joystick_facade_probe.cpp` |
| IGameInputDevice | v1 | `IsForceFeedbackMotorPoweredOn` | partial | 1.5 : vrai pour le moteur 0 d'un joystick haptique connecté | `joystick_facade_probe.cpp` |
| IGameInputDevice | v2 | `IsForceFeedbackMotorPoweredOn` | partial | 1.5 : vrai pour le moteur 0 d'un joystick haptique connecté | `joystick_facade_probe.cpp` |
| IGameInputDevice | v0 | `PowerOff` | stub |  | — |
| IGameInputDevice | v0 | `ReleaseExclusiveRawDeviceAccess` | stub |  | — |
| IGameInputDevice | v0 | `SendInputSynchronizationHint` | stub |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutput` | not_implemented |  | — |
| IGameInputDevice | v0 | `SendRawDeviceOutputWithResponse` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetForceFeedbackMotorGain` | partial | 1.5 : SDL_SetHapticGain si le matériel le permet | — |
| IGameInputDevice | v1 | `SetForceFeedbackMotorGain` | partial | 1.5 : SDL_SetHapticGain si le matériel le permet | — |
| IGameInputDevice | v2 | `SetForceFeedbackMotorGain` | partial | 1.5 : SDL_SetHapticGain si le matériel le permet | — |
| IGameInputDevice | v0 | `SetHapticMotorState` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetInputSynchronizationState` | stub |  | — |
| IGameInputDevice | v0 | `SetRawDeviceFeature` | not_implemented |  | — |
| IGameInputDevice | v0 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v1 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputDevice | v2 | `SetRumbleState` | partial | Pulse (Held exp.) ; XInput : quatre moteurs -> deux | `facade_probe_v0.cpp`, `held_facade_probe.cpp`, `hybrid_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v0 | `GetArcadeStickState` | partial | 1.5 : sticks arcade SDL3, correspondance heuristique | — |
| IGameInputReading | v1 | `GetArcadeStickState` | partial | 1.5 : sticks arcade SDL3, correspondance heuristique | — |
| IGameInputReading | v2 | `GetArcadeStickState` | partial | 1.5 : sticks arcade SDL3, correspondance heuristique | — |
| IGameInputReading | v0 | `GetControllerAxisCount` | partial | 1.5 : joysticks SDL3 (volants, sticks, autres) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerAxisCount` | partial | 1.5 : joysticks SDL3 (volants, sticks, autres) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerAxisCount` | partial | 1.5 : joysticks SDL3 (volants, sticks, autres) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetControllerAxisState` | partial | 1.5 : joysticks SDL3, normalisé 0..1 | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerAxisState` | partial | 1.5 : joysticks SDL3, normalisé 0..1 | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerAxisState` | partial | 1.5 : joysticks SDL3, normalisé 0..1 | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetControllerButtonCount` | partial | 1.5 : joysticks SDL3 ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerButtonCount` | partial | 1.5 : joysticks SDL3 ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerButtonCount` | partial | 1.5 : joysticks SDL3 ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetControllerButtonState` | partial | 1.5 : joysticks SDL3 | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerButtonState` | partial | 1.5 : joysticks SDL3 | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerButtonState` | partial | 1.5 : joysticks SDL3 | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetControllerSwitchCount` | partial | 1.5 : joysticks SDL3 (chapeaux) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerSwitchCount` | partial | 1.5 : joysticks SDL3 (chapeaux) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerSwitchCount` | partial | 1.5 : joysticks SDL3 (chapeaux) ; 0 pour les manettes | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetControllerSwitchState` | partial | 1.5 : joysticks SDL3, 8 directions | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetControllerSwitchState` | partial | 1.5 : joysticks SDL3, 8 directions | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetControllerSwitchState` | partial | 1.5 : joysticks SDL3, 8 directions | `joystick_facade_probe.cpp` |
| IGameInputReading | v0 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v1 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v2 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputReading | v0 | `GetFlightStickState` | partial | 1.5 : joysticks de vol SDL3, correspondance heuristique | — |
| IGameInputReading | v1 | `GetFlightStickState` | partial | 1.5 : joysticks de vol SDL3, correspondance heuristique | — |
| IGameInputReading | v2 | `GetFlightStickState` | partial | 1.5 : joysticks de vol SDL3, correspondance heuristique | — |
| IGameInputReading | v0 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+7) |
| IGameInputReading | v1 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+7) |
| IGameInputReading | v2 | `GetGamepadState` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v1.cpp`, `facade_probe_v2.cpp`, `history_facade_probe.cpp` (+7) |
| IGameInputReading | v0 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInputReading | v1 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInputReading | v2 | `GetInputKind` | implemented |  | `facade_probe_v2.cpp`, `joystick_facade_probe.cpp`, `kbm_facade_probe.cpp` |
| IGameInputReading | v0 | `GetKeyCount` | partial | 1.8 : clavier agrégé (raw input), optionnel ([Input] Keyboard), 32 touches au plus | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp`, `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v1 | `GetKeyCount` | partial | 1.8 : clavier agrégé (raw input), optionnel ([Input] Keyboard), 32 touches au plus | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp`, `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v2 | `GetKeyCount` | partial | 1.8 : clavier agrégé (raw input), optionnel ([Input] Keyboard), 32 touches au plus | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp`, `stress_facade_probe.cpp`, `stress_facade_probe_v1.cpp` |
| IGameInputReading | v0 | `GetKeyState` | partial | 1.8 : touches tenues dans l'ordre d'appui ; codePoint = glyphe de la touche (majuscules), approché | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v1 | `GetKeyState` | partial | 1.8 : touches tenues dans l'ordre d'appui ; codePoint = glyphe de la touche (majuscules), approché | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v2 | `GetKeyState` | partial | 1.8 : touches tenues dans l'ordre d'appui ; codePoint = glyphe de la touche (majuscules), approché | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v0 | `GetMotionState` | stub |  | — |
| IGameInputReading | v0 | `GetMouseState` | partial | 1.8 : souris agrégée (raw input), optionnelle ([Input] Mouse) ; positions relatives cumulées seulement | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v1 | `GetMouseState` | partial | 1.8 : souris agrégée (raw input), optionnelle ([Input] Mouse) ; positions relatives cumulées seulement | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v2 | `GetMouseState` | partial | 1.8 : souris agrégée (raw input), optionnelle ([Input] Mouse) ; positions relatives cumulées seulement | `kbm_facade_probe.cpp`, `kbm_facade_probe_v1.cpp` |
| IGameInputReading | v0 | `GetRacingWheelState` | partial | 1.5 : volants SDL3, correspondance heuristique (axe 0 volant, 1-3 pédales) | `joystick_facade_probe.cpp` |
| IGameInputReading | v1 | `GetRacingWheelState` | partial | 1.5 : volants SDL3, correspondance heuristique (axe 0 volant, 1-3 pédales) | `joystick_facade_probe.cpp` |
| IGameInputReading | v2 | `GetRacingWheelState` | partial | 1.5 : volants SDL3, correspondance heuristique (axe 0 volant, 1-3 pédales) | `joystick_facade_probe.cpp` |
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
| IGameInputForceFeedbackEffect | v0 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputForceFeedbackEffect | v1 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputForceFeedbackEffect | v2 | `GetDevice` | implemented |  | `facade_probe_v0.cpp`, `facade_probe_v2.cpp`, `kbm_facade_probe.cpp`, `stress_facade_probe.cpp` |
| IGameInputForceFeedbackEffect | v0 | `GetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v1 | `GetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v2 | `GetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v0 | `GetMotorIndex` | implemented |  | — |
| IGameInputForceFeedbackEffect | v1 | `GetMotorIndex` | implemented |  | — |
| IGameInputForceFeedbackEffect | v2 | `GetMotorIndex` | implemented |  | — |
| IGameInputForceFeedbackEffect | v0 | `GetParams` | implemented |  | — |
| IGameInputForceFeedbackEffect | v1 | `GetParams` | implemented |  | — |
| IGameInputForceFeedbackEffect | v2 | `GetParams` | implemented |  | — |
| IGameInputForceFeedbackEffect | v0 | `GetState` | partial | 1.5 : fin d'un effet borné estimée par sa durée | — |
| IGameInputForceFeedbackEffect | v1 | `GetState` | partial | 1.5 : fin d'un effet borné estimée par sa durée | — |
| IGameInputForceFeedbackEffect | v2 | `GetState` | partial | 1.5 : fin d'un effet borné estimée par sa durée | — |
| IGameInputForceFeedbackEffect | v0 | `SetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v1 | `SetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v2 | `SetGain` | implemented |  | — |
| IGameInputForceFeedbackEffect | v0 | `SetParams` | partial | 1.5 : même type d'effet seulement (limite SDL) | — |
| IGameInputForceFeedbackEffect | v1 | `SetParams` | partial | 1.5 : même type d'effet seulement (limite SDL) | — |
| IGameInputForceFeedbackEffect | v2 | `SetParams` | partial | 1.5 : même type d'effet seulement (limite SDL) | — |
| IGameInputForceFeedbackEffect | v0 | `SetState` | partial | 1.5 : Running/Stopped via SDL ; Paused = arrêt ; refusé en arrière-plan (focus Honor) | — |
| IGameInputForceFeedbackEffect | v1 | `SetState` | partial | 1.5 : Running/Stopped via SDL ; Paused = arrêt ; refusé en arrière-plan (focus Honor) | — |
| IGameInputForceFeedbackEffect | v2 | `SetState` | partial | 1.5 : Running/Stopped via SDL ; Paused = arrêt ; refusé en arrière-plan (focus Honor) | — |

Totaux : implemented 42, not_implemented 18, partial 93, stub 12
