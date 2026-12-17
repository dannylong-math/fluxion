"""Measure the size of a pull request against the budget in pipeline.toml."""

from __future__ import annotations

import re
import subprocess
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

from cppsource import code_lines

_CPP_SUFFIXES = {".c", ".cc", ".cpp", ".cxx", ".h", ".hh", ".hpp", ".hxx", ".inl", ".ipp", ".tpp"}
_HUNK = re.compile(r"^@@ -(\d+)(?:,(\d+))? \+(\d+)(?:,(\d+))? @@")


@dataclass
class FileChange:
    """The lines a change adds to and removes from one file."""

    path: str
    old_path: str | None
    added: list[int] = field(default_factory=list)  # line numbers in the new file
    removed: list[int] = field(default_factory=list)  # line numbers in the old file
    added_text: list[str] = field(default_factory=list)  # the added lines themselves


@dataclass
class Count:
    """Changed lines of one file, split by what they hold."""

    path: str
    kind: str  # code | test | docs | other
    code: int  # changed lines that hold code
    comment: int  # changed lines that are comments or blank


@dataclass
class Report:
    counts: list[Count]
    code_lines: int
    test_lines: int
    code_files: int
    docs_only: bool
    docs_lines: int
    warnings: list[str]


def _git(repo: str, *args: str) -> str:
    return subprocess.run(["git", "-C", repo, *args], check=True, capture_output=True, text=True).stdout


def _show(repo: str, rev: str | None, path: str) -> str:
    """The file's text at `rev`, or in the working tree when `rev` is None."""
    if rev is None:
        with open(f"{repo}/{path}", encoding="utf-8", errors="replace") as f:
            return f.read()
    result = subprocess.run(["git", "-C", repo, "show", f"{rev}:{path}"], capture_output=True)
    return result.stdout.decode("utf-8", errors="replace") if result.returncode == 0 else ""


def parse_diff(diff: str) -> list[FileChange]:
    """Split `git diff -U0` output into the lines each file adds and removes."""
    changes: list[FileChange] = []
    current: FileChange | None = None
    pending_old: str | None = None
    old = new = 0
    for line in diff.splitlines():
        if line.startswith("diff --git "):
            current = None
        elif line.startswith("--- "):
            old_path = line[4:]
            pending_old = None if old_path == "/dev/null" else old_path.removeprefix("a/")
        elif line.startswith("+++ "):
            new_path = line[4:]
            path = pending_old if new_path == "/dev/null" else new_path.removeprefix("b/")
            current = FileChange(path=path or "", old_path=pending_old)
            changes.append(current)
        elif current is not None and (m := _HUNK.match(line)):
            old, new = int(m.group(1)), int(m.group(3))
        elif current is not None and line.startswith("-"):
            current.removed.append(old)
            old += 1
        elif current is not None and line.startswith("+"):
            current.added.append(new)
            current.added_text.append(line[1:])
            new += 1
    return changes


def _kind(path: str, cfg: dict) -> str:
    if any(path.startswith(p) for p in cfg["code_paths"]):
        return "code"
    if any(path.startswith(p) for p in cfg["test_paths"]):
        return "test"
    if any(path.startswith(p) for p in cfg["docs_paths"]) or PurePosixPath(path).suffix in cfg["docs_suffixes"]:
        return "docs"
    return "other"


def count_change(change: FileChange, kind: str, old_text: str, new_text: str) -> Count:
    """Count the changed lines of one file that hold code."""
    if kind in ("code", "test") and PurePosixPath(change.path).suffix in _CPP_SUFFIXES:
        new_code = code_lines(new_text)
        old_code = code_lines(old_text)
        code = sum(n in new_code for n in change.added) + sum(n in old_code for n in change.removed)
    elif kind == "docs":
        code = 0
    else:
        code = len(change.added) + len(change.removed)
    return Count(change.path, kind, code, len(change.added) + len(change.removed) - code)


def changes(repo: str, base: str, head: str | None) -> tuple[str, list[FileChange]]:
    """The merge base of `base` and `head` and the changes since it.

    `head` None means the working tree, so an agent can check its work
    before it commits. That includes new files git does not track yet, unless
    they are ignored.
    """
    merge_base = _git(repo, "merge-base", base, head or "HEAD").strip()
    diff_args = ["diff", "-U0", "--no-color", "--no-ext-diff", "-M", merge_base]
    if head is not None:
        diff_args.append(head)
    diff = parse_diff(_git(repo, *diff_args))
    if head is None:
        diff += untracked(repo)
    return merge_base, diff


def untracked(repo: str) -> list[FileChange]:
    """The text files git does not know yet, as files that were added."""
    found = []
    for path in _git(repo, "ls-files", "--others", "--exclude-standard", "-z").split("\0"):
        file = Path(repo, path)
        if not file.is_file() or b"\0" in (data := file.read_bytes()):
            continue
        text = data.decode("utf-8", errors="replace").splitlines()
        found.append(FileChange(path, None, added=list(range(1, len(text) + 1)), added_text=text))
    return found


def count_all(repo: str, merge_base: str, head: str | None, diff: list[FileChange], cfg: dict) -> list[Count]:
    counts = []
    for change in diff:
        kind = _kind(change.path, cfg)
        old_text = _show(repo, merge_base, change.old_path) if change.old_path and change.removed else ""
        new_text = _show(repo, head, change.path) if change.added else ""
        counts.append(count_change(change, kind, old_text, new_text))
    return counts


def measure(repo: str, base: str, head: str | None, cfg: dict) -> Report:
    """Measure the change from the merge base of `base` to `head`."""
    merge_base, diff = changes(repo, base, head)
    return judge(count_all(repo, merge_base, head, diff, cfg), cfg)


def judge(counts: list[Count], cfg: dict) -> Report:
    """Total the counts and compare them with the budget."""
    code = sum(c.code for c in counts if c.kind == "code")
    test = sum(c.code for c in counts if c.kind == "test")
    code_files = len({c.path for c in counts if c.kind == "code" and c.code > 0})
    docs_only = bool(counts) and all(c.code == 0 for c in counts)
    docs = sum(c.code + c.comment for c in counts)
    warnings = []
    if docs_only:
        if docs > cfg["docs_budget"]:
            warnings.append(f"{docs} changed lines of documentation, over the budget of {cfg['docs_budget']}")
    else:
        if code > cfg["code_budget"]:
            warnings.append(f"{code} changed lines of library code, over the budget of {cfg['code_budget']}")
        if test > cfg["test_budget"]:
            warnings.append(f"{test} changed lines of tests, over the budget of {cfg['test_budget']}")
        if code_files > cfg["max_code_files"]:
            warnings.append(f"{code_files} library code files changed, over the limit of {cfg['max_code_files']}")
    return Report(counts, code, test, code_files, docs_only, docs, warnings)


def markdown(report: Report, cfg: dict) -> str:
    """The report as a Markdown table, for a CI job summary or a terminal."""
    if report.docs_only:
        rows = [("Documentation lines", report.docs_lines, cfg["docs_budget"])]
    else:
        rows = [
            ("Library code lines", report.code_lines, cfg["code_budget"]),
            ("Test lines", report.test_lines, cfg["test_budget"]),
            ("Library code files", report.code_files, cfg["max_code_files"]),
        ]
    out = ["## PR size", "", "| Measure | This PR | Budget |", "| --- | ---: | ---: |"]
    out += [f"| {name} | {value} | {limit} |" for name, value, limit in rows]
    out.append("")
    if report.warnings:
        out.append("Over budget. Split the PR, or say in its description why it cannot be split:")
        out += [f"- {w}" for w in report.warnings]
    else:
        out.append("Within budget." + (" Only documentation changed." if report.docs_only else ""))
    out.append("")
    out.append("Blank lines and comments are not counted. Budgets are set in `.github/pipeline.toml`.")
    return "\n".join(out) + "\n"
