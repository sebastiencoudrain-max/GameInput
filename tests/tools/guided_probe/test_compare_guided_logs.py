import json, os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "..", "tools", "guided_probe", "compare_guided_logs.py")

def log(path, recs):
    with open(path, "w") as fh:
        for r in recs:
            fh.write(json.dumps(r) + "\n")

SESSION = {"type": "session", "dll_name": "x.dll", "dll_sha256": "00"}
def res(sc, i, v, **kw):
    d = {"type": "result", "scenario": sc, "id": i, "verdict": v}; d.update(kw); return d

def run(a, b):
    with tempfile.TemporaryDirectory() as t:
        pa, pb = os.path.join(t, "a"), os.path.join(t, "b")
        log(pa, a); log(pb, b)
        p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb], capture_output=True, text=True)
        return p.returncode, p.stdout

base = [SESSION, res("inputs", "A", "pass", buttons="0x4", lt=0.0, react_ms=300)]
rc, _ = run(base, [SESSION, res("inputs", "A", "pass", buttons="0x4", lt=0.05, react_ms=900)])
assert rc == 0, "reaction time / small analog drift must not count"
rc, out = run(base, [SESSION, res("inputs", "A", "fail", buttons="0x8", lt=0.0)])
assert rc == 1 and "verdict pass -> fail" in out and "buttons" in out
rc, out = run(base, [SESSION])
assert rc == 1 and "seulement dans reference" in out
cb = res("callbacks", "c", "info", unregister_ms=5000, unregister_returned_true=True)
rc, out = run([SESSION, cb], [SESSION, dict(cb, unregister_ms=10, unregister_returned_true=False)])
assert rc == 1 and "unregister_ms" in out and "unregister_returned_true" in out
print("test_compare_guided_logs: PASS")
