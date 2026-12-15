import shutil
import tempfile
import unittest
from pathlib import Path

import functions
import index
from covdata import Coverage, Metric, RangeCoverage

HEADER = """\
#pragma once
namespace lib {
/// @brief Adds.
/// @param a First.
/// @param b Second.
/// @return The sum.
int add(int a, int b);

/// @brief Half documented.
/// @param x The value.
int half(int x);

void bare(int y);

/// @brief Prints nothing.
///
/// @code
/// lib::quiet();
/// @endcode
void quiet();

/// @brief A point.
struct Point {
  /// @brief Builds a point.
  /// @param x Abscissa.
  explicit Point(int x) : x_{x} {}
  /// @brief Abscissa.
  /// @return x.
  [[nodiscard]] constexpr int x() const { return x_; }
  int x_;
};

/// @brief Identity.
/// @tparam T Any type.
/// @param v The value.
/// @return `v`.
template<typename T> T same(T v) { return v; }

/// @brief A pointer.
/// @return Null.
void *nothing();
}
"""

SOURCE = """\
#include "lib.hpp"
namespace lib {
int add(int a, int b) { return a + b; }
int half(int x) { return x / 2; }
void bare(int y) { (void)y; }
void quiet() {}
void *nothing() { return nullptr; }
namespace { int helper() { return 1; } }
}
/// @brief Global.
/// @return One.
int global() { return 1; }
"""

RULES = {"tested_branch": 100}


@unittest.skipUnless(shutil.which("doxygen"), "needs doxygen")
class Collect(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "include").mkdir()
            (root / "src").mkdir()
            (root / "include" / "lib.hpp").write_text(HEADER)
            (root / "include" / "aaa.hpp").write_text("#pragma once\n/// @brief Global.\n/// @return One.\nint global();\n")
            (root / "src" / "lib.cpp").write_text(SOURCE)
            cls.funcs = {f.name: f for f in functions.collect(root, ["include", "src"], ["include/"])[0]}
            funcs, types = functions.collect(root, ["include", "src"], ["include/"], require_examples=True)
            cls.strict = {f.name: f for f in funcs}
            cls.types = {t.name: t for t in types}

    def test_declared_in_header_defined_in_source(self):
        f = self.funcs["lib::add"]
        self.assertEqual((f.file, f.body_file, f.body_start, f.body_end), ("include/lib.hpp", "src/lib.cpp", 3, 3))
        self.assertTrue(f.public)
        self.assertEqual(f.signature, "lib::add(int a, int b)")
        self.assertEqual(f.docs, "complete")

    def test_global_function_listed_once_as_public(self):
        f = self.funcs["global"]
        self.assertEqual((f.file, f.body_file, f.public), ("include/aaa.hpp", "src/lib.cpp", True))

    def test_missing_documentation(self):
        self.assertEqual((self.funcs["lib::half"].docs, self.funcs["lib::half"].docs_missing), ("partial", ["@return"]))
        self.assertEqual(self.funcs["lib::bare"].docs, "none")
        self.assertEqual(self.funcs["lib::bare"].docs_missing, ["brief", "@param y"])
        self.assertEqual(self.funcs["lib::nothing"].docs, "complete")  # void * returns a value
        self.assertEqual(self.funcs["lib::quiet"].docs, "complete")  # void needs no @return

    def test_members_templates_and_private_helpers(self):
        self.assertEqual(self.funcs["lib::Point::Point"].docs, "complete")  # constructors have no return
        self.assertEqual(self.funcs["lib::Point::x"].docs, "complete")
        self.assertTrue(self.funcs["lib::same"].is_template)
        helper = next(f for name, f in self.funcs.items() if name.endswith("helper"))
        self.assertFalse(helper.public)


    def test_examples_required_of_free_functions_and_classes(self):
        self.assertEqual(self.strict["lib::add"].docs_missing, [functions.EXAMPLE])
        self.assertEqual(self.strict["lib::add"].docs, "partial")
        self.assertEqual(self.strict["lib::quiet"].docs, "complete")
        self.assertEqual(self.strict["lib::Point::x"].docs, "complete")  # members need none
        self.assertEqual(self.strict["lib::bare"].docs_missing, ["brief", "@param y", functions.EXAMPLE])
        point = self.types["lib::Point"]
        self.assertEqual((point.file, point.public, point.docs, point.docs_missing), ("include/lib.hpp", True, "partial", [functions.EXAMPLE]))

    def test_types_in_json(self):
        data = index.to_json([], True, list(self.types.values()))
        self.assertEqual(data["types"][0]["name"], "lib::Point")


class Status(unittest.TestCase):
    def fn(self, public=True, docs="complete", body=10):
        return functions.Function("f", "f()", "include/f.hpp", 1, "src/f.cpp", body, body + 2, public, False, docs, ["brief"] if docs != "complete" else [])

    def cov(self, covered):
        return RangeCoverage(Metric(3, 3), Metric(covered, 2), Metric(0, 0), None, [], [], [])

    def test_tested_needs_full_branch_coverage_and_docs(self):
        self.assertEqual(index.status_of(self.fn(), self.cov(2), RULES), ("tested", []))
        status, reasons = index.status_of(self.fn(docs="none"), self.cov(1), RULES)
        self.assertEqual(status, "draft")
        self.assertEqual(reasons, ["documentation incomplete: brief", "branch coverage 50% < 100%"])
        self.assertEqual(index.status_of(self.fn(public=False, docs="none"), self.cov(2), RULES)[0], "tested")

    def test_no_coverage(self):
        self.assertEqual(index.status_of(self.fn(), None, RULES)[1], ["no coverage data: no test compiles it"])
        self.assertEqual(index.status_of(self.fn(), None, RULES, measured=False)[1], ["coverage not measured in this run"])

    def test_build_skips_declarations_and_reports(self):
        cov = Coverage()
        cov.add_lcov("SF:/r/src/f.cpp\nDA:10,1\nDA:11,0\nBRDA:10,0,0,1\nend_of_record\n")
        funcs = [self.fn(), functions.Function("g", "g()", "include/g.hpp", 1, None, 0, 0, True, False, "complete", [])]
        entries = index.build(funcs, cov, RULES)
        self.assertEqual(len(entries), 1)
        data = index.to_json(entries)
        self.assertEqual(data["counts"], {"draft": 0, "tested": 1})
        self.assertEqual(data["functions"][0]["coverage"]["line"], {"covered": 1, "total": 2, "percent": 50.0})
        self.assertIsNone(data["functions"][0]["coverage"]["path"])
        text = index.markdown(entries)
        self.assertIn("| `f()` (src/f.cpp:10) | tested | complete | 50% | 100% | 100% | – |  |", text)

    def test_unmeasured_entries_in_json_and_markdown(self):
        entries = index.build([self.fn()], None, RULES)
        self.assertIsNone(index.to_json(entries)["functions"][0]["coverage"])
        self.assertIn("| – | – | – | – |", index.markdown(entries))


if __name__ == "__main__":
    unittest.main()
