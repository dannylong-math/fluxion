"""Per-line coverage from the raw reports of `cmake --workflow --preset coverage`.

GCC writes gcov JSON (lines, branches, conditions for MC/DC, prime paths);
Clang writes an LCOV export (lines, branches) and an llvm-cov JSON export
(MC/DC records). Counts from several translation units and template
instantiations are merged by source line.
"""

from __future__ import annotations

import gzip
import json
from dataclasses import dataclass, field
from pathlib import Path


@dataclass
class FileCoverage:
    lines: dict[int, int] = field(default_factory=dict)  # line -> execution count
    branches: dict[tuple[int, int], bool] = field(default_factory=dict)  # (line, index) -> taken
    conditions: dict[tuple[int, int], tuple[int, int]] = field(default_factory=dict)  # (line, key) -> (covered, total)
    paths: list[tuple[int, int, int]] = field(default_factory=list)  # (function start line, covered, total)


@dataclass
class Metric:
    covered: int = 0
    total: int = 0

    def percent(self) -> float:
        """A metric with nothing to cover counts as 100%."""
        return 100.0 if self.total == 0 else 100.0 * self.covered / self.total

    def add(self, other: Metric) -> None:
        self.covered += other.covered
        self.total += other.total


@dataclass
class RangeCoverage:
    line: Metric
    branch: Metric
    mcdc: Metric
    path: Metric | None  # None when the compiler cannot measure paths (Clang)
    missing_lines: list[int]
    missing_branch_lines: list[int]
    missing_mcdc_lines: list[int]


class Coverage:
    def __init__(self) -> None:
        self.files: dict[str, FileCoverage] = {}
        self.has_paths = False

    @classmethod
    def load(cls, directory: Path) -> Coverage:
        """Read every raw report under `directory`."""
        cov = cls()
        found = False
        for p in sorted(directory.rglob("*")):
            name = p.name
            if not p.is_file():
                continue
            if name.endswith(".gcov.json.gz"):
                cov.add_gcov(gzip.decompress(p.read_bytes()).decode())
            elif name.endswith(".gcov.json"):
                cov.add_gcov(p.read_text())
            elif name.endswith((".lcov", ".info")):
                cov.add_lcov(p.read_text())
            elif name.endswith(".json"):
                cov.add_llvm_json(p.read_text())
            else:
                continue
            found = True
        if not found:
            raise FileNotFoundError(f"no coverage reports in {directory}")
        return cov

    def _file(self, name: str) -> FileCoverage:
        return self.files.setdefault(name, FileCoverage())

    def add_gcov(self, text: str) -> None:
        for f in json.loads(text).get("files", []):
            fc = self._file(f["file"])
            for line in f.get("lines", []):
                n = line["line_number"]
                fc.lines[n] = fc.lines.get(n, 0) + line.get("count", 0)
                branches = [b for b in line.get("branches", []) if not b.get("throw", False)]
                for i, b in enumerate(branches):
                    fc.branches[(n, i)] = fc.branches.get((n, i), False) or b.get("count", 0) > 0
                for i, c in enumerate(line.get("conditions", [])):
                    old = fc.conditions.get((n, i), (0, 0))
                    fc.conditions[(n, i)] = (max(old[0], c.get("covered", 0)), max(old[1], c.get("count", 0)))
            for func in f.get("functions", []):
                if "total_prime_paths" in func:
                    self.has_paths = True
                    fc.paths.append((func["start_line"], func.get("covered_prime_paths", 0), func["total_prime_paths"]))

    def add_lcov(self, text: str) -> None:
        fc = None
        index: dict[int, int] = {}
        for line in text.splitlines():
            if line.startswith("SF:"):
                fc = self._file(line[3:])
                index = {}
            elif fc is not None and line.startswith("DA:"):
                n, count = line[3:].split(",")[:2]
                fc.lines[int(n)] = fc.lines.get(int(n), 0) + int(count)
            elif fc is not None and line.startswith("BRDA:"):
                parts = line[5:].split(",")
                n = int(parts[0])
                i = index.get(n, 0)
                index[n] = i + 1
                taken = len(parts) > 3 and parts[3] not in ("-", "0")
                fc.branches[(n, i)] = fc.branches.get((n, i), False) or taken

    def add_llvm_json(self, text: str) -> None:
        """MC/DC records from an llvm-cov export, merged by source location."""
        for data in json.loads(text).get("data", []):
            for func in data.get("functions", []):
                fc = self._file(func["filenames"][0])
                for rec in func.get("mcdc_records", []):
                    # The record's layout changed between LLVM versions; the
                    # per-condition "covered" flags are its first list.
                    line, col = rec[0], rec[1]
                    flags = next((x for x in rec[4:] if isinstance(x, list)), [])
                    old = fc.conditions.get((line, col), (0, len(flags)))
                    fc.conditions[(line, col)] = (max(old[0], sum(1 for f in flags if f)), old[1])

    def find(self, path: str) -> FileCoverage | None:
        """The data of a file given relative to the repository root."""
        for name, fc in self.files.items():
            if name == path or name.endswith("/" + path):
                return fc
        return None

    def range(self, path: str, start: int, end: int) -> RangeCoverage | None:
        """Coverage of lines `start` to `end` of a file, or None when no test
        compiled them (an unused template, or code evaluated only at compile
        time)."""
        fc = self.find(path)
        if fc is None:
            return None
        inside = lambda key: start <= key[0] <= end  # noqa: E731
        line, branch, mcdc = Metric(), Metric(), Metric()
        missing_lines: list[int] = []
        missing_branch: list[int] = []
        missing_mcdc: list[int] = []
        for n in sorted(k for k in fc.lines if start <= k <= end):
            line.total += 1
            if fc.lines[n] > 0:
                line.covered += 1
            else:
                missing_lines.append(n)
        if line.total == 0:
            return None
        for key in sorted(filter(inside, fc.branches)):
            branch.total += 1
            if fc.branches[key]:
                branch.covered += 1
            elif key[0] not in missing_branch:
                missing_branch.append(key[0])
        for key in sorted(filter(inside, fc.conditions)):
            covered, total = fc.conditions[key]
            mcdc.add(Metric(covered, total))
            if covered < total and key[0] not in missing_mcdc:
                missing_mcdc.append(key[0])
        path_metric = None
        if self.has_paths:
            path_metric = Metric()
            for first, covered, total in fc.paths:
                if start <= first <= end:
                    path_metric.add(Metric(covered, total))
        return RangeCoverage(line, branch, mcdc, path_metric, missing_lines, missing_branch, missing_mcdc)
