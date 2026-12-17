"""Per-line coverage from the raw reports of `cmake --workflow --preset coverage`.

GCC writes gcov JSON (lines, branches, conditions for MC/DC, prime paths);
Clang writes an llvm-cov JSON export (regions, branches, MC/DC records) and the
same as LCOV, which is only read without the JSON. Counts from several
translation units are merged, but the versions of a template (`pick<int>`,
`pick<long>`) are kept apart: a branch counts as taken only when each version
takes it.
"""

from __future__ import annotations

import gzip
import json
import shutil
import subprocess
from dataclasses import dataclass, field
from pathlib import Path

import versions


@dataclass
class FileCoverage:
    # A version is the full name of a function, or "" when it is not known.
    lines: dict[tuple[int, str], int] = field(default_factory=dict)  # (line, version) -> execution count
    branches: dict[tuple[int, str, int], bool] = field(default_factory=dict)  # (line, version, index) -> taken
    conditions: dict[tuple[int, str, int], tuple[int, int]] = field(default_factory=dict)  # (line, version, key) -> (covered, total)
    paths: list[tuple[int, int, int]] = field(default_factory=list)  # (function start line, covered, total)


    def add_line(self, line: int, version: str, count: int) -> None:
        self.lines[(line, version)] = self.lines.get((line, version), 0) + count

    def add_branch(self, line: int, version: str, index: int, taken: bool) -> None:
        key = (line, version, index)
        self.branches[key] = self.branches.get(key, False) or taken

    def gaps(self) -> list[Gap]:
        """Every line that a version never runs and, on the lines it does run,
        every branch it never takes."""
        found = {Gap(n, version, "line") for (n, version), count in self.lines.items() if count == 0}
        for (n, version, _), taken in self.branches.items():
            if not taken and Gap(n, version, "line") not in found:
                found.add(Gap(n, version, "branch"))
        return sorted(found)


@dataclass(frozen=True, order=True)
class Gap:
    line: int
    version: str
    kind: str  # line | branch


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
        gcov: list[str] = []
        for p in sorted(directory.rglob("*")):
            name = p.name
            if not p.is_file():
                continue
            if name.endswith(".gcov.json.gz"):
                gcov.append(gzip.decompress(p.read_bytes()).decode())
            elif name.endswith(".gcov.json"):
                gcov.append(p.read_text())
            elif name.endswith((".lcov", ".info")):
                if p.with_suffix(".json").exists():
                    continue  # the same data, with the versions of a template merged
                cov.add_lcov(p.read_text())
            elif name.endswith(".json"):
                cov.add_llvm_json(p.read_text())
            else:
                continue
            found = True
        if not found:
            raise FileNotFoundError(f"no coverage reports in {directory}")
        cov.add_gcov(*gcov)
        return cov

    def _file(self, name: str) -> FileCoverage:
        return self.files.setdefault(name, FileCoverage())

    def add_gcov(self, *texts: str) -> None:
        """All gcov reports of a run, one for each object file."""
        reports = [json.loads(text) for text in texts]
        ran = {version for report in reports for version in versions.executed(report)}
        for f in (f for report in reports for f in report.get("files", [])):
            fc = self._file(f["file"])
            for row in versions.rows(f, ran):
                if row.count is not None:
                    fc.add_line(row.line, row.version, row.count)
                for i, b in enumerate(row.branches):
                    fc.add_branch(row.line, row.version, i, b.get("count", 0) > 0)
                for i, c in enumerate(row.conditions):
                    key = (row.line, row.version, i)
                    old = fc.conditions.get(key, (0, 0))
                    fc.conditions[key] = (max(old[0], c.get("covered", 0)), max(old[1], c.get("count", 0)))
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
                fc.add_line(int(n), "", int(count))
            elif fc is not None and line.startswith("BRDA:"):
                parts = line[5:].split(",")
                n = int(parts[0])
                i = index.get(n, 0)
                index[n] = i + 1
                taken = len(parts) > 3 and parts[3] not in ("-", "0")
                fc.add_branch(n, "", i, taken)

    def add_llvm_json(self, text: str) -> None:
        """Lines, branches and MC/DC from an llvm-cov export, which has one
        record for each version of a template."""
        exported = [f for data in json.loads(text).get("data", []) for f in data.get("functions", [])]
        names = _demangle([f.get("name", "") for f in exported])
        for func, version in zip(exported, names):
            self._add_llvm_function(func, version)
            fc = self._file(func["filenames"][0])
            for rec in func.get("mcdc_records", []):
                # The record's layout changed between LLVM versions; the
                # per-condition "covered" flags are its first list.
                line, col = rec[0], rec[1]
                flags = next((x for x in rec[4:] if isinstance(x, list)), [])
                old = fc.conditions.get((line, version, col), (0, len(flags)))
                fc.conditions[(line, version, col)] = (max(old[0], sum(1 for f in flags if f)), old[1])

    def _add_llvm_function(self, func: dict, version: str) -> None:
        """A region is [line, column, end line, end column, count, file, ...,
        kind]; a branch has the count of its false side after `count`."""
        for file_id, name in enumerate(func["filenames"]):
            fc = self._file(name)
            # Outer regions come before the ones inside them.
            code = sorted((r for r in func.get("regions", []) if r[5] == file_id and r[7] == 0), key=lambda r: (r[0], r[1], -r[2], -r[3]))
            for n in sorted({n for r in code for n in range(r[0], r[2] + 1)}):
                around = [r[4] for r in code if r[0] < n <= r[2]]
                fc.add_line(n, version, max(around[-1:] + [r[4] for r in code if r[0] == n]))
            index: dict[int, int] = {}
            for line, column, _, _, yes, no, *rest in func.get("branches", []):
                if rest[0] != file_id:
                    continue
                around = [r[4] for r in code if (r[0], r[1]) <= (line, column) < (r[2], r[3])]
                if yes == no == 0 and around and around[-1] > 0:
                    continue  # ran and took neither side: the condition is a constant
                for count in (yes, no):
                    i = index.get(line, 0)
                    index[line] = i + 1
                    fc.add_branch(line, version, i, count > 0)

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
        for key in sorted(filter(inside, fc.lines)):
            line.total += 1
            if fc.lines[key] > 0:
                line.covered += 1
            elif key[0] not in missing_lines:
                missing_lines.append(key[0])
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


def _demangle(names: list[str]) -> list[str]:
    """Readable names, if c++filt (binutils) is there; llvm-cov has none."""
    tool = shutil.which("c++filt")
    if tool is None or not names:
        return names
    # llvm-cov puts the file before the name of a function that is local to it.
    bare = "\n".join(n.rsplit(":", 1)[-1] for n in names)
    out = subprocess.run([tool], input=bare, capture_output=True, text=True).stdout.splitlines()
    return out if len(out) == len(names) else names
