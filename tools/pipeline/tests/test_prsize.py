import subprocess
import tempfile
import unittest
from pathlib import Path

import prsize

CFG = {
    "code_paths": ["src/", "include/"],
    "test_paths": ["test/"],
    "code_budget": 10,
    "test_budget": 6,
    "max_code_files": 2,
    "docs_budget": 20,
    "docs_paths": ["docs/"],
    "docs_suffixes": [".md"],
}


class ParseDiff(unittest.TestCase):
    def test_added_removed_new_and_deleted_files(self):
        diff = "\n".join(
            [
                "diff --git a/src/a.cpp b/src/a.cpp",
                "--- a/src/a.cpp",
                "+++ b/src/a.cpp",
                "@@ -3,2 +3,0 @@",
                "-x",
                "-y",
                "@@ -10 +8,2 @@",
                "-z",
                "+p",
                "+q",
                "diff --git a/new.md b/new.md",
                "--- /dev/null",
                "+++ b/new.md",
                "@@ -0,0 +1 @@",
                "+hello",
                "diff --git a/old.md b/old.md",
                "--- a/old.md",
                "+++ /dev/null",
                "@@ -1 +0,0 @@",
                "-bye",
            ]
        )
        a, new, old = prsize.parse_diff(diff)
        self.assertEqual((a.path, a.old_path, a.removed, a.added), ("src/a.cpp", "src/a.cpp", [3, 4, 10], [8, 9]))
        self.assertEqual((new.path, new.old_path, new.added), ("new.md", None, [1]))
        self.assertEqual((old.path, old.old_path, old.removed), ("old.md", "old.md", [1]))


class CountChange(unittest.TestCase):
    def test_comments_in_code_are_not_counted(self):
        change = prsize.FileChange("src/a.cpp", "src/a.cpp", added=[1, 2, 3], removed=[1])
        count = prsize.count_change(change, "code", "int old;\n", "/// doc\nint f();\n\n")
        self.assertEqual((count.code, count.comment), (2, 2))

    def test_docs_never_count_as_code_and_other_files_always_do(self):
        change = prsize.FileChange("README.md", "README.md", added=[1, 2])
        self.assertEqual(prsize.count_change(change, "docs", "", "a\nb\n").code, 0)
        change = prsize.FileChange("CMakeLists.txt", "CMakeLists.txt", added=[1], removed=[1])
        self.assertEqual(prsize.count_change(change, "other", "", "").code, 2)


class Kind(unittest.TestCase):
    def test_paths_and_suffixes(self):
        kinds = [prsize._kind(p, CFG) for p in ("include/x.hpp", "test/t.cpp", "docs/a.txt", "README.md", "CMakeLists.txt")]
        self.assertEqual(kinds, ["code", "test", "docs", "docs", "other"])


class Judge(unittest.TestCase):
    def test_within_budget(self):
        report = prsize.judge([prsize.Count("src/a.cpp", "code", 5, 3), prsize.Count("test/t.cpp", "test", 6, 0)], CFG)
        self.assertEqual((report.code_lines, report.test_lines, report.code_files), (5, 6, 1))
        self.assertFalse(report.docs_only)
        self.assertEqual(report.warnings, [])
        self.assertIn("Within budget.", prsize.markdown(report, CFG))

    def test_every_limit_exceeded(self):
        counts = [prsize.Count(f"src/{i}.cpp", "code", 4, 0) for i in range(3)] + [prsize.Count("test/t.cpp", "test", 7, 0)]
        report = prsize.judge(counts, CFG)
        self.assertEqual(len(report.warnings), 3)
        self.assertIn("Over budget", prsize.markdown(report, CFG))

    def test_docs_only_uses_the_docs_budget(self):
        counts = [prsize.Count("README.md", "docs", 0, 15), prsize.Count("src/a.cpp", "code", 0, 10)]
        report = prsize.judge(counts, CFG)
        self.assertTrue(report.docs_only)
        self.assertEqual(report.docs_lines, 25)
        self.assertEqual(len(report.warnings), 1)
        self.assertIn("Only documentation changed", prsize.markdown(prsize.judge(counts[:1], CFG), CFG))


class Measure(unittest.TestCase):
    """End to end, against a real git repository."""

    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.repo = self.dir.name
        self._git("init", "-q", "-b", "main")
        self._git("config", "user.email", "t@example.com")
        self._git("config", "user.name", "t")
        self._write("src/a.cpp", "int a() { return 1; }\n")
        self._git("add", "-A")
        self._git("commit", "-qm", "base")
        self._git("checkout", "-qb", "work")

    def tearDown(self):
        self.dir.cleanup()

    def _git(self, *args):
        subprocess.run(["git", "-C", self.repo, *args], check=True, capture_output=True)

    def _write(self, path, text):
        p = Path(self.repo, path)
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text)

    def test_committed_change(self):
        self._write("src/a.cpp", "/// Returns two.\nint a() { return 2; }\n")
        self._write("test/a_tests.cpp", "// test\nint t = a();\n")
        self._git("add", "-A")
        self._git("commit", "-qm", "work")
        report = prsize.measure(self.repo, "main", "HEAD", CFG)
        self.assertEqual((report.code_lines, report.test_lines, report.code_files), (2, 1, 1))

    def test_worktree_edit_of_a_tracked_file(self):
        self._write("src/a.cpp", "int a() { return 3; }\n// note\n")
        report = prsize.measure(self.repo, "main", None, CFG)
        self.assertEqual(report.code_lines, 2)

    def test_worktree_counts_new_files_git_does_not_track(self):
        self._write(".gitignore", "out/\n")
        self._write("src/b.cpp", "// note\nint b();\nint c();\n")
        self._write("out/d.cpp", "int d();\n")
        Path(self.repo, "src/image.png").write_bytes(b"\x89\0\n")
        Path(self.repo, "src/link").symlink_to("nowhere")
        report = prsize.measure(self.repo, "main", None, CFG)
        self.assertEqual((report.code_lines, report.code_files), (2, 1))
        self.assertEqual(prsize.measure(self.repo, "main", "HEAD", CFG).code_lines, 0)

    def test_worktree_change_and_deleted_file(self):
        self._write("docs/guide.md", "# Guide\n")
        Path(self.repo, "src/a.cpp").unlink()
        report = prsize.measure(self.repo, "main", None, CFG)
        self.assertEqual(report.code_lines, 1)
        self.assertFalse(report.docs_only)


if __name__ == "__main__":
    unittest.main()
