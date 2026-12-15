import gzip
import tempfile
import unittest
from pathlib import Path

from covdata import Coverage, Metric

FIXTURES = Path(__file__).parent / "fixtures" / "cov"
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
    def test_lcov_and_mcdc(self):
        cov = Coverage()
        cov.add_lcov((FIXTURES / "clang.lcov").read_text())
        cov.add_llvm_json((FIXTURES / "clang.json").read_text())
        c = cov.range("f.cpp", 1, 6)
        self.assertEqual(c.line, Metric(6, 6))
        self.assertEqual(c.branch, Metric(6, 8))
        self.assertEqual(c.mcdc, Metric(0, 2))
        self.assertIsNone(c.path)

    def test_mcdc_record_of_older_llvm(self):
        cov = Coverage()
        cov.add_llvm_json('{"data":[{"functions":[{"filenames":["/x/a.cpp"],"mcdc_records":[[2,21,2,69,0,5,[true,false]]]}]}]}')
        self.assertEqual(cov.find("a.cpp").conditions, {(2, 21): (1, 2)})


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
