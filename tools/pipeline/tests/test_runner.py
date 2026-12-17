import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

import runner

CONFIG = (Path(__file__).resolve().parents[3] / ".github" / "pipeline.toml").read_text()
HEADER = (
    "#pragma once\n/// @brief Sign.\n///\n/// @code\n/// int s = sign(-4);  // -1\n/// @endcode\n///\n"
    "/// @param x Value.\n/// @return -1, 0 or 1.\nint sign(int x);\n"
)
SOURCE = '#include "a.hpp"\nint sign(int x) {\n  if (x < 0) { return -1; }\n  return x > 0 ? 1 : 0;\n}\n'


def fake_cmake(lcov, returncode=0):
    """Stands in for `cmake --workflow`: writes a raw LCOV report."""

    def run(argv, cwd, **kwargs):
        preset = argv[-1]
        if lcov is not None:
            raw = Path(cwd, "out", "build", preset, "coverage", "raw")
            raw.mkdir(parents=True, exist_ok=True)
            (raw / "clang.lcov").write_text(lcov)
        return subprocess.CompletedProcess(argv, returncode, "built\n", "")

    return run


FULL = "SF:/x/src/a.cpp\nDA:2,1\nDA:3,1\nDA:4,1\nBRDA:3,0,0,1\nBRDA:3,0,1,1\nBRDA:4,0,0,1\nBRDA:4,0,1,1\nend_of_record\n"
HALF = FULL.replace("BRDA:4,0,1,1", "BRDA:4,0,1,0").replace("BRDA:4,0,0,1", "BRDA:4,0,0,0")


class Repo(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.root = Path(self.dir.name).resolve()
        for path, text in {
            ".github/pipeline.toml": CONFIG,
            "CMakeLists.txt": "project(x)\n",
            "include/a.hpp": HEADER,
            "src/a.cpp": "int unused;\n",
        }.items():
            Path(self.root, path).parent.mkdir(parents=True, exist_ok=True)
            Path(self.root, path).write_text(text)
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.email", "t@example.com")
        self.git("config", "user.name", "t")
        self.git("add", "-A")
        self.git("commit", "-qm", "base")
        Path(self.root, "src/a.cpp").write_text(SOURCE)

    def tearDown(self):
        self.dir.cleanup()

    def git(self, *args):
        subprocess.run(["git", "-C", str(self.root), *args], check=True, capture_output=True)


class Tasks(Repo):
    def test_start_read_clear(self):
        self.assertIsNone(runner.read_task(self.root))
        runner.write_task(self.root, {"workflow": "w"})
        self.assertEqual(runner.read_task(self.root), {"workflow": "w"})
        self.assertTrue(runner.clear_task(self.root))
        self.assertFalse(runner.clear_task(self.root))

    def test_coverage_preset(self):
        self.assertEqual(runner.coverage_preset(self.root), "coverage")
        Path(self.root, "CMakeLists.txt").write_text("project(x)\nset(x_CLANG_ONLY ON)\n")
        self.assertEqual(runner.coverage_preset(self.root), "coverage-clang")


@unittest.skipUnless(shutil.which("doxygen"), "needs doxygen")
class Check(Repo):
    def test_passes_with_full_coverage(self):
        verdict, report = runner.check(self.root, runner.load_config(self.root), "implement-feature", "main", fake_cmake(FULL))
        self.assertEqual(verdict, "pass", report)
        self.assertTrue(Path(self.root, "out/functions/functions.json").exists())

    def test_a_gap_fails_locally_and_is_left_to_codecov_in_ci(self):
        cfg = runner.load_config(self.root)
        for workflow in ("implement-feature", "fix-bug", "refactor", "optimize", "default"):
            verdict, report = runner.check(self.root, cfg, workflow, "main", fake_cmake(HALF))
            self.assertEqual(verdict, "fail")
            self.assertIn("src/a.cpp: never takes a branch on lines 4", report)
            data = json.loads(Path(self.root, "out/functions/functions.json").read_text())
            ci = runner.run_gates(self.root, cfg, workflow, "main", None, data)
            self.assertNotIn("changed_covered", [r.check for r in ci])

    def test_fails_when_the_build_fails(self):
        verdict, report = runner.check(self.root, runner.load_config(self.root), "default", "main", fake_cmake(None, 1))
        self.assertEqual(verdict, "fail")
        self.assertIn("The build or the tests failed", report)

    def test_stop_hook(self):
        hook = {"cwd": str(self.root / "src")}
        self.assertEqual(runner.stop_hook(hook, fake_cmake(HALF)), (0, ""))  # no task: does nothing
        runner.write_task(self.root, {"workflow": "implement-feature", "base": "main"})
        for _ in range(3):
            code, report = runner.stop_hook(hook, fake_cmake(HALF))
            self.assertEqual(code, 2)
            self.assertIn("not done until these gates pass", report)
        code, report = runner.stop_hook(hook, fake_cmake(HALF))
        self.assertEqual(code, 0)
        self.assertIn("Stop and ask the user", report)
        code, _ = runner.stop_hook(hook, fake_cmake(FULL))
        self.assertEqual((code, runner.read_task(self.root)["attempts"]), (0, 0))

    def test_stop_hook_of_a_subagent(self):
        hook = {"cwd": str(self.root), "agent_id": "a/1"}
        for _ in range(3):
            code, report = runner.stop_hook(hook, fake_cmake(HALF), workflow="implement-feature", base="main")
            self.assertEqual(code, 2)
            self.assertIn("Gates: implement-feature", report)
        code, report = runner.stop_hook(hook, fake_cmake(HALF), workflow="implement-feature", base="main")
        self.assertEqual(code, 0)
        self.assertIn("Stop and ask the user", report)
        self.assertIsNone(runner.read_task(self.root))  # no task needed or written
        other = {"cwd": str(self.root), "agent_id": "b"}  # each subagent counts its own attempts
        self.assertEqual(runner.stop_hook(other, fake_cmake(HALF), workflow="implement-feature", base="main")[0], 2)
        self.assertEqual(runner.stop_hook(hook, fake_cmake(FULL), workflow="implement-feature", base="main")[0], 0)

    def test_stop_hook_outside_a_repository(self):
        with tempfile.TemporaryDirectory() as d:
            self.assertEqual(runner.stop_hook({"cwd": d}), (0, ""))


if __name__ == "__main__":
    unittest.main()
