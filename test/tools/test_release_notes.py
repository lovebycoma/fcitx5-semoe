# SPDX-FileCopyrightText: 2026 fcitx5-semoe contributors
# SPDX-License-Identifier: MIT
"""Tests for tools/release-notes.py. Run: python3 -I THIS_FILE REPO_ROOT"""

import pathlib
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(sys.argv.pop(1) if len(sys.argv) > 1 else ".").resolve()
TOOL = ROOT / "tools" / "release-notes.py"
LAYOUT = ROOT / "data" / "semoe.layout"

OLD_COMMIT = "1111111111111111111111111111111111111111"
NEW_COMMIT = "2222222222222222222222222222222222222222"


def run(*args):
    return subprocess.run([sys.executable, "-I", str(TOOL), *map(str, args)],
                          capture_output=True, text=True, encoding="utf-8")


class ReleaseNotes(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)
        base = pathlib.Path(self.dir.name)
        text = LAYOUT.read_text(encoding="utf-8")
        source = next(line for line in text.splitlines() if line.startswith("# Source:"))
        old = text.replace(source, f"# Source: https://example.invalid/semoe {OLD_COMMIT}")
        self.old = base / "old.layout"
        self.old.write_text(old, encoding="utf-8")
        # Only the pinned commit differs.
        self.pin = base / "pin.layout"
        self.pin.write_text(old.replace(OLD_COMMIT, NEW_COMMIT), encoding="utf-8")
        # One abbreviation added, one changed, one removed; one key changed in
        # two states; one combination added.
        new = old.replace(OLD_COMMIT, NEW_COMMIT)
        for a, b in (
            ("U+1100 U+1160 U+11A8\t국가\n",
             "U+1100 U+1160 U+11A8\t국가는 \nU+1100 U+1161 U+11FF\t새약어\n"),
            ("U+1100 U+1160 U+11A9\t공격\n", ""),
            ("U+0021\t101\t0\t0\tchar\tU+2160", "U+0021\t101\t0\t0\tchar\tU+2161"),
            ("U+0021\t101\t0\t1\tchar\tU+2160", "U+0021\t101\t0\t1\tchar\tU+2161"),
            ("cho\tU+1100\tU+1100\tU+1101\n",
             "cho\tU+1100\tU+1100\tU+1101\ncho\tU+1100\tU+11FF\tU+1101\n"),
        ):
            self.assertIn(a, new)
            new = new.replace(a, b)
        self.new = base / "new.layout"
        self.new.write_text(new, encoding="utf-8")
        self.log = base / "sync.log"
        self.log.write_text(
            f"updated {OLD_COMMIT} -> {NEW_COMMIT}\n2222222 Fix `x` for @someone\nchanged\n",
            encoding="utf-8")

    def test_changed(self):
        self.assertEqual(run(self.old, self.pin, "--changed").stdout, "no\n")
        self.assertEqual(run(self.old, self.new, "--changed").stdout, "yes\n")

    def test_no_notes_without_changes(self):
        self.assertNotEqual(run(self.old, self.pin, "--version", "0.1.1").returncode, 0)

    def test_notes(self):
        r = run(self.old, self.new, "--version", "0.1.1", "--previous-tag", "v0.1.0",
                "--repo", "owner/name", "--log", self.log, "--other-commits", "2")
        self.assertEqual(r.returncode, 0, r.stderr)
        paragraphs = r.stdout.rstrip("\n").split("\n\n")
        self.assertEqual(len(paragraphs), 3)
        for p in paragraphs:
            self.assertTrue(p.startswith("**"), p)
            self.assertNotIn("\n", p)
        data, others, automatic = paragraphs
        self.assertIn("`2222222` 커밋", data)
        self.assertIn("`1111111` 커밋", data)
        self.assertIn("글쇠 배열 변경 1개", data)
        self.assertIn("낱자 결합 규칙 추가 1개", data)
        self.assertIn("약어 추가 1개(`새약어`)·삭제 1개·변경 1개(`국가는`)", data)
        # Upstream text is quoted as code, so it cannot format or mention.
        self.assertIn("`Fix 'x' for @someone`", data)
        self.assertIn("ssgi.kr", data)
        self.assertIn("다른 변경 2건", others)
        self.assertIn("https://github.com/owner/name/compare/v0.1.0...v0.1.1", others)
        self.assertIn("자동으로 만들었습니다", automatic)

    def test_no_other_changes(self):
        r = run(self.old, self.new, "--version", "0.1.1", "--previous-tag", "v0.1.0",
                "--repo", "owner/name")
        self.assertEqual(len(r.stdout.rstrip("\n").split("\n\n")), 2)


if __name__ == "__main__":
    unittest.main()
