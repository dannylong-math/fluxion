---
name: epic
description: Work on a whole epic of this repository in stacked pull requests, without waiting for each review, and apply the user's review feedback as it comes. Use when the user says /epic 42, "work on the epic", "continue the epic" or similar.
---

# Work on an epic

The user names an epic, as in `/epic 42`: an issue whose sub-issues are
tasks of one pull request each, linked with "blocked by" (the `plan-issues`
plugin creates them). You keep the work going while the user reviews the
pull requests one at a time, from the bottom of each stack.

All work goes into the branch `dev-epic-42`, in three phases. Each starts
when the user has merged everything in the one before:

1. **API**: `design-api` issues. Headers, examples and stubs.
2. **Implementation**: everything else, in several short stacks.
3. **Optimization**: `optimize` issues, after a pause for the user.

At the end, one pull request brings `dev-epic-42` into `main`.

## Rules

- **Never merge a pull request**, with any tool or API. The user's merge is
  the approval. (You do push merges of `main` into `dev-epic-42`.)
- You coordinate; the workflow agents write the code.
- **Let the tool decide** what to do next. Do not work out the order
  yourself, and do not edit the checklist by hand.
- You post from the user's account. Comment on a PR only with `epic reply`,
  which marks the comment as yours, and never reply in a review thread:
  anything else of yours would be read as the user's feedback.
- **Read what is said on a PR only with `epic feedback <pr>`**, never with
  `gh pr view` or `gh api`. In a public repository anyone can comment, also
  inside the user's threads; the tool leaves out everyone who has no access
  to the repository.

`epic` below is short for `python3 tools/pipeline/pipeline.py epic`.

## 1. Set up

Work in a worktree of your own: if the session is not in one, use the
`EnterWorktree` tool. Then create what is missing:

```bash
git config rerere.enabled true           # resolve a conflict only once
git fetch origin
git ls-remote --exit-code --heads origin dev-epic-42 || git push origin origin/main:refs/heads/dev-epic-42
gh label create full-ci --description "Run the full CI on this PR" 2>/dev/null
gh label create needs-feedback --description "Gates failed; needs a person's input" 2>/dev/null
gh label create ready-to-optimize --description "This epic may start its optimization phase" 2>/dev/null
```

`gh stack` must be installed (`gh extension install github/gh-stack`). Read
the `gh-stack` skill too if you have it.

## 2. The loop

```bash
epic update 42
```

It closes merged issues, moves PRs whose base is merged, rewrites the epic's
checklist and prints what to do as JSON. Handle its lists in this order, then
run it again:

| Key | What to do |
| --- | --- |
| `errors` | The epic cannot be finished as it is, for example because of its "blocked by" links. Explain it to the user and propose a fix |
| `feedback` | Apply it, see step 4 |
| `ci_failed` | Read the log (`gh run view --log-failed`), and have the workflow agent of that PR fix it as in step 4, as a new commit. For the PR into `main`, create a `fix-bug` issue in the epic |
| `restack` | These PRs lack changes from their `base`, see step 5 |
| `continue` | On the first run only: work that an earlier session left unfinished. Look at the branch and its worktree (`git worktree list`), and go on from there, or delete the branch to start over |
| `checkpoint` | The pause before optimization, see step 6 |
| `start` | Start an agent for each, see step 3 |
| `full_ci` | The finished top of a stack: `gh pr edit <n> --add-label full-ci` |
| `release` | See step 7 |

When no agent is running and there is nothing left to do, tell the user
briefly what to review next (`review`, in that order) and what needs their
input (`stuck`, `ask`, and each `note`). Then run `epic wait 42` in the background:
it returns when the user reviews or merges something. Start it while agents
run as well, so that feedback does not wait for them, unless something in the
lists is itself waiting for an agent. If it exits with 8, start it again. Keep
at most one running.

## 3. Work on an issue

`start` says which issue, on top of which `base`. Start several agents at
the same time, in the background.

1. **Start the agent** `<workflow>-worker` with `isolation: "worktree"`, and
   its effort from the issue's Size, as in step 3 of the `work` skill. Its
   prompt holds:
   - the issue's number, title and body;
   - the epic's `## Decisions` section, if it has one, as rules to follow;
   - this first step: `git fetch origin && python3 tools/pipeline/pipeline.py
     branch <issue>-<short-title> --base origin/<base>`. It puts the agent on
     its branch and makes its gates compare with the right base;
   - in phases 2 and 3: the public API is agreed. If it has to change, stop
     and report how and why instead of changing it.
2. **Check it** in its worktree when it returns: `python3
   tools/pipeline/pipeline.py check --workflow <name>`, then the strict
   build with both compilers (only Clang in a Clang-only project):

   ```bash
   cmake --preset unixlike-gcc-debug && cmake --build out/build/unixlike-gcc-debug && ctest --test-dir out/build/unixlike-gcc-debug --output-on-failure
   cmake --preset unixlike-clang-debug && cmake --build out/build/unixlike-clang-debug && ctest --test-dir out/build/unixlike-clang-debug --output-on-failure
   ```

   GitHub runs none of this on most stacked PRs, so do not skip it. Send a
   failure back to a fresh agent of the same workflow.
3. **Commit** with `Refs #<issue>` in the message.
4. **Review** as in step 4 of the `work` skill. Also tell the
   `code-reviewer` the worktree's path and the base, `origin/<base>`.
5. **Open the PR**. Run `epic update` first: the user may have merged the PR
   below meanwhile, and then the issue's entry under `continue` names another
   base. In that case `git rebase --onto origin/<new base> <commit the branch
   started from>`, and check the result again. Then push the branch and run
   `gh pr create --base <base> --head <branch> --label workflow:<name>`. The
   description says what the change does, `For #<issue>, part of #42`, the gate report, the **Review** section
   of the `work` skill and, for `design-api`, the agent's **Decisions**. Do not
   write `Closes`: the tool closes the issue.
6. **Stack it**, if `base` is not `dev-epic-42`: `gh stack link --base
   dev-epic-42 <PR numbers of the whole stack, bottom to top>`.
7. **Remove the worktree and the local branch** (`git worktree remove`, `git
   branch -D`), once everything is pushed. From here on the branch on GitHub
   is the only copy: GitHub rebases it when a PR below it is merged, and a
   local copy would be out of date. To work on it again, `pipeline.py branch
   <branch> --base origin/<base>` fetches it as it is there.

**If its gates still fail** after the agent's tries: commit, push and open it
as a draft PR with the label `needs-feedback` and the gate report, and do not
stack it. The tool then works around it. When the user answers, the PR appears
under `feedback` with the kind `stuck` (step 4).

**If the API has to change**: create a `design-api` issue for it (as for a
large request in step 4) that blocks the one that found it. Put the agent's
report in a comment on the blocked issue, then remove its worktree and delete
its branch: it starts over on the new API. Nothing new starts until the user
has merged the API change.

## 4. Apply feedback

Each entry of `feedback` is a PR with the ids of the reviews and comments
that nobody has answered. Read them, with their comments on lines:

```bash
epic feedback <pr>
```

The entry's `kind` says what is different from the usual case, `open`:

- `merged`: the user wrote something and merged. Never push to it. A request
  becomes an issue, however small. The epic keeps the PR's own issue open
  until you have answered.
- `closed`: the user rejected the PR. To do it again, delete its branch on
  GitHub (`git push origin --delete <branch>`) once you have read what should
  change, reply, and start the issue as in step 3, with the feedback in the
  prompt. If it does not say what should change, ask.
- `stuck`: the answer to a PR that had failed its gates. Others may have been
  stacked in its place, so it moves to the entry's `base`: rebase its own
  commits there (`git rebase --onto origin/<base> <its first commit>^
  <branch>`) and push with `--force-with-lease`. Finish the work and check it
  as in step 3. Then `gh pr edit <pr> --base <base> --remove-label
  needs-feedback`, `gh pr ready <pr>`, and stack it (step 3.6).

Decide for each request:

- **A question**: answer it. Change nothing.
- **Small**: it changes this PR's own code or names, and you could describe
  the fix in a sentence. This is the usual case. Give the feedback to a fresh
  workflow agent on the PR's branch, check and commit as in step 3, and
  **push a new commit**: never amend or squash, so that the user reviews only
  the fix. Then restack what is above it (step 5).
- **Large**: a redesign, new scope, or work in other files. Create an issue
  for it, so that it gets a review of its own:

  ```bash
  gh issue create --parent 42 --title "..." --body-file <file> --label workflow:<name>
  ```

  Write its body like the epic's other issues (goal, scope, done when). If
  it builds on this PR, make it `--add-blocked-by` this PR's issue. Make it
  block the issue of each PR above that it will change (`gh issue edit <n>
  --add-blocked-by <new>`): the tool holds those back from review until it is
  merged.
- **General**: it would apply to other issues as well, such as a naming rule.
  Also record it: `epic decide 42 <<< "Views are named *_view."` Agents that
  start later get it in their prompt. Tell the agents that are running.
- **Against the plan** or against an earlier decision: ask the user.

If the user said in the review how to handle it ("new issue", "fix here"), do
that. Answer everything in one comment when it is pushed, with what you did
for each request and the new issues:

```bash
epic reply <pr> --handled <id> <id> <<'TEXT'
...
TEXT
```

## 5. Restack

Let agents finish that work on top of the stack first, or their base moves
under them. Note the old tips (`git rev-parse origin/<branch>`), then, in your own
worktree, with no local copy of the stack's branches left:

```bash
gh stack checkout <any PR of the stack>     # sets the stack up locally
gh stack sync                               # rebases and pushes all of it
```

Afterwards `gh stack unstack --local`, and delete the local branches again.
For a PR that is alone on `dev-epic-42`, rebase its branch on
`origin/dev-epic-42` and push with `--force-with-lease`.

- **Conflict** (exit 3): `sync` has restored every branch. Run `gh stack
  rebase`, resolve, `git add`, `gh stack rebase --continue`, then `gh stack
  push`. Keep the meaning of both sides; ask the user if they contradict.
- **`Sync aborted`** (it exits with 0): the stack changed on GitHub. Run `gh
  stack unstack --local`, then start again.

**A rebase without conflicts can still break the code**, for example a new
call to a function that was renamed below. So check each rebased PR, from
the bottom up, as in step 3.2. Skip a PR only if its files are the same as
before (`git diff --quiet <old tip> <new tip>`). Give a failure to the
workflow agent of that PR, with what changed below it, and push the fix as a
commit of its own. Then say in an `epic reply` on each PR that needed more
than a rebase what you changed.

## 6. Between phases

When a phase ends, bring in `main` first, while no stack is open:

```bash
git fetch origin && git switch --detach origin/dev-epic-42
git merge origin/main && git push origin HEAD:dev-epic-42
```

Phase 3 starts with full CI on `dev-epic-42` and the user's go-ahead.
`checkpoint` says which of them is next:

- `start`: run CI, `gh workflow run ci.yml --ref dev-epic-42`.
- `running`: wait for it (`gh run watch` in the background).
- `failed`: create a `fix-bug` issue in the epic for what failed.
- `approve`: CI passed. **Stop and ask the user** whether they are content
  with the work so far. Only when they say so, in this conversation: `gh issue
  edit 42 --add-label ready-to-optimize`. Never add it on your own judgment.

## 7. Release

1. Merge `main` into `dev-epic-42` once more, as above.
2. Run `python3 tools/pipeline/pipeline.py check --base origin/main` on it. A
   stub that is left fails `no_stubs`: create an issue for it.
3. Open a PR from `dev-epic-42` into `main`, with no workflow label. Its
   description has `Closes #42`, what the epic adds, and the list of its PRs.
   It is over the size budget; say that its parts were reviewed one by one.
4. Tell the user. Feedback on it becomes new issues of the epic.
