"""PROPOSITION 0.2.0 — destination prévue : tests/tools/test_api_coverage.py.
Lance : python3 -I reviews/proposals/unified-0.2.0/tests/test_api_coverage.py"""
import pathlib
import sys
import tempfile
import unittest

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import api_coverage  # noqa: E402

ROOT = HERE.parent

SNIPPET = """
class Input final : public Counted<::IGameInput,Input> {
public:
    HRESULT STDMETHODCALLTYPE CreateDispatcher(IGameInputDispatcher** x) noexcept override{return unsupported(x);}
    void STDMETHODCALLTYPE SetFocusPolicy(GameInputFocusPolicy) noexcept override{}
    uint64_t STDMETHODCALLTYPE GetCurrentTimestamp() noexcept override{return micros();}
    HRESULT STDMETHODCALLTYPE GetCurrentReading(GameInputKind k,IGameInputDevice* d,IGameInputReading** x) noexcept override{
        if(!x)return E_POINTER;{nested();}return S_OK;
    }
    void STDMETHODCALLTYPE SetRumbleState(const GameInputRumbleParams* p) noexcept override;
};
void Input::SetRumbleState(const GameInputRumbleParams* p) noexcept {if(p)go(p);}
class Reading final : public Counted<::IGameInputReading,Reading> {
    bool STDMETHODCALLTYPE GetRawReport(IGameInputRawDeviceReport** x) noexcept override{if(x)*x=nullptr;return false;}
    uint32_t STDMETHODCALLTYPE GetKeyCount() noexcept override{return 0;}
    bool STDMETHODCALLTYPE GetMouseState(GameInputMouseState* x) noexcept override{gap(unified::ApiGap::reading_non_gamepad_state);return noState(x);}
};
class Unrelated final { HRESULT STDMETHODCALLTYPE Hidden() noexcept {return S_OK;} };
"""


class Coverage(unittest.TestCase):
    def test_snippet(self):
        rows = {(r["interface"], r["method"]): r["status"] for r in api_coverage.methods(SNIPPET)}
        self.assertEqual(rows[("IGameInput", "CreateDispatcher")], "not_implemented")
        self.assertEqual(rows[("IGameInput", "SetFocusPolicy")], "stub")
        self.assertEqual(rows[("IGameInput", "GetCurrentTimestamp")], "implemented")
        self.assertEqual(rows[("IGameInput", "GetCurrentReading")], "partial")
        self.assertEqual(rows[("IGameInput", "SetRumbleState")], "partial")  # défini hors classe
        self.assertEqual(rows[("IGameInputReading", "GetRawReport")], "stub")
        self.assertEqual(rows[("IGameInputReading", "GetKeyCount")], "stub")
        self.assertEqual(rows[("IGameInputReading", "GetMouseState")], "stub")  # compteur 0.2.0 ignoré
        self.assertNotIn("Hidden", {m for _, m in rows})

    def test_repository(self):
        text = (ROOT / "unified" / "gameinput_unified.cpp").read_text(encoding="utf-8")
        rows = api_coverage.evidence(ROOT, api_coverage.methods(text))
        status = {(r["interface"], r["version"], r["method"]): r["status"] for r in rows}
        self.assertEqual(status[("IGameInput", "v0", "CreateAggregateDevice")], "not_implemented")
        self.assertEqual(status[("IGameInput", "v0", "CreateDispatcher")], "partial")
        self.assertEqual(status[("IGameInput", "v1", "CreateDispatcher")], "partial")
        self.assertEqual(status[("IGameInputDispatcher", "v0", "Dispatch")], "partial")
        self.assertEqual(status[("IGameInputDispatcher", "v1", "OpenWaitHandle")], "implemented")
        self.assertEqual(status[("IGameInputDevice", "v0", "GetBatteryState")], "partial")
        self.assertEqual(status[("IGameInputDevice", "v0", "PowerOff")], "stub")
        self.assertEqual(status[("IGameInputReading", "v1", "GetGamepadState")], "implemented")
        self.assertNotIn("QueryInterface", {m for _, _, m in status})
        # Le document versionné doit correspondre au code (sinon : régénérer).
        doc = (ROOT / "docs/development/API_COVERAGE.md").read_text(encoding="utf-8")
        self.assertEqual(api_coverage.markdown(rows), doc)


if __name__ == "__main__":
    unittest.main()
