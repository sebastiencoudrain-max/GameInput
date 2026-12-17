#!/usr/bin/env python3
"""Compare two JSONL logs produced by gameinput_guided_probe(.exe / _v1.exe).

Usage: compare_guided_logs.py REFERENCE.jsonl CANDIDATE.jsonl
           [--mode reference|same-dll] [--strict] [--md out.md]

--mode reference (default): REFERENCE is normally the Microsoft runtime, CANDIDATE this
    project's DLL; a different DLL hash is expected.
--mode same-dll: both logs must come from the SAME DLL (same SHA-256), e.g. Windows
    versus Proton; any metadata difference is an input error.
--strict: truncated logs (no summary record) are rejected instead of reported.

Only facts are compared (verdicts and the fields below). Human reaction times, analog
values, timestamps and addresses are NOT compared. A comparison without any controller
evidence is "inconclusive" and never demonstrates compatibility.

Exit status: 0 no difference and conclusive, 1 differences, 2 invalid input or
incompatible logs, 3 inconclusive (no controller evidence).
"""
import json
import sys

# v0 probe: fields compared per scenario. Reaction times and timestamps are NOT compared.
COMPARED = {
    "inputs": ["buttons", "lt", "rt", "lx", "ly", "rx", "ry"],
    "hold": ["button_drops", "read_errors", "sequence_backwards", "timestamp_backwards", "temporal_available"],
    "hotplug": ["reading_hr", "status"],
    "callbacks": ["unregister_returned_true", "callback_on_other_thread",
                  "callback_finished_when_unregister_returned"],
    "inventory": ["devices", "available", "hr"],
}
# v1 probe: fields compared per result id (scenario "v1"). No addresses, no timestamps.
COMPARED_V1 = {
    "load": ["win32_error"],
    "loaded_module_identity": ["loaded_file_sha256_matches"],
    "factory_name": ["name_found", "ordinal1_found"],
    "factory_ordinal": ["same_address"],
    "create": ["hr", "pointer_nonnull", "reason"],
    "qi_v1": ["hr", "pointer_nonnull", "reason"],
    "qi_iunknown_identity": ["hr_base", "hr_v1", "both_nonnull", "same_pointer"],
    "device_callback": ["hr", "arrival_count", "token_nonzero", "reading_without_arrival",
                        "last_status", "previous_status", "reason"],
    "device_info": ["hr", "info_nonnull", "vid", "pid", "kinds", "rumble_motors", "reason"],
    "first_reading": ["hr", "reading_nonnull", "reason"],
    "gamepad_state": ["gamepad_state_returned_bool", "reason"],
    "rumble_bounded": ["felt", "reason"],
    "rumble_stopped": ["reason"],
    "callback_teardown": ["unregister_returned_true", "reason"],
}
# Numeric tolerance for analog values (the person never reaches exactly the same position).
TOLERANCE = {"lt": 0.1, "rt": 0.1, "lx": 0.1, "ly": 0.1, "rx": 0.1, "ry": 0.1}
# Durations: flag only when they differ by a large margin.
DURATIONS = ["unregister_ms", "register_ms"]
# Metadata that must agree for the logs to be comparable.
META_ALWAYS = ["probe", "probe_version", "process_bits"]
META_SAME_DLL = META_ALWAYS + ["dll_sha256", "sdk_package", "expect"]
# A result that proves controller-dependent behavior actually ran.
EVIDENCE_V0 = {("inputs", None), ("hold", None), ("rumble", None)}
EVIDENCE_V1 = {("v1", "gamepad_state")}


class InputError(Exception):
    pass


def load(path):
    session, results, summary = None, {}, None
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError as exc:
                raise InputError("%s:%d: invalid JSON (%s)" % (path, n, exc))
            kind = obj.get("type")
            if kind == "session":
                if session is not None:
                    raise InputError("%s: more than one session record" % path)
                session = obj
            elif kind == "result":
                key = (obj.get("scenario"), obj.get("id"))
                if None in key or "verdict" not in obj:
                    raise InputError("%s:%d: result without scenario/id/verdict" % (path, n))
                if key in results:
                    raise InputError("%s:%d: duplicate result %s/%s" % (path, n, key[0], key[1]))
                results[key] = obj
            elif kind == "summary":
                summary = obj
    if session is None:
        raise InputError("%s: no session record (is this a guided probe log?)" % path)
    return session, results, summary


def differ(field, a, b):
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return abs(a - b) > TOLERANCE.get(field, 0)
    return a != b


def fields_for(key):
    if key[0] == "v1":
        return COMPARED_V1.get(key[1], [])
    return COMPARED.get(key[0], [])


def has_evidence(results):
    for (scenario, ident), obj in results.items():
        if obj.get("verdict") != "pass":
            continue
        if (scenario, ident) in EVIDENCE_V1 or (scenario, None) in EVIDENCE_V0:
            return True
    return False


def main(argv):
    mode, strict, md, files = "reference", False, None, []
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--strict":
            strict = True
        elif a == "--mode" and i + 1 < len(argv):
            i += 1
            mode = argv[i]
        elif a == "--md" and i + 1 < len(argv):
            i += 1
            md = argv[i]
        elif a.startswith("--"):
            print(__doc__)
            return 2
        else:
            files.append(a)
        i += 1
    if len(files) != 2 or mode not in ("reference", "same-dll"):
        print(__doc__)
        return 2
    try:
        sa, ra, suma = load(files[0])
        sb, rb, sumb = load(files[1])
    except InputError as exc:
        print("Erreur : %s" % exc)
        return 2

    lines = []
    out = lines.append
    out("# Comparaison de journaux de sonde guidee\n")
    out("| | Reference | Candidat |\n|---|---|---|")
    for key in ("probe", "dll_name", "dll_sha256", "process_bits", "os_build", "wine", "sdk_package", "expect"):
        out("| %s | %s | %s |" % (key, sa.get(key, "?"), sb.get(key, "?")))
    out("")

    problems = []
    for key in (META_SAME_DLL if mode == "same-dll" else META_ALWAYS):
        if sa.get(key) != sb.get(key):
            problems.append("metadonnee incompatible `%s` : %r / %r" % (key, sa.get(key), sb.get(key)))
    truncated = [n for n, sm in (("reference", suma), ("candidat", sumb)) if sm is None]
    if truncated:
        msg = "journal incomplet (pas d'enregistrement summary) : %s" % ", ".join(truncated)
        if strict:
            problems.append(msg)
        else:
            out("**Attention : %s. Resultat non exploitable comme preuve.**\n" % msg)
    if problems:
        out("## Entrees incompatibles\n")
        for p in problems:
            out("- %s" % p)
        text = "\n".join(lines) + "\n"
        print(text)
        if md:
            with open(md, "w", encoding="utf-8") as fh:
                fh.write(text)
        return 2

    diffs = 0
    out("## Differences\n")
    for key in sorted(set(ra) | set(rb), key=lambda k: (str(k[0]), str(k[1]))):
        a, b = ra.get(key), rb.get(key)
        name = "%s/%s" % key
        if a is None or b is None:
            out("- `%s` : present seulement dans %s" % (name, "reference" if b is None else "candidat"))
            diffs += 1
            continue
        if a["verdict"] != b["verdict"]:
            out("- `%s` : verdict %s -> %s" % (name, a["verdict"], b["verdict"]))
            diffs += 1
        for field in fields_for(key):
            if field in a or field in b:
                if differ(field, a.get(field), b.get(field)):
                    out("- `%s` : %s = %r -> %r" % (name, field, a.get(field), b.get(field)))
                    diffs += 1
        for field in DURATIONS:
            if field in a and field in b:
                x, y = a[field], b[field]
                if abs(x - y) > max(200, 0.5 * max(x, y)):
                    out("- `%s` : %s = %s ms -> %s ms" % (name, field, x, y))
                    diffs += 1
    if diffs == 0:
        out("Aucune difference relevee sur les champs compares.")
    conclusive = has_evidence(ra) and has_evidence(rb)
    if not conclusive:
        out("\n**Resultat non concluant : aucune preuve avec manette dans l'un des journaux "
            "(etapes dependantes de l'appareil ignorees ou en echec). Cette comparaison ne demontre "
            "aucune compatibilite.**")
    out("\nRappel : un ecart n'indique pas quelle implementation a raison ; "
        "la reference (runtime Microsoft) fait foi seulement pour ce qu'elle a effectivement fait.")
    text = "\n".join(lines) + "\n"
    print(text)
    if md:
        with open(md, "w", encoding="utf-8") as fh:
            fh.write(text)
    if diffs:
        return 1
    return 0 if conclusive else 3


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
