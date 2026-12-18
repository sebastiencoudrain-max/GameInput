# Community compatibility / Compatibilité communautaire

**GameInput unified — help us test on real hardware. / Aidez-nous à tester sur du matériel réel.**

The project needs volunteer reports for systems the maintainer cannot personally test. Positive, partial and negative results are all useful. Compatibility is recorded for the exact **DLL release + game version + OS/runner + controller + settings**, not for an entire distribution.

Le mainteneur ne dispose pas de tous les systèmes. Vos retours, même en cas d'échec, sont bienvenus. Un résultat ne concerne que la configuration testée ; il ne constitue pas une garantie pour tous les jeux.

## Submit a report / Déposer un retour

[Guide de contribution pas à pas (FR)](../SIGNALER_UN_RESULTAT.md). Issues are currently disabled (18 December 2026); the pull-request alternative below is the available route.

- **[Open the compatibility form / Ouvrir le formulaire](https://github.com/sebastiencoudrain-max/GameInput/issues/new?template=compatibility-report.yml)** (when Issues are enabled / lorsque les Issues sont activées).
- Alternative: fork the repository, copy [the Markdown report template](COMMUNITY_REPORT_TEMPLATE.md) to `docs/compatibility/reports/<your-short-report-name>.md`, complete it and submit a pull request. This works even if Issues are unavailable. Do not edit the reviewed matrix directly.

Start with a published build from [Releases](https://github.com/sebastiencoudrain-max/GameInput/releases). [Unified installation guide (EN)](../../unified/INSTALL.md) · [Guides par système (FR)](../installer/README.md) · [Physical test checklist (FR)](../../unified/TEST_FR.md). Identify the exact artifact and architecture; do not combine standalone backends and unified DLLs. Only test if the game permits game-local DLL replacement; back up the original and restore it if needed. Do not bypass anti-cheat or integrity controls.

Commencez par une version publiée. Indiquez la version du jeu, le système, le runner, le modèle et la connexion de la manette ; comparez si possible avec l'état sans notre DLL. Ne contournez aucun contrôle d'intégrité.

**Public reports are public.** Describe the observed behavior and configuration only. No raw gameplay logs, serial numbers, personal/private paths, credentials, account names, or game files in Issues or PRs. If a detailed trace is needed, agree on a private, authorized route with the maintainer; never post private research materials. Security vulnerabilities: [private reporting guidance](../../SECURITY.md).

## Platforms to test / Systèmes à tester

The matrix below tracks the **unified** runtime. Automated CI builds and virtual pads are not physical compatibility results. The [historical standalone XInput register](COMPATIBILITY.md) remains separate.

| Platform / Système | Environment to record / Environnement à préciser | Physical evidence / État de la recette |
|---|---|---|
| Batocera 44 | Wine/Proton/UMU exact version | Maintainer-reported RENNSPORT on RC5: input, reconnect and functional rumble. The first stable 0.1.0 preserves RC5 runtime logic; 1.0.0 requires independent physical reports; stable-package and other title/configuration reports welcome |
| Windows 11 | Edition/build, native runtime | Awaiting community hardware reports / En attente |
| Linux Mint | Distribution version, Proton/Wine or UMU version | Awaiting community reports / En attente |
| Ubuntu | Distribution version, Proton/Wine or UMU version | Awaiting community reports / En attente |
| SteamOS / Steam Deck | SteamOS version, model, Proton version | Awaiting community reports / En attente |
| Bazzite | Image/release, Proton version | Awaiting community reports / En attente |
| CachyOS | Release, runner version | Awaiting community reports / En attente |
| Nobara | Release, runner version | Awaiting community reports / En attente |
| ChimeraOS | Release, runner version | Awaiting community reports / En attente |
| Other / Autre | Exact system and runner | Welcome / Bienvenue |

## What to test / Que tester ?

1. **Baseline** — game launch and controller behavior without the adapter, if safely reproducible.
2. **Input** — detection, buttons, sticks, triggers; actual gameplay, not just menus.
3. **Vibration** — basic low/high motors and stop; mark N/A if the controller has no motor.
4. **Hotplug** — disconnect/reconnect, whether the game resumes without restart; report only if performed.
5. **Multiple pads** — number connected versus number usable, duplicate detection, simultaneous gameplay only where supported.
6. **Session** — approximate duration, game version, all relevant settings (backend/priority, Steam Input, Pulse/Held, controller ordering services), exit/relaunch if tested.

Not tested is different from fail. Don't claim a fix when the game already works without the DLL. Partial results are welcome.

## Reviewed community results / Résultats communautaires relus

No community reports reviewed yet. / Aucun rapport communautaire relu pour le moment.

When a maintainer reviews a submitted report, a row is added here with a link to the public Issue/PR. The source remains accessible; conflicting reports are retained and scoped individually. No result is automatically promoted to stable.

| Date | DLL tag | Game + version | OS / runner | Controller + connection | Input | Rumble | Hotplug | Verdict | Report |
|---|---|---|---|---|---|---|---|---|---|

Allowed per-feature values: **Pass**, **Partial**, **Fail**, **Not tested**, **N/A**. Review status: community-reported/reviewed, reproduced independently, or maintainer-reported. A reviewed report is not necessarily independently reproduced.

## Maintainer workflow / Traitement des retours

Check provenance and scope; request missing fields; classify the result; add a linked row without publishing private evidence. Keep failures and conflicting configurations. Update a result only when new evidence justifies it, preserving source links and version. Do not change release or platform status solely because of CI.

Thank you for helping extend the tested configurations. / Merci de contribuer à la compatibilité.


## 1.0.0: optional public summaries

Use the bundled `unified-log-report.exe` against a selected unified log: choose evidence (`fixture`, `testimony`, `reproduction`) and, optionally, distribution (`batocera`, `steamos`, `bazzite`, `cachyos`, `nobara`, `chimeraos`, `mint`, `other`, `unknown`). Review its bounded fields before sharing and supply actual game/system/test outcomes separately. No upload is performed. Keep raw logs private. A Wine indication is not proof of Proton; neither API gap counts nor output commands certify compatibility. The 0.1.0 RENNSPORT/Batocera 44 scope remains historical and must not automatically be carried over to 1.0.0.
