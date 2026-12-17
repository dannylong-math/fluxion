"""Plans the work on an epic: which of its issues can be worked on now, on
top of which branch, and which pull requests need something.

Nothing is stored besides GitHub and git. The issues say what depends on
what ("blocked by"), the pull requests how far each issue is, and a branch
named `<issue>-...` that an issue is being worked on. `plan` decides from
these alone, so running it again after any interruption continues where the
work stopped."""

from __future__ import annotations

import json
import re
import subprocess
import sys
import time
from dataclasses import dataclass, field
from pathlib import Path

import runner

# The states of an issue, in the order it goes through them
WAITING, READY, WORKING, FEEDBACK, REVIEW, CHANGES, DONE = (
    "waiting",
    "ready",
    "in progress",
    "needs your input",
    "in review",
    "changes requested",
    "done",
)
PHASES = {1: "API", 2: "Implementation", 3: "Optimization"}
# Only these people's comments are feedback: in a public repository anyone
# can comment, and an agent acts on what it reads here.
TRUSTED = {"OWNER", "MEMBER", "COLLABORATOR"}
MARK = "<!-- epic -->"
APPROVED = "ready-to-optimize"
_HANDLED = re.compile(r"<!-- epic:handled ([^>]*?) ?-->")
_BEGIN, _END = "<!-- epic:begin -->", "<!-- epic:end -->"


@dataclass
class Issue:
    number: int
    title: str
    workflow: str | None = None
    closed: bool = False
    blocked_by: list[int] = field(default_factory=list)  # issues that are not closed yet
    reopened: bool = False
    trusted: bool = True  # opened by someone who may change the repository


@dataclass
class Pull:
    number: int
    issue: int
    head: str
    base: str
    merged: bool = False
    labels: list[str] = field(default_factory=list)
    feedback: list[str] = field(default_factory=list)  # ids of reviews and comments not answered yet
    behind: bool = False  # does not contain the tip of its base
    url: str = ""
    retarget: bool = False  # on GitHub it still merges into a branch that is merged itself
    failed: list[str] = field(default_factory=list)  # CI jobs that failed
    landed: bool = True  # a merged PR: its changes are in the epic's branch


@dataclass
class State:
    """Everything `plan` looks at."""

    number: int
    title: str
    issues: list[Issue]
    pulls: list[Pull] = field(default_factory=list)
    working: dict[int, str] = field(default_factory=dict)  # issue without a PR -> base of its branch
    checkpoint: str = ""  # full CI on the tip of the epic's branch: "" (not run), running, passed or failed
    release: Pull | None = None  # the PR from the epic's branch into the default branch
    rejected: dict[int, Pull] = field(default_factory=dict)  # issue -> its PR that was closed without merging
    branches: dict[int, str] = field(default_factory=dict)  # issue -> the local branch of `working`
    approved: bool = False  # the user agreed to start optimizing (the label APPROVED on the epic)

    @property
    def branch(self) -> str:
        return f"dev-epic-{self.number}"


def phase_of(issue: Issue, cfg: dict) -> int:
    if issue.workflow in cfg["api_workflows"]:
        return 1
    return 3 if issue.workflow in cfg["last_workflows"] else 2


def _short(ref: str) -> str:
    return ref.removeprefix("origin/")


def _unfinished_below(pull: Pull, by_head: dict[str, Pull]) -> list[Pull]:
    """The PRs under `pull` in its stack, the nearest first."""
    found: list[Pull] = []
    while (pull := by_head.get(pull.base)) and pull not in found:  # type: ignore[assignment]
        found.append(pull)
    return found


def plan(state: State, cfg: dict) -> dict:
    """What to do next. See the `epic` skill for what each action means."""
    issues = {i.number: i for i in state.issues}
    merged = {p.issue: p for p in state.pulls if p.merged}
    open_pulls = {p.issue: p for p in state.pulls if not p.merged}

    # Issues that only the user can move on, with the reason
    asks: dict[int, str] = {}
    for n, issue in issues.items():
        if issue.closed or n in open_pulls:
            continue
        if not issue.trusted:
            asks[n] = "was opened by someone without access to the repository: copy it into an issue of your own"
        elif n in merged and not merged[n].landed:
            asks[n] = f"#{merged[n].number} was merged into {merged[n].base}, not into {state.branch}"
        elif n in merged and issue.reopened:
            asks[n] = "was reopened after its merge: close it and open a new issue for what is left"
        elif n in state.rejected and n not in merged:
            asks[n] = f"#{state.rejected[n].number} was closed without merging: say there what should change"

    done = {n for n, i in issues.items() if i.closed or (n in merged and n not in open_pulls and n not in asks)}
    open_pulls = {n: p for n, p in open_pulls.items() if n not in done}
    stuck = {n for n, p in open_pulls.items() if "needs-feedback" in p.labels}
    left = [i for n, i in issues.items() if n not in done]
    # A branch whose issue waits for another one is not being worked on
    working = {
        n: _short(base)
        for n, base in state.working.items()
        if n in issues and n not in done and n not in open_pulls and n not in asks and all(b in done or b in open_pulls for b in issues[n].blocked_by)
    }
    phase = min((phase_of(i, cfg) for i in left), default=0)

    # The PRs that others can be stacked on. One that failed its gates is
    # left out, so that work which does not depend on it goes on without it.
    by_head = {p.head: p for n, p in open_pulls.items() if n not in stuck}
    below = {n: _unfinished_below(p, by_head) for n, p in open_pulls.items()}
    has_child = {p.base for p in by_head.values()} | set(working.values())

    def blockers(issue: Issue) -> list[int]:
        return [b for b in issue.blocked_by if b not in done]

    def unlocks(number: int) -> int:
        """How many unfinished issues wait for this one, directly or not."""
        seen: set[int] = set()
        todo = [number]
        while todo:
            current = todo.pop()
            for i in left:
                if current in i.blocked_by and i.number not in seen:
                    seen.add(i.number)
                    todo.append(i.number)
        return len(seen)

    def waits_for(issue: Issue, other: int) -> bool:
        """Whether `issue` is blocked by `other`, directly or not."""
        seen, todo = set(), [issue.number]
        while todo:
            for b in issues[todo.pop()].blocked_by:
                if b == other:
                    return True
                if b in issues and b not in seen:
                    seen.add(b)
                    todo.append(b)
        return False

    def place(issue: Issue) -> tuple[str | None, int, str]:
        """The branch to build the issue on, its depth there, and, when it
        cannot start, what it waits for."""
        needed = blockers(issue)
        for b in needed:
            if b not in issues:
                return None, 0, f"waits for #{abs(b)}, outside this epic"
            if b in stuck or b in asks:
                return None, 0, f"waits for #{b}, which needs your input"
            if b not in open_pulls:
                return None, 0, f"waits for #{b}"
        if not needed:
            return state.branch, 1, ""
        # A stack is a line, so the issue goes on the top of the one that
        # holds everything it needs.
        tops = [n for n, p in open_pulls.items() if n not in stuck and not any(q.base == p.head for q in by_head.values())]
        for top in tops:
            members = [open_pulls[top], *below[top]]
            if not {open_pulls[b].number for b in needed} <= {p.number for p in members}:
                continue
            # A follow-up of feedback goes under the PRs it changes, not on top
            if later := [p for p in members if waits_for(issues[p.issue], issue.number)]:
                return None, 0, f"waits for the merge of what #{later[-1].number} is stacked on"
            if pending := [p for p in members if p.feedback]:
                return None, 0, f"waits for your feedback on #{pending[0].number} to be applied"
            if open_pulls[top].head in has_child:
                return None, 0, "waits for the issue being added to the same stack"
            if phase != 1 and len(members) >= cfg["max_depth"]:
                return None, 0, f"waits for your review: its stack is {len(members)} deep"
            return open_pulls[top].head, len(members) + 1, ""
        return None, 0, "waits for a merge: it needs " + " and ".join(f"#{open_pulls[b].number}" for b in needed) + ", in different stacks"

    status: dict[int, tuple[str, str]] = {}
    ready: list[Issue] = []
    for n, issue in issues.items():
        if n in done:
            status[n] = (DONE, "")
        elif n in asks:
            status[n] = (FEEDBACK, asks[n])
        elif n in stuck:
            status[n] = (FEEDBACK, f"#{open_pulls[n].number}")
        elif n in open_pulls:
            p = open_pulls[n]
            status[n] = (CHANGES if p.feedback else REVIEW, f"#{p.number}")
        elif n in working:
            status[n] = (WORKING, "")
        elif issue.workflow is None:
            status[n] = (WAITING, "has no workflow label")
        elif phase_of(issue, cfg) != phase:
            status[n] = (WAITING, f"waits for the {PHASES[phase]} phase to be merged")
        else:
            status[n] = (READY, "")
            ready.append(issue)

    # A PR that failed its gates goes on once the user has answered. Others may
    # have been stacked where it was, so it gets a new place, before new work.
    answered = []
    for n in sorted(stuck):
        p = open_pulls[n]
        if not p.feedback:
            continue
        base, _, why = place(issues[n])
        if base is None:
            status[n] = (FEEDBACK, f"#{p.number}, {why}")
            continue
        answered.append({"pr": p.number, "issue": n, "branch": p.head, "base": base, "kind": "stuck", "items": p.feedback})
        if base != state.branch:
            has_child.add(base)

    # Optimization starts once everything before it is merged and full CI
    # passed on the result. After that its own merges need no new checkpoint.
    started = any(phase_of(i, cfg) == 3 and (n in merged or n in working or n in open_pulls) for n, i in issues.items())
    checkpoint = ""
    if phase == 3 and not started:
        checkpoint = "approve" if state.checkpoint == "passed" else state.checkpoint or "start"
    if checkpoint == "approve" and state.approved:
        checkpoint = ""

    start = []
    slots = cfg["max_agents"] - len(working)
    room = cfg["max_open"] - len(open_pulls) - len(working) if phase != 1 else len(issues)
    for issue in sorted(ready, key=lambda i: (-unlocks(i.number), i.number)):
        base, depth, why = place(issue)
        if base and checkpoint:
            why = "waits for your go-ahead to optimize" if checkpoint == "approve" else "waits for full CI on the epic's branch"
        elif base and room <= 0:
            why = f"waits for your review: {len(open_pulls)} pull requests are open"
        elif base and slots <= 0:
            why = "waits for a free agent"
        if why or base is None:
            status[issue.number] = (WAITING, why)
            continue
        start.append({"issue": issue.number, "title": issue.title, "workflow": issue.workflow, "base": base, "depth": depth})
        if base != state.branch:
            has_child.add(base)
        slots, room = slots - 1, room - 1

    def grows(pull: Pull) -> bool:
        """Whether an issue that is not finished will go on top of this PR."""
        if pull.head in has_child:
            return True
        if phase != 1 and len(below[pull.issue]) + 1 >= cfg["max_depth"]:
            return False
        members = {pull.issue, *(p.issue for p in below[pull.issue])}
        return any(i.number not in open_pulls and phase_of(i, cfg) == phase and members & set(i.blocked_by) for i in left)

    in_order = sorted((p for n, p in open_pulls.items() if n not in stuck), key=lambda p: (len(below[p.issue]), p.number))

    def reviewable(pull: Pull) -> bool:
        """The bottom of a stack, with nothing left to do on it, and no
        follow-up of earlier feedback that has to be merged first."""
        return pull.base == state.branch and not (below[pull.issue] or pull.feedback or pull.behind or pull.failed or blockers(issues[pull.issue]))

    feedback = []
    for p in (*merged.values(), *state.rejected.values(), *in_order, state.release):
        if p and p.feedback:
            kind = "merged" if p.merged else "closed" if p.issue in state.rejected and p.issue not in open_pulls else "open"
            feedback.append({"pr": p.number, "issue": p.issue, "branch": p.head, "base": p.base, "kind": kind, "items": p.feedback})
    feedback += answered

    errors = []
    for issue in left:
        if waits_for(issue, issue.number):
            errors.append(f"#{issue.number} is blocked by itself, through the issues it waits for")
        for b in issue.blocked_by:
            if b in issues and b not in done and phase_of(issues[b], cfg) > phase_of(issue, cfg):
                errors.append(f"#{issue.number} ({PHASES[phase_of(issue, cfg)]}) is blocked by #{b}, which is only done in the {PHASES[phase_of(issues[b], cfg)]} phase")

    result = {
        "epic": state.number,
        "title": state.title,
        "branch": state.branch,
        "phase": phase,
        "issues": [{"number": n, "title": i.title, "phase": phase_of(i, cfg), "state": status[n][0], "note": status[n][1]} for n, i in issues.items()],
        "errors": errors,
        "close": sorted(n for n in done if not issues[n].closed and not merged[n].feedback),
        "feedback": feedback,
        "ci_failed": [{"pr": p.number, "branch": p.head, "checks": p.failed} for p in (*in_order, state.release) if p and p.failed],
        "retarget": [{"pr": p.number, "base": p.base} for p in open_pulls.values() if p.retarget],
        "restack": [{"pr": p.number, "branch": p.head, "base": p.base} for p in in_order if p.behind],
        "start": start,
        "continue": [{"issue": n, "base": base} for n, base in sorted(working.items())],
        "full_ci": [p.number for p in in_order if "full-ci" not in p.labels and not grows(p)],
        "checkpoint": checkpoint,
        "release": not left and bool(issues) and state.release is None and not feedback,
        "review": [p.number for p in in_order if reviewable(p)],
        "stuck": sorted([open_pulls[n].number for n in stuck]),
        "ask": [{"issue": n, "why": why} for n, why in asks.items()],
        "bases": {**{p.head: p.base for p in open_pulls.values()}, **{state.branches[n]: base for n, base in working.items() if n in state.branches}},
    }
    moving = has_work(result) or working or stuck or asks or checkpoint or result["review"] or errors
    if left and not moving:
        errors.append("nothing can go on, and nothing waits for a review: check the notes of the issues")
    return result


def has_work(result: dict) -> bool:
    """Whether there is something to start on. Issues in progress do not
    count: their agents report by themselves."""
    return result["checkpoint"] in ("start", "failed") or any(
        result[key] for key in ("close", "feedback", "ci_failed", "retarget", "restack", "start", "full_ci", "release")
    )


def checklist(result: dict) -> str:
    """The epic's progress as Markdown, for its description."""
    done = sum(i["state"] == DONE for i in result["issues"])
    lines = [_BEGIN, f"{done} of {len(result['issues'])} done."]
    if result["review"]:
        lines[-1] += " **Review next:** " + ", ".join(f"#{n}" for n in result["review"]) + "."
    if inputs := [*result["stuck"], *(a["issue"] for a in result["ask"])]:
        lines[-1] += " **Needs your input:** " + ", ".join(f"#{n}" for n in inputs) + "."
    if result["checkpoint"] == "approve":
        lines[-1] += " **Waits for your go-ahead to optimize.**"
    lines += ["", *(f"**Problem:** {e}." for e in result["errors"])] if result["errors"] else []
    for phase, name in PHASES.items():
        items = [i for i in result["issues"] if i["phase"] == phase]
        if not items:
            continue
        lines += ["", f"### {name}", ""]
        for i in items:
            if i["state"] == DONE:
                lines.append(f"- [x] #{i['number']} {i['title']}")
            else:
                state = i["note"] if i["state"] == WAITING else f"{i['state']} {i['note']}".strip()
                lines.append(f"- [ ] #{i['number']} {i['title']} ({state})")
    return "\n".join([*lines, _END])


def with_checklist(body: str, text: str) -> str:
    """The epic's description with its checklist replaced. The first time it
    takes the place of the `## Tasks` section, the last one in the text: the
    plan quoted above it may have a section of that name too."""
    if _BEGIN in body and _END in body:
        return body[: body.index(_BEGIN)] + text + body[body.index(_END) + len(_END) :]
    headings = list(re.finditer(r"^## Tasks[ \t]*$", body, re.M))
    if not headings:
        return body.rstrip() + "\n\n## Tasks\n\n" + text + "\n"
    start = headings[-1].end()
    following = re.search(r"^## ", body[start:], re.M)
    rest = body[start + following.start() :] if following else ""
    return body[:start] + "\n\n" + text + "\n" + ("\n" + rest if rest else "")


def with_decision(body: str, decision: str) -> str:
    """The epic's description with a line added to `## Decisions`, the
    feedback that applies to all of its issues."""
    heading = re.search(r"^## Decisions[ \t]*$", body, re.M)
    if not heading:
        return body.rstrip() + f"\n\n## Decisions\n\n- {decision}\n"
    following = re.search(r"^## ", body[heading.end() :], re.M)
    end = heading.end() + following.start() if following else len(body)
    return body[:end].rstrip() + f"\n- {decision}\n" + ("\n" + body[end:] if following else "")


# --- GitHub and git ---------------------------------------------------------

_QUERY = """query($owner:String!,$repo:String!,$number:Int!){repository(owner:$owner,name:$repo){issue(number:$number){
title body labels(first:50){nodes{name}} subIssues(first:100){nodes{number title state stateReason authorAssociation repository{nameWithOwner}
labels(first:50){nodes{name}} blockedBy(first:50){nodes{number state repository{nameWithOwner}}}}}}}}"""


class GitHub:
    """The few things this needs from `gh` and `git`, in one place so that
    the tests can replace it."""

    def __init__(self, root: Path):
        self.root = root
        view = json.loads(self.gh("repo", "view", "--json", "nameWithOwner,defaultBranchRef"))
        self.repo, self.default = view["nameWithOwner"], view["defaultBranchRef"]["name"]

    def _run(self, *argv: str, stdin: str | None = None) -> str:
        result = subprocess.run(argv, cwd=self.root, input=stdin, capture_output=True, text=True)
        if result.returncode != 0:
            raise RuntimeError(f"{' '.join(argv[:3])}: {result.stderr.strip()}")
        return result.stdout

    def gh(self, *args: str, stdin: str | None = None) -> str:
        return self._run("gh", *args, stdin=stdin)

    def git(self, *args: str) -> str:
        return self._run("git", *args).strip()

    def is_ancestor(self, older: str, newer: str) -> bool:
        return subprocess.run(["git", "merge-base", "--is-ancestor", older, newer], cwd=self.root, capture_output=True).returncode == 0

    def epic(self, number: int) -> dict:
        owner, repo = self.repo.split("/")
        out = self.gh("api", "graphql", "-f", f"query={_QUERY}", "-f", f"owner={owner}", "-f", f"repo={repo}", "-F", f"number={number}")
        issue = json.loads(out)["data"]["repository"]["issue"]
        if not issue["subIssues"]["nodes"]:
            raise RuntimeError(f"#{number} has no sub-issues, so it is not an epic")
        return issue

    def pulls(self) -> list[dict]:
        fields = "number,headRefName,baseRefName,state,isCrossRepository,labels,url,mergeCommit"
        return json.loads(self.gh("pr", "list", "--state", "all", "--limit", "1000", "--json", fields))

    def talk(self, number: int) -> dict:
        return json.loads(self.gh("pr", "view", str(number), "--json", "reviews,comments,statusCheckRollup"))

    def threads(self, number: int) -> tuple[list[dict], list[dict]]:
        """The reviews of a PR and the comments on its lines."""
        path = f"repos/{self.repo}/pulls/{number}"
        pages = [json.loads(self.gh("api", f"{path}/{what}", "--paginate", "--slurp")) for what in ("reviews", "comments")]
        return tuple([item for page in p for item in page] for p in pages)  # type: ignore[return-value]


def unanswered(talk: dict) -> list[str]:
    """The reviews and comments of people who may change the repository that
    no reply has marked as handled. Agents use the user's account, so what
    they write is recognised by its mark and not by its author."""
    handled: set[str] = set()
    items = []
    for item in [*talk["reviews"], *talk["comments"]]:
        if item["authorAssociation"] not in TRUSTED or item.get("state") in ("PENDING", "DISMISSED"):
            continue
        body = item.get("body") or ""
        if MARK in body:
            for ids in _HANDLED.findall(body):
                handled.update(ids.split())
        elif item.get("state") != "APPROVED" or body.strip():
            items.append(item["id"])
    return [i for i in items if i not in handled]


def feedback_text(hub: GitHub, number: int) -> list[dict]:
    """What the user wants on a PR: the unanswered reviews and comments, each
    with its comments on lines. Nobody else's words are in it, not even their
    replies in the same thread."""
    talk = hub.talk(number)
    wanted = unanswered(talk)
    reviews, comments = hub.threads(number)
    ids = {r["id"]: r["node_id"] for r in reviews}
    result = [{"id": i["id"], "text": i["body"], "lines": []} for i in (*talk["reviews"], *talk["comments"]) if i["id"] in wanted]
    by_id = {r["id"]: r for r in result}
    for c in comments:
        item = by_id.get(ids.get(c["pull_request_review_id"], ""))
        if item and c["author_association"] in TRUSTED:
            item["lines"].append({"path": c["path"], "line": c.get("line") or c.get("original_line"), "code": c["diff_hunk"], "text": c["body"]})
    return result


def failed_checks(rollup: list[dict]) -> list[str]:
    """The CI jobs whose latest run failed. Cancelled ones were replaced."""
    latest: dict[str, dict] = {}
    for check in sorted(rollup, key=lambda c: c.get("startedAt") or ""):
        latest[check.get("name") or check.get("context") or "?"] = check
    return sorted(n for n, c in latest.items() if (c.get("conclusion") or c.get("state")) in ("FAILURE", "TIMED_OUT", "STARTUP_FAILURE", "ERROR"))


def checkpoint_state(runs: list[dict]) -> str:
    """Of the CI runs on one commit, the newest first."""
    if any(r["conclusion"] == "success" for r in runs):
        return "passed"
    if not runs:
        return ""
    return "failed" if runs[0]["status"] == "completed" else "running"


def read(hub: GitHub, number: int) -> tuple[State, str]:
    """The state of an epic, and its description."""
    raw = hub.epic(number)
    issues = []
    for node in raw["subIssues"]["nodes"]:
        if node["repository"]["nameWithOwner"] != hub.repo:
            continue  # worked on in its own repository
        names = [label["name"] for label in node["labels"]["nodes"]]
        workflow = next((n.removeprefix("workflow:") for n in names if n.startswith("workflow:")), None)
        # A blocker in another repository gets a negative number: it has no
        # PR here, so it is done only once it is closed.
        blocked = [
            b["number"] if b["repository"]["nameWithOwner"] == hub.repo else -b["number"] for b in node["blockedBy"]["nodes"] if b["state"] == "OPEN"
        ]
        reopened, trusted = node["stateReason"] == "REOPENED", node["authorAssociation"] in TRUSTED
        issues.append(Issue(node["number"], node["title"], workflow, node["state"] == "CLOSED", blocked, reopened, trusted))
    numbers = {i.number for i in issues}
    still_open = {i.number for i in issues if not i.closed}
    state = State(number, raw["title"], issues, approved=APPROVED in (label["name"] for label in raw["labels"]["nodes"]))

    hub.git("fetch", "--quiet", "--prune", "origin")
    exists = bool(hub.git("ls-remote", "--heads", "origin", state.branch))
    branches = set(hub.git("for-each-ref", "--format=%(refname:lstrip=3)", "refs/remotes/origin").splitlines())
    for p in sorted(hub.pulls(), key=lambda p: p["number"]):
        pull = Pull(p["number"], 0, p["headRefName"], p["baseRefName"], p["state"] == "MERGED", [x["name"] for x in p["labels"]], url=p["url"])
        match = re.match(r"(\d+)-", pull.head)
        if p["isCrossRepository"]:
            continue
        if pull.head == state.branch and p["state"] != "CLOSED":
            state.release = pull
        elif match and int(match[1]) in numbers:
            pull.issue = int(match[1])
            if p["state"] == "CLOSED":
                # Deleting the branch is how an agent starts over
                if pull.issue in still_open and pull.head in branches:
                    state.rejected[pull.issue] = pull
            else:
                state.rejected.pop(pull.issue, None)
                state.pulls.append(pull)
                if pull.merged and exists and p["mergeCommit"] and pull.base not in (state.branch, hub.default):
                    pull.landed = hub.is_ancestor(p["mergeCommit"]["oid"], f"origin/{state.branch}")

    # When a PR is merged, what was on top of it goes on its base
    in_use = {p.head for p in state.pulls if not p.merged}
    merged_into = {p.head: p.base for p in state.pulls if p.merged and p.landed and p.head not in in_use}

    def resolve(base: str) -> str:
        seen = set()
        while base in merged_into and base not in seen:
            seen.add(base)
            base = merged_into[base]
        return base

    for pull in (*state.pulls, *state.rejected.values(), state.release):
        if pull is None or (pull.merged and pull.issue not in still_open):
            continue  # an issue stays open until the last words on its PR are answered
        talk = hub.talk(pull.number)
        pull.feedback = unanswered(talk)
        if not pull.merged and pull.issue not in state.rejected:
            pull.failed = failed_checks(talk["statusCheckRollup"])
            if pull is not state.release:
                base = resolve(pull.base)
                pull.retarget, pull.base = base != pull.base, base
                pull.behind = not hub.is_ancestor(f"origin/{pull.base}", f"origin/{pull.head}")

    for branch in hub.git("for-each-ref", "--format=%(refname:short)", "refs/heads").splitlines():
        match = re.match(r"(\d+)-", branch)
        if match and int(match[1]) in numbers:
            state.working[int(match[1])] = resolve(_short(runner.recorded_base(hub.root, branch) or state.branch))
            state.branches[int(match[1])] = branch

    if exists:
        sha = hub.git("rev-parse", f"origin/{state.branch}")
        runs = hub.gh("run", "list", "--workflow", "ci.yml", "--commit", sha, "--event", "workflow_dispatch", "--json", "conclusion,status")
        state.checkpoint = checkpoint_state(json.loads(runs))
    return state, raw["body"]


def update(hub: GitHub, cfg: dict, number: int) -> dict:
    """Bring GitHub and git in line with the plan: close the issues whose PR
    is merged (GitHub only does that for merges into the default branch),
    record the base of each PR's local branch, and rewrite the checklist."""
    state, body = read(hub, number)
    result = plan(state, cfg)
    for move in result["retarget"]:
        try:
            hub.gh("pr", "edit", str(move["pr"]), "--base", move["base"])
        except RuntimeError as error:  # GitHub moves the PRs of a stack itself, a little later
            print(error, file=sys.stderr)
    for n in result["close"]:
        hub.gh("issue", "close", str(n), "--reason", "completed")
    local = set(hub.git("for-each-ref", "--format=%(refname:short)", "refs/heads").splitlines())
    for head, base in result["bases"].items():
        if head in local:
            runner.set_branch_base(hub.root, head, f"origin/{base}")
    new = with_checklist(body, checklist(result))
    if new != body:
        hub.gh("issue", "edit", str(number), "--body-file", "-", stdin=new)
    result["close"] = result["retarget"] = []
    return result


def decide(hub: GitHub, number: int, text: str) -> None:
    """Record feedback that applies to every issue of the epic."""
    body = hub.epic(number)["body"]
    hub.gh("issue", "edit", str(number), "--body-file", "-", stdin=with_decision(body, " ".join(text.split())))


def reply(hub: GitHub, pr: int, text: str, handled: list[str]) -> None:
    """Comment on a PR as the agent. `handled` lists the feedback it answers."""
    marks = MARK + (f"\n<!-- epic:handled {' '.join(handled)} -->" if handled else "")
    hub.gh("pr", "comment", str(pr), "--body-file", "-", stdin=f"{text.rstrip()}\n\n{marks}\n")


_EVENTS = ",".join(f"com.github.pull_request.{e}.v1" for e in ("review.submitted", "state.changed", "check_suite.status.changed"))


def wait(hub: GitHub, cfg: dict, number: int, timeout: float, every: float = 600, popen=subprocess.Popen, sleep=time.sleep, clock=time.monotonic) -> bool:
    """Wait until an agent has something to do; False if the time runs out.

    GitHub's event stream makes this quick. It does not replay what happened
    before it was attached and has no event for a plain comment, so the plan
    is also computed at the start and every `every` seconds."""
    deadline = clock() + timeout
    while True:
        state, _ = read(hub, number)
        if has_work(plan(state, cfg)):
            return True
        urls = [p.url for p in (*state.pulls, state.release) if p and not p.merged]
        listeners = [
            popen(["gh", "event", "listen", "--resource", url, "--event", _EVENTS], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) for url in urls
        ]
        try:
            check_again = min(clock() + every, deadline)
            while clock() < check_again and not any(x.poll() == 0 for x in listeners):
                sleep(2)
        finally:
            for x in listeners:
                x.terminate()
                x.wait()
        if clock() >= deadline:
            return False
