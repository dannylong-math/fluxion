"""Which version of a template each line of a gcov report belongs to.

gcov reports the lines of a template once per version (`pick<int>`,
`pick<long>`), so that a branch only one of them takes is not hidden by the
others. It gets one case wrong: for a lambda inside a template it records the
lambda's first line as its last. The rest of the lambda then has no version,
and the branches of all versions follow each other in one list. This module
finds the real end of the lambda in the source and splits that list again.
"""

from __future__ import annotations

from collections.abc import Iterator
from dataclasses import dataclass, field
from pathlib import Path

from cppsource import block_end

Start = tuple[int, int]  # line and column


@dataclass
class Row:
    """What one report says about a line in one version."""

    line: int
    version: str  # the function's full name; "" when gcov does not tell
    count: int | None  # None: another row has it
    branches: list[dict] = field(default_factory=list)
    conditions: list[dict] = field(default_factory=list)


def _start(function: dict) -> Start:
    return function.get("start_line", 0), function.get("start_column", 0)


def _label(function: dict) -> str:
    return function.get("demangled_name") or function.get("name", "")


def _ends(path: str, groups: dict[Start, list[dict]]) -> dict[Start, int]:
    """The last line of each function, read from the source for a lambda."""
    ends = {start: max(f.get("end_line", start[0]) for f in group) for start, group in groups.items()}
    lambdas = [s for s, group in groups.items() if ends[s] == s[0] and "{lambda" in _label(group[0])]
    if lambdas and Path(path).is_file():
        text = Path(path).read_text(encoding="utf-8", errors="replace")
        for start in lambdas:
            ends[start] = max(start[0], block_end(text, *start) or 0)
    return ends


def executed(report: dict) -> set[str]:
    """The versions that ran, according to one gcov report."""
    return {_label(f) for file in report.get("files", []) for f in file.get("functions", []) if f.get("execution_count", 0) > 0}


def _split(line: dict, owners: list[dict]) -> Iterator[Row]:
    """Divide a line that gcov reports once for all `owners`."""
    n, count = line["line_number"], line.get("count", 0)
    branches = [b for b in line.get("branches", []) if not b.get("throw", False)]
    conditions = line.get("conditions", [])
    if len(owners) < 2:
        yield Row(n, _label(owners[0]) if owners else "", count, branches, conditions)
        return
    size, rest = divmod(len(branches), len(owners))
    if size > 1 and rest == 0 and len(conditions) % len(owners) == 0:
        step = len(conditions) // len(owners)
        for i, owner in enumerate(owners):
            mine = branches[i * size : (i + 1) * size]
            yield Row(n, _label(owner), sum(b.get("count", 0) for b in mine), mine, conditions[i * step : (i + 1) * step])
        return
    # Either there are no branches, or only some versions have them (`if
    # constexpr`). A version that does not reach the line shows up as a branch
    # not taken before it, so the count needs no version. If none reaches it
    # here, the linker may have picked their copies from another object file.
    if count == 0:
        return
    yield Row(n, "", count)
    if branches or conditions:
        yield Row(n, " or ".join(map(_label, owners)), None, branches, conditions)


def rows(file: dict, ran: set[str]) -> Iterator[Row]:
    """The lines of one file of a gcov JSON report, with their versions.

    Each object file has a copy of the inline functions it uses, and the linker
    keeps one of them. The others never run, so a version without counts here
    is left out when it is in `ran`, the versions that ran in any report."""
    unused = {_label(f) for f in file.get("functions", []) if f.get("execution_count", 0) == 0} & ran
    for row in _rows(file):
        if row.version not in unused:
            yield row


def _rows(file: dict) -> Iterator[Row]:
    groups: dict[Start, list[dict]] = {}
    for f in file.get("functions", []):
        groups.setdefault(_start(f), []).append(f)
    by_name = {f.get("name"): f for f in file.get("functions", [])}
    ends = _ends(file["file"], groups)
    for line in file.get("lines", []):
        n = line["line_number"]
        named = by_name.get(line.get("function_name"))
        if named and len(groups[_start(named)]) > 1:
            yield from _split(line, [named])
            continue
        # Outside the versions of a template gcov names the last function that
        # started, which is wrong after a lambda: take the innermost one.
        inside = [start for start in groups if start[0] <= n <= ends[start]]
        yield from _split(line, groups[max(inside)] if inside else [])
