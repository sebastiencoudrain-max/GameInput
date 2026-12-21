#!/usr/bin/env python3
"""PROPOSITION 0.2.0 rc.1 (revue uniquement) — destination prévue : scripts/api_coverage.py.

Génère la matrice de couverture de la façade unifiée v0/v1/v2 directement depuis
unified/gameinput_unified.cpp, pour qu'elle ne puisse pas diverger du code.

Classement (par lecture du corps de chaque méthode COM) :
  implemented      corps non trivial
  partial          implémenté avec une restriction connue (table PARTIAL, motivée)
  stub             accepté sans effet / réponse vide (0, false, {})
  not_implemented  E_NOTIMPL, unsupported(), tokenUnsupported()
La colonne « preuves » liste les tests/probes de tests/unified qui appellent une
méthode de ce nom (sans distinguer v0/v1/v2 : indice, pas preuve de couverture).
Usage : api_coverage.py [--root DIR] [--json] ; code de sortie 0.
"""
import argparse
import json
import pathlib
import re
import sys

CLASSES = {  # classe C++ -> (interface, version)
    "Input": ("IGameInput", "v0"), "InputV1": ("IGameInput", "v1"),
    "Device": ("IGameInputDevice", "v0"), "DeviceV1": ("IGameInputDevice", "v1"),
    "Reading": ("IGameInputReading", "v0"), "ReadingV1": ("IGameInputReading", "v1"),
    "Dispatcher": ("IGameInputDispatcher", "v0"), "DispatcherV1": ("IGameInputDispatcher", "v1"),
    "InputV2": ("IGameInput", "v2"), "DeviceV2": ("IGameInputDevice", "v2"), "ReadingV2": ("IGameInputReading", "v2"),
    "Effect": ("IGameInputForceFeedbackEffect", "v0"), "EffectV1": ("IGameInputForceFeedbackEffect", "v1"),
    "EffectV2": ("IGameInputForceFeedbackEffect", "v2"),
}
SKIP = {"QueryInterface", "AddRef", "Release"}
# Restrictions connues, vérifiées par lecture de be22f52 ; à tenir à jour en revue.
PARTIAL = {
    "GetCurrentReading": "manettes, joysticks SDL3 (1.5), clavier/souris si activés (1.8) ; autres kinds -> READING_NOT_FOUND",
    "GetNextReading": "mêmes kinds ; historique global 512",
    "GetPreviousReading": "mêmes kinds ; historique global 512",
    "GetTemporalReading": "borné par la dernière observation confirmée",
    "RegisterReadingCallback": "manettes, joysticks, clavier/souris (1.8) ; seuil analogique filtré (manettes), autres kinds acceptés sans rappel (1.2)",
    "GetDeviceInfo": "famille HID, usage 1/5 (1/6 clavier, 1/2 souris en 1.8), identité de session, labels Xbox",
    "GetBatteryState": "1.5 : XInput (4 niveaux estimés) ou SDL3 (pourcentage) ; capacités en fraction, Unknown sans source",
    "SetRumbleState": "Pulse (Held exp.) ; XInput : quatre moteurs -> deux",
    "GetDeviceStatus": "Connected/InputEnabled seulement",
    "RegisterDeviceCallback": "manettes, joysticks, clavier/souris (1.8) ; autres kinds acceptés sans périphérique signalé (1.2)",
    "GetKeyCount": "1.8 : clavier agrégé (raw input), optionnel ([Input] Keyboard), 32 touches au plus",
    "GetKeyState": "1.8 : touches tenues dans l'ordre d'appui ; codePoint = glyphe de la touche (majuscules), approché",
    "GetMouseState": "1.8 : souris agrégée (raw input), optionnelle ([Input] Mouse) ; positions relatives cumulées seulement",
    "SetFocusPolicy": "1.3 : arrière-plan -> état neutre, vibrations coupées ; prudent (fail-open) ; optionnel depuis 1.4 (INI Honor, Ignore par défaut) ; drapeaux Exclusive/Guide/Share sans effet",
    "RegisterGuideButtonCallback": "1.5 : Guide lu par XInputGetStateEx ou SDL3 ; sans source, jeton réel jamais déclenché",
    "RegisterSystemButtonCallback": "1.5 : Guide (XInputGetStateEx/SDL3) et Share (SDL3) filtrés ; sans source, jamais déclenché",
    "GetSensorsState": "1.5 : accéléromètre et gyroscope via SDL3, échantillonnés à la première demande v2 ; pas de boussole ni d'orientation",
    "CreateDispatcher": "1.1 : aucune tâche en file ; rappels sur le thread propriétaire",
    "Dispatch": "renvoie false (aucune tâche en file), quota ignoré",
    "GetHapticInfo": "1.4 : aucun haptique avancé -> GAMEINPUT_E_HAPTIC_INFO_NOT_FOUND",
    "GetControllerAxisCount": "1.5 : joysticks SDL3 (volants, sticks, autres) ; 0 pour les manettes",
    "GetControllerAxisState": "1.5 : joysticks SDL3, normalisé 0..1",
    "GetControllerButtonCount": "1.5 : joysticks SDL3 ; 0 pour les manettes",
    "GetControllerButtonState": "1.5 : joysticks SDL3",
    "GetControllerSwitchCount": "1.5 : joysticks SDL3 (chapeaux) ; 0 pour les manettes",
    "GetControllerSwitchState": "1.5 : joysticks SDL3, 8 directions",
    "GetRacingWheelState": "1.5 : volants SDL3, correspondance heuristique (axe 0 volant, 1-3 pédales)",
    "GetFlightStickState": "1.5 : joysticks de vol SDL3, correspondance heuristique",
    "GetArcadeStickState": "1.5 : sticks arcade SDL3, correspondance heuristique",
    "CreateForceFeedbackEffect": "1.5 : joysticks SDL3 avec retour haptique (11 effets selon le matériel) ; manettes : E_NOTIMPL",
    "IsForceFeedbackMotorPoweredOn": "1.5 : vrai pour le moteur 0 d'un joystick haptique connecté",
    "SetForceFeedbackMotorGain": "1.5 : SDL_SetHapticGain si le matériel le permet",
    "SetState": "1.5 : Running/Stopped via SDL ; Paused = arrêt ; refusé en arrière-plan (focus Honor)",
    "GetState": "1.5 : fin d'un effet borné estimée par sa durée",
    "SetParams": "1.5 : même type d'effet seulement (limite SDL)",
}
METHOD = re.compile(r"STDMETHODCALLTYPE\s+(\w+)\s*\(")
CLASS = re.compile(r"^(?:class|struct)\s+(\w+)\s+final\b", re.M)
NOT_IMPL = re.compile(r"\bunsupported\(|\btokenUnsupported\(|\bE_NOTIMPL\b")
STUB = re.compile(r"^\s*(if\(\w+\)\*\w+=nullptr;)?\s*(return\s+(0|false|noState\(\w+\))\s*;)?\s*$")


def body_at(text, start):
    """Retourne le corps entre l'accolade ouvrante à partir de start et sa fermante."""
    i = text.index("{", start)
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "{":
            depth += 1
        elif text[j] == "}":
            depth -= 1
            if depth == 0:
                return text[i + 1:j]
    raise ValueError("accolade non fermée")


def class_spans(text):
    spans = []
    for m in CLASS.finditer(text):
        body = body_at(text, m.end())
        start = text.index("{", m.end())
        spans.append((m.group(1), start, start + len(body) + 2))
    return spans


GAP = re.compile(r"\bgap\(unified::ApiGap::\w+\);")


def classify(name, body):
    body = GAP.sub("", body)  # compteur de preuves 0.2.0 : sans effet sur le classement
    if NOT_IMPL.search(body):
        return "not_implemented"
    if STUB.match(body):
        return "stub"
    return "partial" if name in PARTIAL else "implemented"


def methods(text):
    rows = []
    for cls, start, end in class_spans(text):
        if cls not in CLASSES:
            continue
        chunk = text[start:end]
        for m in METHOD.finditer(chunk):
            name = m.group(1)
            if name in SKIP:
                continue
            # Fin de la signature : première ';' ou '{' après les parenthèses.
            depth, k = 0, m.end() - 1
            while True:
                c = chunk[k]
                depth += c == "("
                depth -= c == ")"
                k += 1
                if depth == 0:
                    break
            rest = chunk[k:]
            brace, semi = rest.find("{"), rest.find(";")
            if semi != -1 and (brace == -1 or semi < brace):
                out = re.search(r"\b%s::%s\s*\([^)]*\)[^{;]*\{" % (cls, name), text)
                body = body_at(text, out.end() - 1) if out else ""
            else:
                body = body_at(chunk, k)
            interface, version = CLASSES[cls]
            rows.append({"interface": interface, "version": version, "method": name,
                         "status": classify(name, body), "note": PARTIAL.get(name, "")})
    return rows


def evidence(root, rows):
    # Seulement les tests de la façade unifiée (pas ceux des backends historiques).
    # Limite : la recherche se fait par nom de méthode, sans distinguer v0 de v1.
    folder = root / "tests" / "unified"
    files = sorted([*folder.glob("*.cpp"), *folder.glob("*.hpp")])
    texts = {p.relative_to(root).as_posix(): p.read_text(encoding="utf-8", errors="replace") for p in files}
    for row in rows:
        pat = re.compile(r"(->|\.)%s\s*\(" % re.escape(row["method"]))
        row["evidence"] = [f for f, t in texts.items() if pat.search(t)]
    return rows


def markdown(rows):
    out = ["| Interface | Version | Méthode | État | Restriction | Preuves (tests du dépôt) |",
           "|---|---|---|---|---|---|"]
    order = {"IGameInput": 0, "IGameInputDevice": 1, "IGameInputReading": 2, "IGameInputDispatcher": 3, "IGameInputForceFeedbackEffect": 4}
    for r in sorted(rows, key=lambda r: (order[r["interface"]], r["method"], r["version"])):
        ev = ", ".join("`%s`" % pathlib.PurePosixPath(e).name for e in r["evidence"][:4])
        if len(r["evidence"]) > 4:
            ev += " (+%d)" % (len(r["evidence"]) - 4)
        out.append("| %s | %s | `%s` | %s | %s | %s |" % (r["interface"], r["version"], r["method"],
                   r["status"], r["note"], ev or "—"))
    counts = {}
    for r in rows:
        counts[r["status"]] = counts.get(r["status"], 0) + 1
    out.append("")
    out.append("Totaux : " + ", ".join("%s %d" % (k, counts[k]) for k in sorted(counts)))
    return "\n".join(out) + "\n"


def main(argv=None):
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args(argv)
    root = pathlib.Path(args.root)
    text = (root / "unified" / "gameinput_unified.cpp").read_text(encoding="utf-8")
    rows = evidence(root, methods(text))
    sys.stdout.write(json.dumps(rows, indent=1, ensure_ascii=False) + "\n" if args.json else markdown(rows))
    return 0


if __name__ == "__main__":
    sys.exit(main())
