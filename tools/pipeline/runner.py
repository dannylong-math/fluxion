"""Runs the pieces together: the function index, the gates of a workflow,
the task an agent is working on, and the Stop hook that keeps an agent at
work until its gates pass."""

from __future__ import annotations

import json
import re
import subprocess
import tomllib
from pathlib import Path

import covdata
import functions
import gates
import index
import prsize

CONFIG = Path(".github/pipeline.toml")
TASK_FILE = "pipeline-task.json"
DEFAULT_BASE = "origin/main"


def _git(root: Path, *args: str) -> subprocess.CompletedProcess:
    return subprocess.run(["git", "-C", str(root), *args], capture_output=True, text=True)


def recorded_base(root: Path, branch: str) -> str | None:
    """The base recorded for a branch with `set_branch_base`."""
    return _git(root, "config", "--get", f"branch.{branch}.pipeline-base").stdout.strip() or None


def branch_base(root: Path) -> str:
    """What the current branch is compared with: the base recorded for it, or
    `origin/main`. A branch in a stack records the branch below it, so that
    its gates judge only its own changes.

    The branch below can be rebased or deleted while this one is worked on.
    The commit this branch started from then still tells what is its own."""
    branch = _git(root, "branch", "--show-current").stdout.strip()
    base = (recorded_base(root, branch) if branch else None) or DEFAULT_BASE
    start = _git(root, "config", "--get", f"branch.{branch}.pipeline-start").stdout.strip() if branch else ""
    if not start or _git(root, "merge-base", "--is-ancestor", start, "HEAD").returncode != 0:
        return base
    common = _git(root, "merge-base", base, "HEAD").stdout.strip()
    return base if common and _git(root, "merge-base", "--is-ancestor", start, common).returncode == 0 else start


def set_branch_base(root: Path, branch: str, base: str) -> None:
    """Record `base` for `branch`. It is kept in the repository's git config,
    which all worktrees share and which forgets it with the branch."""
    subprocess.run(["git", "-C", str(root), "config", f"branch.{branch}.pipeline-base", base], check=True)


def start_branch(root: Path, branch: str, base: str) -> None:
    """Switch to `branch` and record its base. A branch that only exists on
    GitHub is fetched from there; one that does not exist is created from
    `base`."""

    def exists(ref: str) -> bool:
        return _git(root, "rev-parse", "--verify", "--quiet", ref).returncode == 0

    if exists(f"refs/heads/{branch}"):
        result = _git(root, "switch", branch)
    else:
        _git(root, "fetch", "--quiet", "--prune", "origin")
        remote = f"origin/{branch}"
        result = _git(root, "switch", "--no-track", "-c", branch, remote if exists(f"refs/remotes/{remote}") else base)
    if result.returncode != 0:
        raise ValueError(result.stderr.strip())
    start = _git(root, "merge-base", base, "HEAD")
    if start.returncode != 0:
        raise ValueError(f"{branch} has nothing in common with {base}: {start.stderr.strip()}")
    set_branch_base(root, branch, base)
    _git(root, "config", f"branch.{branch}.pipeline-start", start.stdout.strip())


def load_config(root: Path) -> dict:
    with open(root / CONFIG, "rb") as f:
        return tomllib.load(f)


def write_index(root: Path, cfg: dict, coverage_dir: Path | None, out_dir: Path, doxygen: str = "doxygen") -> tuple[dict, str]:
    """Write functions.json and functions.md; return the data and the table."""
    rules = cfg["index"]
    funcs, types = functions.collect(root, rules["inputs"], rules["public_paths"], doxygen, rules.get("require_examples", False))
    cov = covdata.Coverage.load(coverage_dir) if coverage_dir else None
    entries = index.build(funcs, cov, rules)
    paths = sorted(p.relative_to(root).as_posix() for i in rules["inputs"] for p in (root / i).rglob("*") if p.is_file())
    data = index.to_json(entries, cov is not None, types, index.gaps(cov, paths))
    text = index.markdown(entries)
    out_dir.mkdir(parents=True, exist_ok=True)
    (out_dir / "functions.json").write_text(json.dumps(data, indent=2) + "\n")
    (out_dir / "functions.md").write_text(text)
    return data, text


def run_gates(root: Path, cfg: dict, workflow: str, base: str, head: str | None, index_data: dict, local: bool = False) -> list[gates.Result]:
    """Run a workflow's checks, with `local` also its `local_checks`."""
    merge_base, diff = prsize.changes(str(root), base, head)
    counts = prsize.count_all(str(root), merge_base, head, diff, cfg["pr_size"])
    change = gates.Change(diff, counts, index_data["functions"], index_data.get("measured", False), index_data.get("types", []), index_data.get("gaps", []))
    return gates.run(change, workflow, cfg, local)


def coverage_preset(root: Path) -> str:
    """`coverage-clang` in a Clang-only project, `coverage` otherwise."""
    text = (root / "CMakeLists.txt").read_text()
    return "coverage-clang" if re.search(r"^set\(\w+_CLANG_ONLY ON\)", text, re.M) else "coverage"


def build_and_index(root: Path, cfg: dict, run=subprocess.run) -> tuple[int, str, dict | None]:
    """Run the coverage workflow (build, every test, coverage) and index the
    result. Returns the workflow's exit code, the tail of its output and the
    index, or None when the build or tests failed."""
    preset = coverage_preset(root)
    proc = run(["cmake", "--workflow", "--preset", preset], cwd=root, capture_output=True, text=True)
    output = (proc.stdout + proc.stderr)[-4000:]
    raw = root / "out" / "build" / preset / "coverage" / "raw"
    if not raw.is_dir():
        return proc.returncode, output, None
    data, _ = write_index(root, cfg, raw, root / "out" / "functions")
    return proc.returncode, output, data


def git_dir(root: Path) -> Path:
    """This worktree's own git directory, where the task file lives (so each
    worktree has its own task and nothing is committed)."""
    out = subprocess.run(["git", "-C", str(root), "rev-parse", "--absolute-git-dir"], check=True, capture_output=True, text=True)
    return Path(out.stdout.strip())


def read_task(root: Path) -> dict | None:
    path = git_dir(root) / TASK_FILE
    return json.loads(path.read_text()) if path.exists() else None


def write_task(root: Path, task: dict) -> None:
    (git_dir(root) / TASK_FILE).write_text(json.dumps(task, indent=2) + "\n")


def clear_task(root: Path) -> bool:
    path = git_dir(root) / TASK_FILE
    existed = path.exists()
    path.unlink(missing_ok=True)
    return existed


def check(root: Path, cfg: dict, workflow: str, base: str, run=subprocess.run) -> tuple[str, str]:
    """Build, test, measure coverage and run the gates on the working tree,
    the local ones included.
    Returns the verdict (pass, ask, fail) and a Markdown report."""
    code, output, data = build_and_index(root, cfg, run)
    if code != 0 or data is None:
        return gates.FAIL, f"## Gates: {workflow}\n\nThe build or the tests failed:\n\n```\n{output}\n```\n"
    try:
        results = run_gates(root, cfg, workflow, base, None, data, local=True)
    except subprocess.CalledProcessError as error:  # such as a base that is gone: never pass unchecked
        return gates.FAIL, f"## Gates: {workflow}\n\nThe change could not be compared with `{base}`:\n\n```\n{error.stderr}\n```\n"
    return gates.verdict(results), gates.markdown(results, workflow)


def _agent_state_path(root: Path, hook_input: dict) -> Path:
    """Where a subagent's failed attempts are counted: one file per agent,
    in the worktree's git directory."""
    agent = re.sub(r"[^A-Za-z0-9_-]", "_", str(hook_input.get("agent_id") or "agent"))
    return git_dir(root) / f"pipeline-agent-{agent}.json"


def stop_hook(hook_input: dict, run=subprocess.run, workflow: str | None = None, base: str | None = None) -> tuple[int, str]:
    """The Stop hook. Without a task in this worktree it does nothing. With
    one, it runs the task's gates and, while they fail, keeps the agent at
    work (exit code 2, the report on stderr), up to `max_attempts` times in
    a row so that an agent that cannot pass them stops and asks.

    With `workflow` it is the stop hook of a workflow subagent (its
    SubagentStop): it runs that workflow's gates whether or not a task is
    recorded and counts the attempts per subagent. `base` defaults to the
    one recorded for the branch (see `branch_base`)."""
    cwd = Path(hook_input.get("cwd") or ".")
    top = subprocess.run(["git", "-C", str(cwd), "rev-parse", "--show-toplevel"], capture_output=True, text=True)
    if top.returncode != 0:
        return 0, ""
    root = Path(top.stdout.strip())
    if workflow:
        state_path = _agent_state_path(root, hook_input)
        task = json.loads(state_path.read_text()) if state_path.exists() else {}
        task.update(workflow=workflow, base=base or branch_base(root))

        def save(task: dict) -> None:
            state_path.write_text(json.dumps(task, indent=2) + "\n")

    else:
        task = read_task(root)
        if task is None:
            return 0, ""

        def save(task: dict) -> None:
            write_task(root, task)

    cfg = load_config(root)
    verdict, report = check(root, cfg, task["workflow"], task.get("base") or branch_base(root), run)
    if verdict != gates.FAIL:
        task["attempts"] = 0
        save(task)
        return 0, report
    task["attempts"] = task.get("attempts", 0) + 1
    save(task)
    limit = cfg["gates"].get("max_attempts", 3)
    if task["attempts"] > limit:
        return 0, report + f"\nThe gates failed {limit} times in a row. Stop and ask the user how to go on.\n"
    return 2, report + "\nThe task is not done until these gates pass. Fix what failed, then finish again.\n"
