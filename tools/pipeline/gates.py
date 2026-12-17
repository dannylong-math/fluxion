"""Gates: the checks a change must pass before an agent may finish its task
and before its pull request may merge. Which checks run depends on the
task's workflow (pipeline.toml, [workflows.<name>])."""

from __future__ import annotations

import re
from dataclasses import dataclass, field

import prsize

PASS, ASK, FAIL = "pass", "ask", "fail"
_FN_TAG = re.compile(r'tag\(\s*"fn:([^"]+)"\s*\)')


@dataclass
class Result:
    check: str
    level: str  # pass | ask | fail
    message: str


@dataclass
class Change:
    """Everything the checks look at."""

    diff: list[prsize.FileChange]
    counts: list[prsize.Count]
    functions: list[dict]  # entries of functions.json
    measured: bool  # whether the index has coverage
    types: list[dict] = field(default_factory=list)  # classes, from functions.json
    gaps: list[dict] = field(default_factory=list)  # lines and branches not reached, from functions.json


def _changed_functions(change: Change) -> list[dict]:
    """Functions whose body has an added line."""
    added = {(c.path, n) for c in change.diff for n in c.added}
    return [f for f in change.functions if any((f["body_file"], n) in added for n in range(f["body_start"], f["body_end"] + 1))]


def _coverage_result(check: str, funcs: list[dict], change: Change, gates: dict) -> Result:
    if not funcs:
        return Result(check, PASS, "no functions to check")
    if not change.measured:
        return Result(check, FAIL, "coverage was not measured: run the coverage workflow first")
    fails, asks = [], []
    for f in funcs:
        cov = f["coverage"]
        if cov is None:
            fails.append(f"{f['signature']}: no test runs it")
            continue
        branch = cov["branch"]["percent"]
        missing = ", ".join(map(str, cov["missing_branch_lines"]))
        where = f" (branches not taken on lines {missing} of {f['body_file']})" if missing else ""
        if branch < gates["branch_ask"]:
            fails.append(f"{f['signature']}: branch coverage {branch:g}%{where}")
        elif branch < gates["branch_accept"]:
            asks.append(f"{f['signature']}: branch coverage {branch:g}%{where}")
    if fails:
        return Result(check, FAIL, "; ".join(fails + asks))
    if asks:
        return Result(check, ASK, "a reviewer must accept: " + "; ".join(asks))
    return Result(check, PASS, f"{len(funcs)} function(s) at {gates['branch_accept']}% branch coverage")


def no_suppressions(change: Change, gates: dict) -> Result:
    found = []
    for c, count in zip(change.diff, change.counts):
        if count.kind == "docs" or any(c.path.startswith(p) for p in ("tools/pipeline/", ".github/pipeline.toml")):
            continue
        for n, text in zip(c.added, c.added_text):
            for token in gates["suppressions"]:
                if token in text:
                    found.append(f"{c.path}:{n} adds `{token}`")
    if found:
        return Result("no_suppressions", FAIL, "fix the code instead of switching a check off: " + "; ".join(found))
    return Result("no_suppressions", PASS, "no check switched off")


def no_stubs(change: Change, gates: dict) -> Result:
    """A design-api PR fixes the API with placeholder bodies (stubs). No
    other PR may add one, and the PR that brings an epic to main contains
    every one that is left."""
    found = [
        f"{c.path}:{n}"
        for c, count in zip(change.diff, change.counts)
        if count.kind in ("code", "test")
        for n, text in zip(c.added, c.added_text)
        if any(marker in text for marker in gates["stub_markers"])
    ]
    if found:
        return Result("no_stubs", FAIL, "implement these placeholders: " + ", ".join(found))
    return Result("no_stubs", PASS, "no placeholder left")


def protected_unchanged(change: Change, gates: dict) -> Result:
    touched = sorted({p for c in change.diff for p in (c.path, c.old_path) if p and any(p.startswith(x) for x in gates["protected_paths"])})
    if touched:
        return Result("protected_unchanged", FAIL, "these files set the rules and need a PR of their own: " + ", ".join(touched))
    return Result("protected_unchanged", PASS, "no rule files changed")


def library_comments_only(change: Change, gates: dict) -> Result:
    code = [f"{c.path} ({c.code} lines)" for c in change.counts if c.kind == "code" and c.code > 0]
    if code:
        return Result("library_comments_only", FAIL, "this workflow may not change library code: " + ", ".join(code))
    return Result("library_comments_only", PASS, "library code unchanged")


def tests_added(change: Change, gates: dict) -> Result:
    if any(c.kind == "test" and c.code > 0 for c in change.counts):
        return Result("tests_added", PASS, "tests changed")
    return Result("tests_added", FAIL, "add a test that shows the change (it fails without it)")


def changed_covered(change: Change, gates: dict) -> Result:
    """Every line and branch of the library code a change touches is reached,
    in each version of a template. Stricter than Codecov, which merges the
    versions and looks only at the changed lines, not at their functions."""
    check = "changed_covered"
    lines = {(c.path, n) for c, count in zip(change.diff, change.counts) if count.kind == "code" for n in c.added}
    if not lines:
        return Result(check, PASS, "no library code changed")
    if not change.measured:
        return Result(check, FAIL, "coverage was not measured: run the coverage workflow first")
    funcs = _changed_functions(change)
    lines |= {(f["body_file"], n) for f in funcs for n in range(f["body_start"], f["body_end"] + 1)}
    missing: dict[tuple[str, str], dict[str, list[str]]] = {}
    for gap in change.gaps:
        if (gap["file"], gap["line"]) in lines:
            kinds = missing.setdefault((gap["file"], gap["version"]), {"line": [], "branch": []})
            kinds[gap["kind"]].append(str(gap["line"]))
    fails = [f"{f['signature']}: no test runs it" for f in funcs if f["coverage"] is None]
    for (path, version), kinds in missing.items():
        what = [f"{text} {', '.join(kinds[kind])}" for kind, text in (("line", "never runs lines"), ("branch", "never takes a branch on lines")) if kinds[kind]]
        fails.append(f"{path}{f', `{version}`' if version else ''}: {'; '.join(what)}")
    if fails:
        return Result(check, FAIL, "add tests that reach this code: " + "; ".join(fails))
    return Result(check, PASS, f"every line and branch of {len(funcs)} changed function(s) is reached, in each version of a template")


def targets_covered(change: Change, gates: dict) -> Result:
    names = {m for c in change.diff for text in c.added_text for m in _FN_TAG.findall(text)}
    if not names:
        return Result("targets_covered", FAIL, 'no added test is tagged `fn:<qualified name>`; see test/TESTING.md')
    funcs = [f for f in change.functions if f["name"] in names]
    unknown = sorted(names - {f["name"] for f in funcs})
    result = _coverage_result("targets_covered", funcs, change, gates)
    if unknown:
        note = "tags name no function in the index: " + ", ".join(unknown)
        return Result(result.check, FAIL, note if result.level == PASS else result.message + "; " + note)
    return result


def changed_documented(change: Change, gates: dict) -> Result:
    files = {c.path for c in change.counts if c.kind == "code"}
    missing = [
        f"{f['signature']}: {', '.join(f['docs_missing'])}"
        for f in change.functions
        if f["public"] and f["docs"] != "complete" and (f["file"] in files or f["body_file"] in files)
    ] + [f"{t['name']}: {', '.join(t['docs_missing'])}" for t in change.types if t["public"] and t["docs"] != "complete" and t["file"] in files]
    if missing:
        return Result("changed_documented", FAIL, "document every public function and class in the files you changed: " + "; ".join(missing))
    return Result("changed_documented", PASS, "public functions and classes in changed files are documented")


CHECKS = {
    f.__name__: f
    for f in (no_suppressions, no_stubs, protected_unchanged, library_comments_only, tests_added, changed_covered, targets_covered, changed_documented)
}


def run(change: Change, workflow: str, cfg: dict, local: bool = False) -> list[Result]:
    workflows = cfg["workflows"]
    if workflow not in workflows:
        raise KeyError(f"unknown workflow {workflow!r}; known: {', '.join(sorted(workflows))}")
    names = workflows[workflow]["checks"] + (workflows[workflow].get("local_checks", []) if local else [])
    return [CHECKS[name](change, cfg["gates"]) for name in names]


def verdict(results: list[Result]) -> str:
    levels = {r.level for r in results}
    return FAIL if FAIL in levels else ASK if ASK in levels else PASS


def markdown(results: list[Result], workflow: str) -> str:
    icon = {PASS: "pass", ASK: "needs review", FAIL: "FAIL"}
    lines = [f"## Gates: {workflow}", "", "| Check | Result | Details |", "| --- | --- | --- |"]
    lines += [f"| `{r.check}` | {icon[r.level]} | {r.message.replace('|', chr(92) + '|')} |" for r in results]
    final = verdict(results)
    lines += ["", {PASS: "All gates pass.", ASK: "Gates pass if a reviewer accepts the items marked for review.", FAIL: "Gates fail."}[final]]
    return "\n".join(lines) + "\n"
