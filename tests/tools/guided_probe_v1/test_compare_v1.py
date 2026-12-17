import json, os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "..", "tools", "guided_probe", "compare_guided_logs.py")
SHA = "ab" * 32

def session(**kw):
    d = {"type": "session", "probe": "v1", "probe_version": "2", "dll_name": "gameinput.dll",
         "dll_sha256": SHA, "process_bits": 64, "sdk_package": "4.1.324", "expect": "device",
         "wait_ms": 1500, "rumble_requested": False}
    d.update(kw); return d

def res(i, v, **kw):
    d = {"type": "result", "scenario": "v1", "id": i, "verdict": v}; d.update(kw); return d

def summarize(recs, **flags):
    results = [r for r in recs if r.get("type") == "result"]
    s = {"type": "summary", "interrupted": False, "teardown_incomplete": False}
    for v in ("pass", "fail", "skip", "info"):
        s[v] = sum(1 for r in results if r["verdict"] == v)
    s.update(flags)
    return recs + [s]

def steps(**over):
    d = {
        "load": res("load", "pass"),
        "loaded_module_identity": res("loaded_module_identity", "pass", loaded_file_sha256_matches=True),
        "factory_name": res("factory_name", "pass", name_found=True, ordinal1_found=True),
        "factory_ordinal": res("factory_ordinal", "pass", same_address=True),
        "create": res("create", "pass", hr="0x00000000", pointer_nonnull=True),
        "qi_v1": res("qi_v1", "pass", hr="0x00000000", pointer_nonnull=True),
        "qi_iunknown_identity": res("qi_iunknown_identity", "pass", hr_base="0x00000000", hr_v1="0x00000000", both_nonnull=True, same_pointer=True),
        "timestamp": res("timestamp", "pass"),
        "device_callback": res("device_callback", "pass", hr="0x00000000", arrival_count=1, token_nonzero=True, reading_without_arrival=False),
        "device_info": res("device_info", "pass", hr="0x00000000", info_nonnull=True, vid="045E", pid="028E"),
        "first_reading": res("first_reading", "pass", hr="0x00000000", reading_nonnull=True),
        "gamepad_state": res("gamepad_state", "pass", gamepad_state_returned_bool=True, buttons="0x4", lt=0.0, reading_timestamp=111),
        "rumble_bounded": res("rumble_bounded", "skip", reason="not_requested"),
        "callback_teardown": res("callback_teardown", "pass", unregister_returned_true=True),
    }
    d.update(over)
    return d

def log(s=None, sm=True, **over):
    recs = [s or session()] + list(steps(**over).values())
    return summarize(recs) if sm else recs

def run(a, b, *flags):
    with tempfile.TemporaryDirectory() as t:
        pa, pb = os.path.join(t, "a"), os.path.join(t, "b")
        for p, recs in ((pa, a), (pb, b)):
            with open(p, "w") as fh:
                for r in recs: fh.write(json.dumps(r) + "\n")
        p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, *flags], capture_output=True, text=True)
        return p.returncode, p.stdout

# 0 only for complete + valid + failure-free + conclusive + identical; analog values/timestamps ignored
b = log(gamepad_state=res("gamepad_state", "pass", gamepad_state_returned_bool=True, buttons="0x8", lt=0.9, reading_timestamp=999))
rc, out = run(log(), b, "--mode", "same-dll", "--strict"); assert rc == 0, out

# differences on complete valid logs -> 1
rc, out = run(log(), log(qi_v1=res("qi_v1", "pass", hr="0x00000001", pointer_nonnull=True))); assert rc == 1 and "qi_v1" in out, out
rc, out = run(log(), log(device_callback=res("device_callback", "pass", hr="0x00000000", arrival_count=3, token_nonzero=True, reading_without_arrival=False))); assert rc == 1 and "arrival_count" in out, out

# ---- the five false positives reported by review (all must be non-zero) ----
# (1) identical failed teardown in both logs
td = res("callback_teardown", "fail", unregister_returned_true=False, reason="unregister_returned_false")
bad = summarize([session()] + list(steps(callback_teardown=td).values()), teardown_incomplete=True)
rc, out = run(bad, bad); assert rc == 3 and "echecs" in out, out
# (2) interrupted in both
rc, out = run(summarize([session()] + list(steps().values()), interrupted=True), summarize([session()] + list(steps().values()), interrupted=True)); assert rc == 3 and "interrupted" in out, out
# (3) summary.incomplete in both
inc = summarize([session()] + list(steps().values()), incomplete=True)
rc, out = run(inc, inc); assert rc == 3 and "incomplete" in out, out
# (4) summary absent in both, no --strict
rc, out = run(log(sm=False), log(sm=False)); assert rc == 3 and "tronque" in out, out
rc, _ = run(log(sm=False), log(sm=False), "--strict"); assert rc == 2
# (5) session metadata absent in both, even with same-dll --strict
empty = [{"type": "session", "probe": "v1"}] + list(steps().values())
empty = summarize(empty)
rc, _ = run(empty, empty, "--mode", "same-dll", "--strict"); assert rc == 2
rc, out = run(empty, empty); assert rc == 3, out

# invalid session fields (type/value checks)
for bad_s in (session(dll_sha256="XYZ"), session(process_bits=48), session(process_bits=True), session(sdk_package=""),
              session(wait_ms="1500"), session(rumble_requested=1), session(expect="maybe")):
    rc, _ = run(log(bad_s), log(bad_s), "--strict"); assert rc == 2, bad_s

# counter inconsistency, multiple/non-final summary, missing mandatory step
wrong = log(); wrong[-1]["pass"] = 99
rc, out = run(wrong, wrong); assert rc == 3 and "incoherent" in out, out
twice = log() + [log()[-1]]
rc, out = run(twice, twice); assert rc == 3 and "summary" in out, out
notfinal = log() + [res("rumble_stopped", "skip", reason="not_felt")]
rc, out = run(notfinal, notfinal); assert rc == 3 and "dernier" in out, out
missing = list(log()); del missing[3]
rc, out = run(missing, missing); assert rc == 3 and "obligatoire" in out, out

# real positive reading required: pass verdict alone is not proof
weak = log(gamepad_state=res("gamepad_state", "pass", gamepad_state_returned_bool=False))
rc, out = run(weak, weak); assert rc == 3 and "non concluant" in out, out
neg_hr = log(first_reading=res("first_reading", "pass", hr="0x80004005", reading_nonnull=True))
rc, out = run(neg_hr, neg_hr); assert rc == 3 and "non concluant" in out, out
noident = log(loaded_module_identity=res("loaded_module_identity", "fail", loaded_file_sha256_matches=False))
rc, out = run(noident, noident); assert rc == 3, out

# expected-absence proof is conclusive only against the same kind of proof
absent_steps = dict(device_callback=res("device_callback", "pass", hr="0x00000000", arrival_count=0, token_nonzero=True, reason="absence_expected", reading_without_arrival=False),
                    device_info=res("device_info", "skip", reason="no_device"), first_reading=res("first_reading", "skip", reason="no_device"),
                    gamepad_state=res("gamepad_state", "skip", reason="no_device"))
ab = log(session(expect="no_device"), **absent_steps)
rc, out = run(ab, ab, "--mode", "same-dll", "--strict"); assert rc == 0, out
rc, out = run(ab, log(), ); assert rc in (1, 3), out
# no controller, nothing confirmed: never compatibility
nodev = log(session(expect="unknown"), device_callback=res("device_callback", "skip", reason="no_device_unconfirmed", arrival_count=0),
            device_info=res("device_info", "skip", reason="no_device"), first_reading=res("first_reading", "skip", reason="no_device"),
            gamepad_state=res("gamepad_state", "skip", reason="no_device"))
rc, out = run(nodev, nodev, "--mode", "same-dll"); assert rc == 3 and "non concluant" in out, out

# metadata: same-dll rejects hash/arch/wait_ms/rumble difference; reference tolerates a hash change only
rc, _ = run(log(), log(session(dll_sha256="cd" * 32)), "--mode", "same-dll"); assert rc == 2
rc, out = run(log(), log(session(dll_sha256="cd" * 32))); assert rc == 0, out
rc, _ = run(log(), log(session(wait_ms=0)), "--mode", "same-dll"); assert rc == 2
rc, _ = run(log(), log(session(rumble_requested=True)), "--mode", "same-dll"); assert rc == 2
rc, _ = run(log(), log(session(process_bits=32))); assert rc == 2
rc, _ = run(log(), log(session(probe="v0"))); assert rc == 2

# duplicates, invalid JSON, two sessions
rc, _ = run(log(), log() + [res("qi_v1", "pass")]); assert rc == 2
rc, _ = run(log(), [session(), session()] + log()[1:]); assert rc == 2

# --md never overwrites an input or an existing file
with tempfile.TemporaryDirectory() as t:
    pa, pb = os.path.join(t, "a.jsonl"), os.path.join(t, "b.jsonl")
    for p in (pa, pb):
        with open(p, "w") as fh:
            for r in log(): fh.write(json.dumps(r) + "\n")
    before = open(pa).read()
    p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, "--md", pa], capture_output=True, text=True)
    assert p.returncode == 2 and open(pa).read() == before
    report = os.path.join(t, "r.md")
    open(report, "w").write("keep")
    p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, "--md", report], capture_output=True, text=True)
    assert p.returncode == 2 and open(report).read() == "keep"
    new = os.path.join(t, "new.md")
    p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, "--md", new], capture_output=True, text=True)
    assert p.returncode == 0 and os.path.exists(new), p.stdout
print("test_compare_v1: PASS")
