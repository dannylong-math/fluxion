import unittest

import gates
import prsize
from gates import ASK, FAIL, PASS

GATES = {
    "protected_paths": [".clang-tidy", "cmake/"],
    "suppressions": ["NOLINT", "-Wno-"],
    "stub_markers": ["STUB(#", " STUBBED"],
    "branch_accept": 100,
    "branch_ask": 90,
}


def fn(name, body_file="src/a.cpp", start=10, end=20, branch=100.0, missing=(), public=True, docs="complete", covered=True):
    cov = None
    if covered:
        cov = {"branch": {"percent": branch}, "missing_branch_lines": list(missing)}
    return {
        "name": name,
        "signature": name + "()",
        "file": "include/a.hpp",
        "body_file": body_file,
        "body_start": start,
        "body_end": end,
        "public": public,
        "docs": docs,
        "docs_missing": [] if docs == "complete" else ["brief"],
        "coverage": cov,
    }


def change(files, funcs=(), measured=True, types=()):
    """files: (path, kind, code lines, added (line, text) pairs)."""
    diff, counts = [], []
    for path, kind, code, added in files:
        diff.append(prsize.FileChange(path, path, added=[n for n, _ in added], added_text=[t for _, t in added]))
        counts.append(prsize.Count(path, kind, code, 0))
    return gates.Change(diff, counts, list(funcs), measured, list(types))


class Suppressions(unittest.TestCase):
    def test_added_suppression_fails_outside_docs_and_pipeline_files(self):
        c = change(
            [
                ("src/a.cpp", "code", 1, [(3, "int x; // NOLINT")]),
                ("AGENTS.md", "docs", 0, [(1, "never add NOLINT")]),
                ("tools/pipeline/gates.py", "other", 1, [(1, '"NOLINT"')]),
                ("CMakeLists.txt", "other", 1, [(9, "add_compile_options(-Wno-shadow)")]),
            ]
        )
        r = gates.no_suppressions(c, GATES)
        self.assertEqual(r.level, FAIL)
        self.assertIn("src/a.cpp:3 adds `NOLINT`", r.message)
        self.assertIn("CMakeLists.txt:9 adds `-Wno-`", r.message)
        self.assertNotIn("AGENTS.md", r.message)
        self.assertEqual(gates.no_suppressions(change([("src/a.cpp", "code", 1, [(1, "int y;")])]), GATES).level, PASS)


class Stubs(unittest.TestCase):
    def test_added_stubs_and_stubbed_examples_fail(self):
        c = change(
            [
                ("src/a.cpp", "code", 1, [(3, "std::abort();// STUB(#45)")]),
                ("examples/CMakeLists.txt", "test", 1, [(9, "fluxion_add_example(x SOURCES x.cpp STUBBED)")]),
                ("AGENTS.md", "docs", 0, [(1, "mark it STUB(#45)")]),
            ]
        )
        r = gates.no_stubs(c, GATES)
        self.assertEqual((r.level, r.message), (FAIL, "implement these placeholders: src/a.cpp:3, examples/CMakeLists.txt:9"))
        self.assertEqual(gates.no_stubs(change([("src/a.cpp", "code", 1, [(1, "int y;")])]), GATES).level, PASS)


class Protected(unittest.TestCase):
    def test_rule_files(self):
        self.assertEqual(gates.protected_unchanged(change([("cmake/X.cmake", "other", 1, [])]), GATES).level, FAIL)
        self.assertEqual(gates.protected_unchanged(change([("src/a.cpp", "code", 1, [])]), GATES).level, PASS)


class CodeAndTests(unittest.TestCase):
    def test_library_comments_only(self):
        self.assertEqual(gates.library_comments_only(change([("src/a.cpp", "code", 2, [])]), GATES).level, FAIL)
        self.assertEqual(gates.library_comments_only(change([("src/a.cpp", "code", 0, []), ("test/t.cpp", "test", 5, [])]), GATES).level, PASS)

    def test_tests_added(self):
        self.assertEqual(gates.tests_added(change([("test/t.cpp", "test", 3, [])]), GATES).level, PASS)
        self.assertEqual(gates.tests_added(change([("test/t.cpp", "test", 0, []), ("src/a.cpp", "code", 3, [])]), GATES).level, FAIL)


class ChangedCovered(unittest.TestCase):
    LINE_12 = [("src/a.cpp", "code", 1, [(12, "x")])]

    def check(self, files, funcs=(), gaps=(), measured=True):
        c = change(files, funcs, measured)
        c.gaps = [{"file": f, "line": n, "version": v, "kind": k} for f, n, v, k in gaps]
        return gates.changed_covered(c, GATES)

    def test_the_whole_function_counts_in_each_version(self):
        gaps = [
            ("src/a.cpp", 14, "a<int>()", "branch"),
            ("src/a.cpp", 15, "a<int>()", "line"),
            ("src/a.cpp", 16, "a<int>()", "line"),
            ("src/a.cpp", 14, "a<long>()", "branch"),
            ("src/a.cpp", 35, "b()", "line"),  # not touched
            ("src/z.cpp", 14, "z()", "line"),  # another file
        ]
        r = self.check(self.LINE_12, [fn("a", start=10, end=20), fn("b", start=30, end=40)], gaps)
        self.assertEqual(r.level, FAIL)
        self.assertTrue(r.message.startswith("add tests that reach this code: "))
        self.assertIn("src/a.cpp, `a<int>()`: never runs lines 15, 16; never takes a branch on lines 14", r.message)
        self.assertIn("src/a.cpp, `a<long>()`: never takes a branch on lines 14", r.message)
        self.assertNotIn("35", r.message)
        self.assertNotIn("z.cpp", r.message)

    def test_one_branch_is_enough_to_fail(self):
        # No reviewer can accept it: Codecov would fail it as well.
        funcs = [fn("a", branch=99.0)]
        self.assertEqual(self.check(self.LINE_12, funcs, [("src/a.cpp", 14, "a()", "branch")]).level, FAIL)
        self.assertEqual(self.check(self.LINE_12, funcs).level, PASS)

    def test_changed_lines_outside_every_function(self):
        r = self.check(self.LINE_12, [], [("src/a.cpp", 12, "", "line")])
        self.assertEqual((r.level, r.message), (FAIL, "add tests that reach this code: src/a.cpp: never runs lines 12"))

    def test_a_function_no_test_compiles(self):
        r = self.check(self.LINE_12, [fn("a", covered=False)])
        self.assertEqual((r.level, r.message), (FAIL, "add tests that reach this code: a(): no test runs it"))

    def test_nothing_changed_and_not_measured(self):
        gap = [("test/t.cpp", 12, "t()", "line")]
        self.assertEqual(self.check([("test/t.cpp", "test", 1, [(12, "x")])], gaps=gap).level, PASS)
        self.assertEqual(self.check(self.LINE_12, [fn("a")], measured=False).level, FAIL)


class TargetsCovered(unittest.TestCase):
    def test_targets_come_from_fn_tags_in_added_tests(self):
        tests = ("test/t.cpp", "test", 2, [(5, 'tag("fn:a") / "x"_test = [] {};'), (6, 'tag( "fn:b" ) / "y"_test')])
        r = gates.targets_covered(change([tests], [fn("a"), fn("b", branch=95.0)]), GATES)
        self.assertEqual(r.level, ASK)

    def test_thresholds(self):
        tests = ("test/t.cpp", "test", 1, [(5, 'tag("fn:a") tag("fn:b") tag("fn:c")')])
        ask = gates.targets_covered(change([tests], [fn("a", branch=95.0, missing=[14]), fn("b"), fn("c")]), GATES)
        self.assertEqual(ask.level, ASK)
        self.assertIn("a(): branch coverage 95% (branches not taken on lines 14 of src/a.cpp)", ask.message)
        fail = gates.targets_covered(change([tests], [fn("a", branch=50.0), fn("b", branch=95.0), fn("c", covered=False)]), GATES)
        self.assertEqual(fail.level, FAIL)
        for text in ("a(): branch coverage 50%;", "c(): no test runs it", "b(): branch coverage 95%"):
            self.assertIn(text, fail.message)
        self.assertEqual(gates.targets_covered(change([tests], [fn("a"), fn("b"), fn("c")], measured=False), GATES).level, FAIL)

    def test_no_tags_and_unknown_tags(self):
        self.assertEqual(gates.targets_covered(change([("test/t.cpp", "test", 1, [(1, "int x;")])]), GATES).level, FAIL)
        tests = ("test/t.cpp", "test", 1, [(5, 'tag("fn:ghost")'), (6, 'tag("fn:a")')])
        r = gates.targets_covered(change([tests], [fn("a")]), GATES)
        self.assertEqual((r.level, r.message), (FAIL, "tags name no function in the index: ghost"))
        r = gates.targets_covered(change([tests], [fn("a", branch=10.0)]), GATES)
        self.assertTrue(r.message.endswith("; tags name no function in the index: ghost"))


class Documented(unittest.TestCase):
    def test_public_functions_in_changed_files(self):
        funcs = [fn("a", docs="partial"), fn("b", docs="none", public=False), fn("c", body_file="src/z.cpp", docs="none")]
        funcs[2]["file"] = "include/z.hpp"
        r = gates.changed_documented(change([("src/a.cpp", "code", 1, [])], funcs), GATES)
        self.assertEqual((r.level, r.message), (FAIL, "document every public function and class in the files you changed: a(): brief"))
        self.assertEqual(gates.changed_documented(change([("README.md", "docs", 0, [])], funcs), GATES).level, PASS)

    def test_public_classes_in_changed_files(self):
        def ty(name, file, public=True, missing=("@code example",)):
            return {"name": name, "file": file, "line": 1, "public": public, "docs": "partial" if missing else "complete", "docs_missing": list(missing)}

        types = [ty("P", "include/a.hpp"), ty("Q", "include/a.hpp", public=False), ty("R", "include/b.hpp"), ty("S", "include/a.hpp", missing=())]
        r = gates.changed_documented(change([("include/a.hpp", "code", 1, [])], types=types), GATES)
        self.assertEqual((r.level, r.message), (FAIL, "document every public function and class in the files you changed: P: @code example"))
        r = gates.changed_documented(change([("include/b.hpp", "code", 0, [])], types=types[3:]), GATES)
        self.assertEqual(r.level, PASS)


class RunAndReport(unittest.TestCase):
    CFG = {"gates": GATES, "workflows": {"w": {"checks": ["tests_added", "protected_unchanged"]}}}

    def test_run_verdict_and_markdown(self):
        results = gates.run(change([("test/t.cpp", "test", 1, [])]), "w", self.CFG)
        self.assertEqual(gates.verdict(results), PASS)
        self.assertIn("All gates pass.", gates.markdown(results, "w"))
        ask = [gates.Result("x", ASK, "a|b")]
        self.assertEqual(gates.verdict(ask), ASK)
        self.assertIn("a\\|b", gates.markdown(ask, "w"))
        fail = results + [gates.Result("y", FAIL, "no")]
        self.assertEqual(gates.verdict(fail), FAIL)
        self.assertIn("Gates fail.", gates.markdown(fail, "w"))

    def test_local_checks_only_run_locally(self):
        cfg = {"gates": GATES, "workflows": {"w": {"checks": ["tests_added"], "local_checks": ["changed_covered"]}}}
        names = [[r.check for r in gates.run(change([]), "w", cfg, local)] for local in (False, True)]
        self.assertEqual(names, [["tests_added"], ["tests_added", "changed_covered"]])

    def test_unknown_workflow(self):
        with self.assertRaises(KeyError):
            gates.run(change([]), "nope", self.CFG)


if __name__ == "__main__":
    unittest.main()
