import unittest
from prune_prereleases import classify, plan

def release(tag, i, pre=True, draft=False, complete=True):
    suffixes = ["-x64.zip", "-x86.zip", "-source.zip", "-SHA256.txt"]
    kind = classify(tag)
    if kind and kind[0] in ("rc", "dev"):
        suffixes += ["-tools-x64.zip", "-tools-x86.zip"]
    return dict(tag_name=tag, id=i, prerelease=pre, draft=draft,
                published_at=f"2026-01-01T00:00:{i:02d}Z",
                assets=[dict(name=tag+s, state="uploaded", size=1)
                        for s in suffixes] if complete else [])

def deleted(items):
    return {r["tag_name"] for r, _ in plan(items)}

class Retention(unittest.TestCase):
    def test_rc_and_dev(self):
        items = [release("v1.1.0", 1, False),
                 release("v1.2.0-dev-aaaaaaaaaaaa", 2),
                 release("v1.2.0-rc1", 3),
                 release("v1.2.0-rc2", 4),
                 release("v1.3.0-dev-bbbbbbbbbbbb", 5),
                 release("v1.3.0-dev-cccccccccccc", 6)]
        self.assertEqual(deleted(items), {"v1.2.0-dev-aaaaaaaaaaaa",
                                        "v1.2.0-rc1",
                                        "v1.3.0-dev-bbbbbbbbbbbb"})

    def test_numeric_rc_and_distinct_versions(self):
        items = [release("v1.2.0-rc10", 1),
                 release("v1.2.0-rc9", 2),
                 release("v1.3.0-rc1", 3)]
        self.assertEqual(deleted(items), {"v1.2.0-rc9"})

    def test_incomplete_replacement(self):
        items = [release("v1.2.0-rc1", 1),
                 release("v1.2.0-rc2", 2, complete=False),
                 release("v1.3.0-dev-aaaaaaaaaaaa", 3),
                 release("v1.3.0-dev-bbbbbbbbbbbb", 4, complete=False)]
        self.assertEqual(deleted(items), set())

    def test_protect_unknown_stable_and_drafts(self):
        items = [release("v1.2.0-rc1", 1, pre=False),
                 release("v1.2.0-rc2", 2, draft=True),
                 release("custom-preview", 3),
                 release("steaminput-exp-aaaaaaaaaaaa", 4),
                 release("steaminput-exp-bbbbbbbbbbbb", 5),
                 release("hid-research-cccccccccccc", 6)]
        self.assertEqual(deleted(items), {"steaminput-exp-aaaaaaaaaaaa"})

    def test_idempotent(self):
        items = [release("v1.2.0-rc1", 1),
                 release("v1.2.0-dev-aaaaaaaaaaaa", 2),
                 release("v1.3.0-dev-bbbbbbbbbbbb", 3)]
        gone = deleted(items)
        self.assertEqual(deleted([r for r in items if r["tag_name"] not in gone]), set())

if __name__ == "__main__":
    unittest.main()
