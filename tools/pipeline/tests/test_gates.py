import unittest

import gates
import prsize
from gates import ASK, FAIL, PASS

GATES = {
    "protected_paths": [".clang-tidy", "cmake/"],
    "suppressions": ["NOLINT", "-Wno-"],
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
    def test_only_functions_with_added_lines_are_checked(self):
        funcs = [fn("a", start=10, end=20), fn("b", start=30, end=40, branch=50.0)]
        r = gates.changed_covered(change([("src/a.cpp", "code", 1, [(12, "x")])], funcs), GATES)
        self.assertEqual((r.level, r.message), (PASS, "1 function(s) at 100% branch coverage"))

    def test_thresholds(self):
        ask = gates.changed_covered(change([("src/a.cpp", "code", 1, [(12, "x")])], [fn("a", branch=95.0, missing=[14])]), GATES)
        self.assertEqual(ask.level, ASK)
        self.assertIn("a(): branch coverage 95% (branches not taken on lines 14 of src/a.cpp)", ask.message)
        funcs = [fn("a", branch=50.0), fn("b", start=21, end=29, branch=95.0), fn("c", start=30, end=39, covered=False)]
        fail = gates.changed_covered(change([("src/a.cpp", "code", 3, [(12, "x"), (22, "y"), (31, "z")])], funcs), GATES)
        self.assertEqual(fail.level, FAIL)
        self.assertIn("a(): branch coverage 50%;", fail.message)
        self.assertIn("c(): no test runs it", fail.message)
        self.assertIn("b(): branch coverage 95%", fail.message)

    def test_nothing_changed_and_not_measured(self):
        self.assertEqual(gates.changed_covered(change([], [fn("a")]), GATES).message, "no functions to check")
        r = gates.changed_covered(change([("src/a.cpp", "code", 1, [(12, "x")])], [fn("a")], measured=False), GATES)
        self.assertEqual(r.level, FAIL)


class TargetsCovered(unittest.TestCase):
    def test_targets_come_from_fn_tags_in_added_tests(self):
        tests = ("test/t.cpp", "test", 2, [(5, 'tag("fn:a") / "x"_test = [] {};'), (6, 'tag( "fn:b" ) / "y"_test')])
        r = gates.targets_covered(change([tests], [fn("a"), fn("b", branch=95.0)]), GATES)
        self.assertEqual(r.level, ASK)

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

    def test_unknown_workflow(self):
        with self.assertRaises(KeyError):
            gates.run(change([]), "nope", self.CFG)


if __name__ == "__main__":
    unittest.main()
