#!/usr/bin/env python3
"""Command-line entry point of the development pipeline.

    python3 tools/pipeline/pipeline.py pr-size [--base origin/main] [--head HEAD]
    python3 tools/pipeline/pipeline.py index [--coverage DIR] [--out DIR]
    python3 tools/pipeline/pipeline.py gate|check [--workflow NAME]
    python3 tools/pipeline/pipeline.py task start|show|clear

Settings come from .github/pipeline.toml. Needs Python 3.11 or newer and git;
nothing else.
"""

from __future__ import annotations

import argparse
import json
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

import gates  # noqa: E402  (needs the path above)
import prsize  # noqa: E402
import runner  # noqa: E402

def repo_root() -> Path:
    """The repository this copy of the tools belongs to (tools/pipeline/..)."""
    return Path(__file__).resolve().parents[2]


def load_config(root: Path) -> dict:
    return runner.load_config(root)


def _summary(text: str) -> None:
    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as f:
            f.write(text)


def cmd_pr_size(args: argparse.Namespace) -> int:
    root = repo_root()
    cfg = load_config(root)["pr_size"]
    head = None if args.head == "worktree" else args.head
    report = prsize.measure(str(root), args.base, head, cfg)
    text = prsize.markdown(report, cfg)
    print(text, end="")
    _summary(text)
    if os.environ.get("GITHUB_ACTIONS") == "true":
        for warning in report.warnings:
            print(f"::warning title=PR size::{warning}")
    return 1 if args.strict and report.warnings else 0


def cmd_index(args: argparse.Namespace) -> int:
    root = repo_root()
    coverage = Path(args.coverage) if args.coverage else None
    _, text = runner.write_index(root, load_config(root), coverage, Path(args.out), args.doxygen)
    print(text, end="")
    _summary(text)
    return 0


def _workflow(root: Path, given: str | None) -> str:
    task = runner.read_task(root)
    return given or (task["workflow"] if task else "default")


def cmd_gate(args: argparse.Namespace) -> int:
    root = repo_root()
    cfg = load_config(root)
    index_file = Path(args.index)
    if index_file.exists():
        data = json.loads(index_file.read_text())
    else:
        data, _ = runner.write_index(root, cfg, None, index_file.parent)
    head = None if args.head == "worktree" else args.head
    results = runner.run_gates(root, cfg, _workflow(root, args.workflow), args.base, head, data)
    text = gates.markdown(results, _workflow(root, args.workflow))
    print(text, end="")
    _summary(text)
    return 1 if gates.verdict(results) == gates.FAIL else 0


def cmd_check(args: argparse.Namespace) -> int:
    root = repo_root()
    verdict, text = runner.check(root, load_config(root), _workflow(root, args.workflow), args.base)
    print(text, end="")
    return 1 if verdict == gates.FAIL else 0


def cmd_task(args: argparse.Namespace) -> int:
    root = repo_root()
    if args.action == "start":
        if args.workflow not in load_config(root)["workflows"]:
            print(f"unknown workflow {args.workflow!r}", file=sys.stderr)
            return 1
        runner.write_task(root, {"workflow": args.workflow, "issue": args.issue, "base": args.base, "attempts": 0})
        print(f"Task started: workflow {args.workflow}" + (f", issue #{args.issue}" if args.issue else ""))
    elif args.action == "show":
        task = runner.read_task(root)
        print(json.dumps(task, indent=2) if task else "No task in this worktree.")
    else:
        print("Task cleared." if runner.clear_task(root) else "No task in this worktree.")
    return 0


def cmd_hook_stop(args: argparse.Namespace) -> int:
    text = sys.stdin.read()
    code, report = runner.stop_hook(json.loads(text) if text.strip() else {}, workflow=args.workflow, base=args.base)
    print(report, end="", file=sys.stderr if code == 2 else sys.stdout)
    return code


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="pipeline", description=__doc__.splitlines()[0])
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("pr-size", help="compare the size of a change with the PR budget")
    p.add_argument("--base", default="origin/main", help="branch the PR merges into (default: origin/main)")
    p.add_argument("--head", default="HEAD", help="commit to measure, or 'worktree' for uncommitted work too")
    p.add_argument("--strict", action="store_true", help="exit 1 when over budget (default: only report)")
    p.set_defaults(func=cmd_pr_size)

    p = sub.add_parser("index", help="write the function index (functions.json and functions.md)")
    p.add_argument("--coverage", help="raw coverage reports, e.g. out/build/coverage/coverage/raw")
    p.add_argument("--out", default="out/functions", help="where to write the index (default: out/functions)")
    p.add_argument("--doxygen", default="doxygen", help="the doxygen program (default: doxygen)")
    p.set_defaults(func=cmd_index)

    p = sub.add_parser("gate", help="run a workflow's gates on a change, using an existing function index")
    p.add_argument("--workflow", help="workflow whose gates to run (default: this worktree's task, else 'default')")
    p.add_argument("--base", default="origin/main", help="branch the change merges into (default: origin/main)")
    p.add_argument("--head", default="worktree", help="commit to check, or 'worktree' (default)")
    p.add_argument("--index", default="out/functions/functions.json", help="function index to use")
    p.set_defaults(func=cmd_gate)

    p = sub.add_parser("check", help="build, test, measure coverage, index and run the gates on the working tree")
    p.add_argument("--workflow", help="workflow whose gates to run (default: this worktree's task, else 'default')")
    p.add_argument("--base", default="origin/main", help="branch the change merges into (default: origin/main)")
    p.set_defaults(func=cmd_check)

    p = sub.add_parser("task", help="start, show or clear the task of this worktree (used by the Stop hook)")
    p.add_argument("action", choices=["start", "show", "clear"])
    p.add_argument("--workflow", default="default", help="the task's workflow (start)")
    p.add_argument("--issue", type=int, help="the task's GitHub issue number (start)")
    p.add_argument("--base", default="origin/main", help="branch the task's PR merges into (start)")
    p.set_defaults(func=cmd_task)

    p = sub.add_parser("hook-stop", help="Claude Code Stop hook: keep the agent at work until its gates pass")
    p.add_argument("--workflow", help="the stop hook of a workflow subagent: run this workflow's gates, task or not")
    p.add_argument("--base", default="origin/main", help="with --workflow: the branch the change is compared with")
    p.set_defaults(func=cmd_hook_stop)

    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    sys.exit(main())
