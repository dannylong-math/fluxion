"""The function index: every function with its documentation, coverage and
the status those earn it. CI writes it on every run of the coverage job; it
is the only record of a function's state (there are no status tags in the
code)."""

from __future__ import annotations

from dataclasses import asdict, dataclass

from covdata import Coverage, Metric, RangeCoverage
from functions import Function, Type

STATUSES = ("draft", "tested")


@dataclass
class Entry:
    function: Function
    coverage: RangeCoverage | None
    status: str
    reasons: list[str]  # what keeps it from the next status


def status_of(function: Function, cov: RangeCoverage | None, rules: dict, measured: bool = True) -> tuple[str, list[str]]:
    """`tested` when the function is documented (if public) and its tests
    reach the required branch coverage; otherwise `draft`, with the reasons."""
    reasons = []
    if function.public and function.docs != "complete":
        reasons.append("documentation incomplete: " + ", ".join(function.docs_missing))
    if not measured:
        reasons.append("coverage not measured in this run")
    elif cov is None:
        reasons.append("no coverage data: no test compiles it")
    elif cov.branch.percent() < rules["tested_branch"]:
        reasons.append(f"branch coverage {cov.branch.percent():.0f}% < {rules['tested_branch']}%")
    return ("draft" if reasons else "tested"), reasons


def build(functions: list[Function], coverage: Coverage | None, rules: dict) -> list[Entry]:
    entries = []
    for f in functions:
        if f.body_file is None or f.body_start <= 0:
            continue  # a declaration only: its definition is indexed instead
        cov = coverage.range(f.body_file, f.body_start, f.body_end) if coverage else None
        status, reasons = status_of(f, cov, rules, coverage is not None)
        entries.append(Entry(f, cov, status, reasons))
    return entries


def gaps(coverage: Coverage | None, paths: list[str]) -> list[dict]:
    """Every line or branch in `paths` that some version of a function never
    reaches: what the `changed_covered` gate looks at."""
    if coverage is None:
        return []
    found = ((path, coverage.find(path)) for path in paths)
    return [{"file": path, **asdict(gap)} for path, fc in found if fc for gap in fc.gaps()]


def to_json(entries: list[Entry], measured: bool = True, types: list[Type] | None = None, missing: list[dict] | None = None) -> dict:
    def metric(m: Metric | None) -> dict | None:
        return None if m is None else {"covered": m.covered, "total": m.total, "percent": round(m.percent(), 1)}

    out = []
    for e in entries:
        item = asdict(e.function)
        item["status"] = e.status
        item["reasons"] = e.reasons
        c = e.coverage
        item["coverage"] = None
        if c is not None:
            item["coverage"] = {
                "line": metric(c.line),
                "branch": metric(c.branch),
                "mcdc": metric(c.mcdc),
                "path": metric(c.path),
                "missing_lines": c.missing_lines,
                "missing_branch_lines": c.missing_branch_lines,
                "missing_mcdc_lines": c.missing_mcdc_lines,
            }
        out.append(item)
    counts = {s: sum(e.status == s for e in entries) for s in STATUSES}
    return {"version": 1, "measured": measured, "counts": counts, "functions": out, "types": [asdict(t) for t in types or []], "gaps": missing or []}


def markdown(entries: list[Entry]) -> str:
    def pct(m: Metric | None) -> str:
        return "–" if m is None else f"{m.percent():.0f}%"

    counts = ", ".join(f"{sum(e.status == s for e in entries)} {s}" for s in STATUSES)
    lines = [
        "## Functions",
        "",
        f"{len(entries)} functions: {counts}.",
        "",
        "| Function | Status | Docs | Line | Branch | MC/DC | Path | What is missing |",
        "| --- | --- | --- | ---: | ---: | ---: | ---: | --- |",
    ]
    for e in entries:
        c = e.coverage
        cells = [pct(None)] * 4 if c is None else [pct(c.line), pct(c.branch), pct(c.mcdc), pct(c.path)]
        where = f"{e.function.body_file}:{e.function.body_start}"
        name = e.function.signature.replace("|", "\\|")
        lines.append(f"| `{name}` ({where}) | {e.status} | {e.function.docs} | {' | '.join(cells)} | {'; '.join(e.reasons)} |")
    return "\n".join(lines) + "\n"
