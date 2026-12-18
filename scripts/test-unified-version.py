#!/usr/bin/env python3
"""Deterministic tests for the unified version and PE metadata generator."""
import runpy
from pathlib import Path
import unittest

generate = runpy.run_path(str(Path(__file__).with_name('generate-unified-version.py')))["generate"]

class VersionTests(unittest.TestCase):
    def test_candidate(self):
        self.assertEqual(generate('0.1.1-rc.1'), '#define GAMEINPUT_UNIFIED_VERSION "0.1.1-rc.1"\n#define GAMEINPUT_UNIFIED_FILEVERSION 0,1,1,1\n#define GAMEINPUT_UNIFIED_FILEFLAGS VS_FF_PRERELEASE\n#define GAMEINPUT_UNIFIED_BUILD_SHA "unknown"\n')

    def test_stable(self):
        self.assertIn('0,1,1,65535\n', generate('0.1.1'))
        self.assertIn('FILEFLAGS 0\n', generate('0.1.1'))
        self.assertIn('65535,65535,65535,65534\n', generate('65535.65535.65535-rc.65534'))

    def test_source(self):
        self.assertIn('GAMEINPUT_UNIFIED_BUILD_SHA "' + "a" * 40 + '"', generate("1.0.0", "a" * 40))
        with self.assertRaises(ValueError):
            generate("1.0.0", "not-a-sha")

    def test_invalid(self):
        for version in ('', '0.1', '00.1.1', '0.1.1-rc.0', '0.1.1-rc.01', '0.1.1-beta.1', '65536.0.0', '0.1.1-rc.65535', '0.1.1\nother'):
            with self.subTest(version=version), self.assertRaises(ValueError):
                generate(version)

if __name__ == '__main__':
    unittest.main()
