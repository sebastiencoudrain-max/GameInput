"""Compare two JSONL logs produced by gameinput_guided_probe(.exe / _v1.exe).

Usage: compare_guided_logs.py REFERENCE.jsonl CANDIDATE.jsonl
           [--mode reference|same-dll] [--strict] [--md out.md]

--mode reference (default): REFERENCE is normally the Microsoft runtime, CANDIDATE this
    project's DLL; a different DLL hash is expected.
--mode same-dll: both logs must come from the SAME DLL (same SHA-256), e.g. Windows
    versus Proton; any metadata difference is an input error.
--strict: any invalid or incomplete log is refused (exit 2) instead of reported.
--md FILE: write the report to a NEW file; never overwrites an existing file or an input log.

A difference and a validity judgement are two different things. Exit 0 requires ALL of:
both logs complete and valid, no failure recorded in either log, comparable controller
evidence (a positive reading, or an expected-absence proof) in both, and no difference.

Exit status:
  0  complete, valid, failure-free, conclusive, no difference
  1  differences between complete, valid, failure-free, conclusive logs
  2  unreadable/invalid input, incompatible logs, or --strict violation, or unsafe --md path
  3  anything else that cannot be a success: incomplete/interrupted/blocked log (non-strict),
     failure recorded in a log (even identical in both), inconclusive (no controller evidence);
     differences are still printed.
"""
import json
import os
import re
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
EVIDENCE_V0_SCENARIOS = ("inputs", "hold", "rumble")


V1_REQUIRED = ["load", "loaded_module_identity", "factory_name", "factory_ordinal", "create", "qi_v1",
               "qi_iunknown_identity", "timestamp", "device_callback", "device_info", "first_reading",
               "gamepad_state", "rumble_bounded", "callback_teardown"]
SUMMARY_BAD_FLAGS = ("interrupted", "incomplete", "teardown_blocked", "teardown_incomplete")
SHA_RE = re.compile(r"^[0-9a-f]{64}$")
VERDICTS = ("pass", "fail", "skip", "info")


class InputError(Exception):
    pass


class Log:
    def __init__(self, path):
        self.path = path
        self.session = None
        self.results = {}
        self.summaries = []
        self.sessions = 0
        self.last_type = None
        self.problems = []       # validity problems (incomplete / invalid / inconsistent)
        self.failures = []       # ids of results with verdict fail

    @property
    def is_v1(self):
        return (self.session or {}).get("probe") == "v1"


def load(path):
    log = Log(path)
    with open(path, encoding="utf-8") as fh:
        for n, line in enumerate(fh, 1):
            line = line.strip()
            if not line:
                continue
            try:
                obj = json.loads(line)
            except json.JSONDecodeError as exc:
                raise InputError("%s:%d: invalid JSON (%s)" % (path, n, exc))
            if not isinstance(obj, dict):
                raise InputError("%s:%d: record is not an object" % (path, n))
            kind = obj.get("type")
            log.last_type = kind
            if kind == "session":
                log.sessions += 1
                if log.session is None:
                    log.session = obj
            elif kind == "result":
                key = (obj.get("scenario"), obj.get("id"))
                if None in key or obj.get("verdict") not in VERDICTS:
                    raise InputError("%s:%d: result without scenario/id/valid verdict" % (path, n))
                if key in log.results:
                    raise InputError("%s:%d: duplicate result %s/%s" % (path, n, key[0], key[1]))
                log.results[key] = obj
                if obj["verdict"] == "fail":
                    log.failures.append("%s/%s" % key)
            elif kind == "summary":
                log.summaries.append(obj)
    if log.session is None:
        raise InputError("%s: no session record (is this a guided probe log?)" % path)
    if log.sessions != 1:
        raise InputError("%s: %d session records (exactly one expected)" % (path, log.sessions))
    validate(log)
    return log


def validate(log):
    pr = log.problems
    if not log.summaries:
        pr.append("pas d'enregistrement summary (journal tronque)")
    elif len(log.summaries) > 1:
        pr.append("%d enregistrements summary (un seul attendu)" % len(log.summaries))
    elif log.last_type != "summary":
        pr.append("le summary n'est pas le dernier enregistrement")
    if log.summaries:
        sm = log.summaries[-1]
        for flag in SUMMARY_BAD_FLAGS:
            if sm.get(flag) is True:
                pr.append("summary.%s = true" % flag)
        tally = {v: sum(1 for r in log.results.values() if r["verdict"] == v) for v in VERDICTS}
        for v in VERDICTS:
            if v in sm and sm.get(v) != tally[v]:
                pr.append("compteur summary.%s=%r incoherent avec les resultats (%d)" % (v, sm.get(v), tally[v]))
        if not all(v in sm for v in VERDICTS) and len(log.summaries) == 1:
            pr.append("summary sans compteurs pass/fail/skip/info")
    if log.is_v1:
        ss = log.session
        if not (isinstance(ss.get("dll_sha256"), str) and SHA_RE.match(ss["dll_sha256"])):
            pr.append("session.dll_sha256 absent ou invalide")
        if ss.get("process_bits") not in (32, 64) or isinstance(ss.get("process_bits"), bool):
            pr.append("session.process_bits doit valoir 32 ou 64")
        for key in ("sdk_package", "probe_version"):
            if not (isinstance(ss.get(key), str) and ss[key]):
                pr.append("session.%s absent ou vide" % key)
        if ss.get("expect") not in ("device", "no_device", "unknown"):
            pr.append("session.expect absent ou invalide")
        if not (isinstance(ss.get("wait_ms"), int) and not isinstance(ss.get("wait_ms"), bool)):
            pr.append("session.wait_ms absent ou non entier")
        if not isinstance(ss.get("rumble_requested"), bool):
            pr.append("session.rumble_requested absent ou non booleen")
        load_res = log.results.get(("v1", "load"))
        required = ["load"] if (load_res and load_res["verdict"] == "fail") else V1_REQUIRED
        for rid in required:
            if ("v1", rid) not in log.results:
                pr.append("etape v1 obligatoire absente : %s" % rid)


def differ(field, a, b):
    if isinstance(a, (int, float)) and isinstance(b, (int, float)) and not isinstance(a, bool):
        return abs(a - b) > TOLERANCE.get(field, 0)
    return a != b


def fields_for(key):
    if key[0] == "v1":
        return COMPARED_V1.get(key[1], [])
    return COMPARED.get(key[0], [])


def hr_ok(value):
    return isinstance(value, str) and re.match(r"^0x[0-9A-Fa-f]{8}$", value) and int(value, 16) < 0x80000000


def evidence_kind(log):
    """'device' = a really positive reading; 'absence' = expected-absence proof; None otherwise."""
    if log.is_v1:
        r = log.results
        cb, fr, gp = r.get(("v1", "device_callback")), r.get(("v1", "first_reading")), r.get(("v1", "gamepad_state"))
        ident = r.get(("v1", "loaded_module_identity"))
        if not ident or ident.get("verdict") != "pass":
            return None
        if cb and fr and gp and cb["verdict"] == fr["verdict"] == gp["verdict"] == "pass":
            if (isinstance(cb.get("arrival_count"), int) and cb["arrival_count"] >= 1
                    and hr_ok(fr.get("hr")) and fr.get("reading_nonnull") is True
                    and gp.get("gamepad_state_returned_bool") is True
                    and isinstance(gp.get("reading_timestamp"), int) and gp["reading_timestamp"] > 0
                    and "buttons" in gp):
                return "device"
        if (cb and cb["verdict"] == "pass" and cb.get("reason") == "absence_expected"
                and cb.get("arrival_count") == 0 and fr and fr["verdict"] == "skip"):
            return "absence"
        return None
    for (scenario, _), obj in log.results.items():
        if scenario in EVIDENCE_V0_SCENARIOS and obj["verdict"] == "pass":
            return "device"
    return None


def write_new(path, text):
    with open(path, "x", encoding="utf-8") as fh:   # exclusive: never overwrites
        fh.write(text)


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
    if md:
        out_real = os.path.realpath(md)
        if any(out_real == os.path.realpath(f) for f in files):
            print("Erreur : --md designe un journal d'entree ; refus d'ecraser.")
            return 2
        if os.path.exists(md):
            print("Erreur : --md existe deja ; refus d'ecraser.")
            return 2
    try:
        la = load(files[0])
        lb = load(files[1])
    except InputError as exc:
        print("Erreur : %s" % exc)
        return 2

    lines = []
    out = lines.append
    out("# Comparaison de journaux de sonde guidee\n")
    out("| | Reference | Candidat |\n|---|---|---|")
    sa, sb = la.session, lb.session
    for key in ("probe", "probe_version", "dll_name", "dll_sha256", "process_bits", "os_build", "wine",
                "sdk_package", "expect", "wait_ms", "rumble_requested"):
        out("| %s | %s | %s |" % (key, sa.get(key, "?"), sb.get(key, "?")))
    out("")

    incompatible = []
    meta = list(META_ALWAYS)
    if mode == "same-dll":
        meta = list(META_SAME_DLL)
        if la.is_v1 and lb.is_v1:
            meta += ["wait_ms", "rumble_requested"]
    for key in meta:
        if sa.get(key) != sb.get(key):
            incompatible.append("metadonnee incompatible `%s` : %r / %r" % (key, sa.get(key), sb.get(key)))
    validity = ["%s : %s" % (n, p) for n, lg in (("reference", la), ("candidat", lb)) for p in lg.problems]
    if strict:
        incompatible += validity
    if incompatible:
        out("## Entrees refusees\n")
        for p in incompatible:
            out("- %s" % p)
        text = "\n".join(lines) + "\n"
        print(text)
        if md:
            write_new(md, text)
        return 2

    unsuccessful = []        # reasons the result can never be exit 0
    if validity:
        out("## Journaux invalides ou incomplets (non exploitables comme preuve)\n")
        for p in validity:
            out("- %s" % p)
        out("")
        unsuccessful.append("invalid")
    for name, lg in (("reference", la), ("candidat", lb)):
        if lg.failures:
            out("**%s : echecs enregistres** : %s\n" % (name, ", ".join(sorted(lg.failures))))
            unsuccessful.append("failures")

    diffs = 0
    out("## Differences\n")
    ra, rb = la.results, lb.results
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
    ka, kb = evidence_kind(la), evidence_kind(lb)
    if not ka or ka != kb:
        out("\n**Resultat non concluant : preuve avec manette absente ou de nature differente "
            "(reference : %s, candidat : %s). Cette comparaison ne demontre aucune compatibilite.**" % (ka, kb))
        unsuccessful.append("inconclusive")
    out("\nRappel : une difference n'indique pas quelle implementation a raison ; "
        "deux echecs identiques ne sont pas un succes de compatibilite.")
    text = "\n".join(lines) + "\n"
    print(text)
    if md:
        write_new(md, text)
    if unsuccessful:
        return 3
    return 1 if diffs else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
