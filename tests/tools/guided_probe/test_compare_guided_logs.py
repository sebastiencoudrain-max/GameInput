import json, os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "..", "tools", "guided_probe", "compare_guided_logs.py")

SESSION = {"type": "session", "dll_name": "x.dll", "dll_sha256": "00", "probe_version": "1", "process_bits": 64}

def res(sc, i, v, **kw):
    d = {"type": "result", "scenario": sc, "id": i, "verdict": v}; d.update(kw); return d

def summarize(recs):
    results = [r for r in recs if r.get("type") == "result"]
    s = {"type": "summary", "interrupted": False}
    for v in ("pass", "fail", "skip", "info"):
        s[v] = sum(1 for r in results if r["verdict"] == v)
    return recs + [s]

def run(a, b, *flags):
    with tempfile.TemporaryDirectory() as t:
        pa, pb = os.path.join(t, "a"), os.path.join(t, "b")
        for p, recs in ((pa, a), (pb, b)):
            with open(p, "w") as fh:
                for r in recs: fh.write(json.dumps(r) + "\n")
        p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, *flags], capture_output=True, text=True)
        return p.returncode, p.stdout

base = summarize([SESSION, res("inputs", "A", "pass", buttons="0x4", lt=0.0, react_ms=300)])
rc, out = run(base, summarize([SESSION, res("inputs", "A", "pass", buttons="0x4", lt=0.05, react_ms=900)]))
assert rc == 0, "reaction time / small analog drift must not count: " + out
rc, out = run(base, summarize([SESSION, res("inputs", "A", "pass", buttons="0x8", lt=0.0)]))
assert rc == 1 and "buttons" in out, out
rc, out = run(base, summarize([SESSION]))
assert rc == 3 and "seulement dans reference" in out, out   # difference + candidate without evidence: never 0
cb = res("callbacks", "c", "info", unregister_ms=5000, unregister_returned_true=True)
rc, out = run(summarize([SESSION, res("inputs", "A", "pass", buttons="0x4"), cb]),
              summarize([SESSION, res("inputs", "A", "pass", buttons="0x4"), dict(cb, unregister_ms=10, unregister_returned_true=False)]))
assert rc == 1 and "unregister_ms" in out and "unregister_returned_true" in out, out
# identical failures are not a success
fail = summarize([SESSION, res("inputs", "A", "pass", buttons="0x4"), res("inputs", "B", "fail")])
rc, out = run(fail, fail); assert rc == 3 and "echecs" in out, out
# a v0 log without summary can never give 0 (non strict: 3, strict: 2)
nosum = [SESSION, res("inputs", "A", "pass", buttons="0x4")]
rc, out = run(nosum, nosum); assert rc == 3 and "tronque" in out, out
rc, _ = run(nosum, nosum, "--strict"); assert rc == 2
# interrupted log
intr = summarize([SESSION, res("inputs", "A", "pass", buttons="0x4")]); intr[-1]["interrupted"] = True
rc, out = run(intr, intr); assert rc == 3 and "interrupted" in out, out
print("test_compare_guided_logs: PASS")
