# GameInput2XInput 1.6.0 RC1 — candidate

Based on accepted 1.5.0 (master a7852032fa2b35b32d1aa038616fca1fe0737024). Stable 1.5.0 remains untouched.

## Changes

- Autonomous reading callback scan now uses the existing confirmed-empty 100 ms probe interval and a single clock observation per pass. Connected slots, explicit reads, and unavailable/error retries retain their prior behavior.
- Always-on journal/callback test checks under NDEBUG, including a deterministic 125-tick scenario, recovery from transient failure and a fresh disconnect.
- Clarified monitor lock comment; no scheduling or lock order changes. No change to default legacy/multipad/hotplug settings, rumble, ABI or capability declarations.

## Verification

CI must build and test both x64/x86, including independent SDK clients, journal and lifecycle stress, ABI/dependency gates and package hashes. Physical acceptance is pending. Local portable results do not replace Windows CI. No stable promotion.

## Physical acceptance (FR)

- Comparer à 1.5.0 sur RENNSPORT / Batocera 44 avec `MultiPad=1`, `Hotplug.Enabled=0` : trois manettes, commandes, vibration, déconnexion/reconnexion, plusieurs cycles de lancement.
- Refaire en mode autonome uniquement après le premier essai, avec `Hotplug.Enabled=1` et le même matériel. Comparer les temps de connexion et la stabilité.
- Tester en mode historique par défaut, puis sans manette au démarrage. Aucun changement de comportement des profils existants attendu.
- Noter architecture, version/commit, jeu, Proton, état du service Bluetooth Priority et résultats. En cas d'échec, restaurer 1.5.0 ; ne pas promouvoir. Les essais RENNSPORT ne certifient pas le multijoueur simultané.

## Deliberately deferred

Capability declarations may be relied on by clients; do not reduce them without a compatibility matrix. No arbitrary callback timeout increase, unverified scheduling changes, or broad refactoring in this candidate.
