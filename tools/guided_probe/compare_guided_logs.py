#!/usr/bin/env python3
"""Compare two JSONL logs produced by gameinput_guided_probe.exe.

Usage: compare_guided_logs.py REFERENCE.jsonl CANDIDATE.jsonl [--md out.md]

REFERENCE is normally the run against the Microsoft runtime, CANDIDATE the run
against this project's DLL. Only facts are compared (verdicts and the
measured fields below); human reaction times are ignored on purpose.
Exit status: 0 = no difference of interest, 1 = differences, 2 = usage/parse error.
"""
import json
import sys

# Fields compared per result id. Reaction times and timestamps are NOT compared.
COMPARED = {
    "inputs": ["buttons", "lt", "rt", "lx", "ly", "rx", "ry"],
    "hold": ["button_drops", "read_errors", "sequence_backwards", "timestamp_backwards", "temporal_available"],
    "hotplug": ["reading_hr", "status"],
    "callbacks": ["unregister_returned_true", "callback_on_other_thread",
                  "callback_finished_when_unregister_returned"],
    "inventory": ["devices", "available", "hr"],
}
# Numeric tolerance for analog values (the person never reaches exactly the same position).
TOLERANCE = {"lt": 0.1, "rt": 0.1, "lx": 0.1, "ly": 0.1, "rx": 0.1, "ry": 0.1}
# Durations: report both, flag only when they differ by more than a factor / margin.
DURATIONS = ["unregister_ms", "register_ms"]


def load(path):
    session, results, notes = None, {}, []
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError as exc:
                sys.exit("%s:%d: invalid JSON (%s)" % (path, n, exc))
            kind = obj.get("type")
            if kind == "session":
                session = obj
            elif kind == "result":
                results[(obj["scenario"], obj["id"])] = obj
            elif kind == "note":
                notes.append(obj)
    if session is None:
        sys.exit("%s: no session record (is this a guided probe log?)" % path)
    return session, results, notes


def differ(field, a, b):
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return abs(a - b) > TOLERANCE.get(field, 0)
    return a != b


def main(argv):
    args = [a for a in argv if not a.startswith("--md")]
    md = None
    if "--md" in argv:
        i = argv.index("--md")
        md = argv[i + 1] if i + 1 < len(argv) else None
        args = [a for a in args if a != md]
    if len(args) != 2:
        print(__doc__)
        return 2
    sa, ra, _ = load(args[0])
    sb, rb, _ = load(args[1])
    lines = []
    out = lines.append
    out("# Comparaison de journaux de sonde guidee\n")
    out("| | Reference | Candidat |\n|---|---|---|")
    for key in ("dll_name", "dll_sha256", "process_bits", "os_build", "wine"):
        out("| %s | %s | %s |" % (key, sa.get(key, "?"), sb.get(key, "?")))
    out("")
    diffs = 0
    out("## Differences\n")
    for key in sorted(set(ra) | set(rb)):
        a, b = ra.get(key), rb.get(key)
        name = "%s/%s" % key
        if a is None or b is None:
            out("- `%s` : present seulement dans %s" % (name, "reference" if b is None else "candidat"))
            diffs += 1
            continue
        if a["verdict"] != b["verdict"]:
            out("- `%s` : verdict %s -> %s" % (name, a["verdict"], b["verdict"]))
            diffs += 1
        for field in COMPARED.get(key[0], []):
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
    out("\nRappel : un ecart n'indique pas quelle implementation a raison ; "
        "la reference (runtime Microsoft) fait foi seulement pour ce qu'elle a effectivement fait.")
    text = "\n".join(lines) + "\n"
    print(text)
    if md:
        with open(md, "w", encoding="utf-8") as fh:
            fh.write(text)
    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
