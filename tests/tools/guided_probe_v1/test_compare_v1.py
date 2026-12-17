import json, os, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
SCRIPT = os.path.join(HERE, "..", "..", "..", "tools", "guided_probe", "compare_guided_logs.py")

def session(**kw):
    d = {"type": "session", "probe": "v1", "probe_version": "2", "dll_name": "gameinput.dll",
         "dll_sha256": "aa", "process_bits": 64, "sdk_package": "4.1.324", "expect": "device"}
    d.update(kw); return d

def res(i, v, **kw):
    d = {"type": "result", "scenario": "v1", "id": i, "verdict": v}; d.update(kw); return d

SUMMARY = {"type": "summary", "pass": 1, "fail": 0}

def good(**over):
    r = [session(),
         res("factory_ordinal", "pass", same_address=True),
         res("qi_v1", "pass", hr="0x00000000", pointer_nonnull=True),
         res("device_callback", "pass", hr="0x00000000", arrival_count=1, token_nonzero=True),
         res("gamepad_state", "pass", gamepad_state_returned_bool=True, buttons="0x4", lt=0.0, reading_timestamp=111),
         SUMMARY]
    return r

def run(a, b, *flags):
    with tempfile.TemporaryDirectory() as t:
        pa, pb = os.path.join(t, "a"), os.path.join(t, "b")
        for p, recs in ((pa, a), (pb, b)):
            with open(p, "w") as fh:
                for r in recs: fh.write(json.dumps(r) + "\n")
        p = subprocess.run([sys.executable, "-I", SCRIPT, pa, pb, *flags], capture_output=True, text=True)
        return p.returncode, p.stdout

# identical conclusive logs; timestamps/analog differences are ignored
b = good(); b[4] = res("gamepad_state", "pass", gamepad_state_returned_bool=True, buttons="0x8", lt=0.9, reading_timestamp=999)
rc, out = run(good(), b, "--mode", "same-dll"); assert rc == 0, out

# v1 columns: HRESULT, export identity, arrival count, teardown
b = good(); b[2] = res("qi_v1", "pass", hr="0x00000001", pointer_nonnull=True)
rc, out = run(good(), b); assert rc == 1 and "qi_v1" in out and "hr" in out, out
b = good(); b[1] = res("factory_ordinal", "fail", same_address=False)
rc, out = run(good(), b); assert rc == 1 and "same_address" in out, out
b = good(); b[3] = res("device_callback", "pass", hr="0x00000000", arrival_count=3, token_nonzero=True)
rc, out = run(good(), b); assert rc == 1 and "arrival_count" in out, out
a = good() + [res("callback_teardown", "pass", unregister_returned_true=True)]
b = good() + [res("callback_teardown", "fail", unregister_returned_true=False, reason="unregister_returned_false")]
rc, out = run(a, b); assert rc == 1 and "unregister_returned_true" in out, out

# no controller in the candidate: never "compatible" (inconclusive, rc 3)
nodev = [session(expect="unknown"), res("factory_ordinal", "pass", same_address=True),
         res("device_callback", "skip", reason="no_device_unconfirmed", arrival_count=0),
         res("gamepad_state", "skip", reason="no_device"), SUMMARY]
rc, out = run(nodev, nodev, "--mode", "same-dll"); assert rc == 3 and "non concluant" in out, out

# metadata: same-dll rejects different hashes/architectures, reference tolerates a hash change
b = good(); b[0] = session(dll_sha256="bb")
rc, _ = run(good(), b, "--mode", "same-dll"); assert rc == 2
rc, _ = run(good(), b); assert rc == 0
b = good(); b[0] = session(process_bits=32)
rc, _ = run(good(), b); assert rc == 2          # architectures never compared
b = good(); b[0] = session(probe="v0")
rc, _ = run(good(), b); assert rc == 2

# truncated log: reported by default, rejected with --strict
trunc = good()[:-1]
rc, out = run(good(), trunc); assert "incomplet" in out
rc, _ = run(good(), trunc, "--strict"); assert rc == 2

# duplicate ids and invalid JSON are input errors
dup = good() + [res("qi_v1", "pass")]
rc, _ = run(good(), dup); assert rc == 2
print("test_compare_v1: PASS")
