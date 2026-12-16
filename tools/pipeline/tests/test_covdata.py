import gzip
import json
import shutil
import tempfile
import unittest
from pathlib import Path

from covdata import Coverage, Gap, Metric

FIXTURES = Path(__file__).parent / "fixtures" / "cov"
VERSIONS = FIXTURES.parent / "versions"
# fixtures/cov/f.cpp.txt (the source these files were recorded from; kept as
# text so clang-format leaves its line numbers alone), lines 1-6: classify(int a, int b)


class Gcc(unittest.TestCase):
    def test_lines_branches_conditions_paths(self):
        cov = Coverage()
        cov.add_gcov(gzip.decompress((FIXTURES / "gcc.gcov.json.gz").read_bytes()).decode())
        c = cov.range("f.cpp", 1, 6)
        self.assertEqual(c.line, Metric(5, 5))  # GCC lists no line for the closing brace
        self.assertEqual(c.branch, Metric(6, 8))
        self.assertEqual(c.missing_branch_lines, [3])
        self.assertEqual(c.mcdc, Metric(6, 8))
        self.assertEqual(c.missing_mcdc_lines, [3])
        self.assertEqual(c.path, Metric(8, 18))


class Clang(unittest.TestCase):
    def test_json_and_lcov_agree(self):
        json_cov, lcov = Coverage(), Coverage()
        json_cov.add_llvm_json((FIXTURES / "clang.json").read_text())
        lcov.add_lcov((FIXTURES / "clang.lcov").read_text())
        for cov in (json_cov, lcov):
            c = cov.range("f.cpp", 1, 6)
            self.assertEqual(c.line, Metric(6, 6))
            self.assertEqual(c.branch, Metric(6, 8))
            self.assertIsNone(c.path)
        self.assertEqual(json_cov.range("f.cpp", 1, 6).mcdc, Metric(0, 2))

    def test_code_that_never_runs_and_constant_conditions(self):
        def cov_of(count, regions):
            func = {"name": "f", "filenames": ["/x/a.cpp"], "count": count, "regions": regions, "branches": [[2, 7, 2, 8, 0, 0, 0, 0, 4]]}
            cov = Coverage()
            cov.add_llvm_json(json.dumps({"data": [{"functions": [func]}]}))
            return cov.find("a.cpp").gaps()

        self.assertEqual(cov_of(0, [[1, 1, 3, 2, 0, 0, 0, 0]]), [Gap(n, "f", "line") for n in (1, 2, 3)])
        # It ran and took neither side, so no test can: the condition is a constant.
        self.assertEqual(cov_of(5, [[1, 1, 3, 2, 5, 0, 0, 0]]), [])
        # A line that starts in code that ran, with a region that did not.
        self.assertEqual(cov_of(5, [[1, 1, 4, 2, 5, 0, 0, 0], [2, 9, 3, 4, 0, 0, 0, 0]]), [Gap(3, "f", "line")])

    def test_mcdc_record_of_older_llvm(self):
        cov = Coverage()
        cov.add_llvm_json('{"data":[{"functions":[{"filenames":["/x/a.cpp"],"mcdc_records":[[2,21,2,69,0,5,[true,false]]]}]}]}')
        self.assertEqual(cov.find("a.cpp").conditions, {(2, "", 21): (1, 2)})


class TemplateVersions(unittest.TestCase):
    """fixtures/versions/pick.hpp.txt, used as pick<int> in two files, of which the
    linker keeps one copy, and as pick<long>, where `x > low` is never false."""

    GAP = Gap(4, "pick<long>(long, long)::{lambda(long)#1}::operator()(long) const", "branch")

    @staticmethod
    def gcov(source=VERSIONS / "pick.hpp.txt"):
        reports = [json.loads((VERSIONS / f"{name}.gcov.json").read_text()) for name in ("ints", "main")]
        for f in (f for r in reports for f in r["files"]):
            f["file"] = str(source)
        return [json.dumps(r) for r in reports]

    def test_gcc_finds_the_gap_of_one_version_in_a_lambda(self):
        for reports in (self.gcov(), self.gcov()[::-1]):
            cov = Coverage()
            cov.add_gcov(*reports)
            self.assertEqual(cov.find("pick.hpp.txt").gaps(), [self.GAP])
            c = cov.range("pick.hpp.txt", 1, 13)
            self.assertEqual((c.branch, c.missing_branch_lines, c.missing_lines), (Metric(7, 8), [4], []))

    def test_gcc_without_the_source_still_finds_it(self):
        cov = Coverage()
        cov.add_gcov(*self.gcov("/gone/pick.hpp"))
        self.assertIn(4, [g.line for g in cov.find("pick.hpp").gaps()])

    def test_clang_finds_the_same_gap(self):
        cov = Coverage()
        cov.add_llvm_json((VERSIONS / "clang.json").read_text())
        with_names = [(g.line, g.kind) for g in cov.find("pick.hpp.txt").gaps()]
        self.assertEqual(with_names, [(4, "branch")])
        if shutil.which("c++filt"):
            self.assertEqual(cov.find("pick.hpp.txt").gaps(), [self.GAP])

    def test_branches_only_some_versions_have(self):
        def function(name, line, end, count=1):
            return {"name": name, "demangled_name": name, "start_line": line, "start_column": 1, "end_line": end, "execution_count": count}

        functions = [function(f"f<{t}>()::{{lambda()#1}}", 1, 1) for t in ("int", "long")]
        with tempfile.TemporaryDirectory() as d:
            source = Path(d, "a.hpp")
            source.write_text("[] {\n  a;\n  b;\n}\n")

            def gaps(branches, count):
                branches = [{"count": b, "throw": False} for b in branches]
                lines = [{"line_number": 2, "count": count, "branches": branches}]
                cov = Coverage()
                cov.add_gcov(json.dumps({"files": [{"file": str(source), "functions": functions, "lines": lines}]}))
                return cov.find("a.hpp").gaps()

            both = "f<int>()::{lambda()#1} or f<long>()::{lambda()#1}"
            self.assertEqual(gaps([1, 0], 1), [Gap(2, both, "branch")])
            self.assertEqual(gaps([1, 1], 2), [])
            self.assertEqual(gaps([0, 0], 0), [])  # seen where the line is skipped

    def test_load_prefers_the_report_with_versions(self):
        with tempfile.TemporaryDirectory() as d:
            Path(d, "clang.json").write_text((VERSIONS / "clang.json").read_text())
            Path(d, "clang.lcov").write_text("SF:pick.hpp.txt\nDA:40,0\nend_of_record\n")
            self.assertIsNone(Coverage.load(Path(d)).range("pick.hpp.txt", 40, 40))


class Merging(unittest.TestCase):
    def test_counts_from_two_reports_add_up(self):
        cov = Coverage()
        cov.add_lcov("SF:/r/src/a.cpp\nDA:1,0\nDA:2,0\nBRDA:2,0,0,-\nBRDA:2,0,1,0\nend_of_record\n")
        cov.add_lcov("SF:/r/src/a.cpp\nDA:1,3\nBRDA:2,0,0,1\nend_of_record\n")
        c = cov.range("src/a.cpp", 1, 2)
        self.assertEqual((c.line, c.branch), (Metric(1, 2), Metric(1, 2)))
        self.assertEqual((c.missing_lines, c.missing_branch_lines), ([2], [2]))

    def test_unknown_file_and_uncompiled_range(self):
        cov = Coverage()
        cov.add_lcov("SF:/r/src/a.cpp\nDA:1,1\nend_of_record\n")
        self.assertIsNone(cov.range("src/b.cpp", 1, 9))
        self.assertIsNone(cov.range("src/a.cpp", 5, 9))

    def test_lines_before_any_file_are_ignored(self):
        cov = Coverage()
        cov.add_lcov("DA:1,1\nBRDA:1,0,0,1\n")
        self.assertEqual(cov.files, {})

    def test_metric_percent(self):
        self.assertEqual(Metric(0, 0).percent(), 100.0)
        self.assertEqual(Metric(1, 4).percent(), 25.0)


class Load(unittest.TestCase):
    def test_reads_every_kind_of_report_in_a_tree(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "gcc" / "1").mkdir(parents=True)
            (root / "gcc" / "1" / "f.gcov.json.gz").write_bytes((FIXTURES / "gcc.gcov.json.gz").read_bytes())
            (root / "plain.gcov.json").write_text('{"files":[{"file":"g.cpp","lines":[{"line_number":1,"count":1}],"functions":[{"start_line":1}]}]}')
            (root / "clang.lcov").write_text((FIXTURES / "clang.lcov").read_text())
            (root / "clang.json").write_text((FIXTURES / "clang.json").read_text())
            (root / "notes.txt").write_text("ignored")
            cov = Coverage.load(root)
            self.assertTrue(cov.has_paths)
            self.assertIsNotNone(cov.find("g.cpp"))

    def test_empty_directory_is_an_error(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(FileNotFoundError):
                Coverage.load(Path(d))


if __name__ == "__main__":
    unittest.main()
