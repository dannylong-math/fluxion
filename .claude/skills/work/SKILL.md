---
name: work
description: Work on one or more GitHub issues of this repository from start to pull request, following each issue's workflow label. Use when the user says /work 42, "do #42", "work on issues 42 and 43" or similar.
---

# Work on issues

The user names one or more issues of this repository, as in `/work 42` or
`/work 42 43`. Each issue has a `workflow:<name>` label that says how the
work is done and which gates it must pass (`.github/pipeline.toml`). Several
issues are a batch: they go into one pull request.

## 1. Read the issues

For each issue:

```bash
gh issue view 42 --json number,title,body,labels,state
```

- Its workflow is the `workflow:` label. If it has none, ask the user which
  one, and add it (`gh issue edit 42 --add-label workflow:<name>`).
- Stop and ask if an issue is closed, or if the batch mixes a feature or a
  bug fix with other work, or a refactor with any change in behaviour: those
  go in pull requests of their own (AGENTS.md, "Pull requests").

## 2. Set up the branch

Work in a worktree of its own, on a branch named after the first issue:
`<number>-<short-title>`, from an up-to-date `origin/main`.

```bash
git fetch origin main
git worktree add ../<repo>-42 -b 42-short-title origin/main   # skip if the session already is in a fresh worktree
```

## 3. Do each issue in turn

For each issue, in order:

1. Record the task, so the Stop hook checks its gates when you finish:

   ```bash
   python3 tools/pipeline/pipeline.py task start --workflow <name> --issue 42
   ```

2. Read the workflow's own skill in `.claude/skills/<name>/SKILL.md` and
   follow it, together with AGENTS.md.
3. When you think it is done, run the gates yourself:

   ```bash
   python3 tools/pipeline/pipeline.py check
   ```

   Fix what fails. Never weaken a test, a check or a threshold to pass.
4. Commit the issue's work on its own, with `Refs #42` in the message.
5. If its gates still fail after a real effort (the Stop hook gives you
   three tries), do not hold up the rest of the batch: move its commits to a
   branch `<number>-needs-feedback`, open a draft PR for it with the
   `needs-feedback` label and the gate report in its description, and carry
   on with the next issue.

## 4. Open the pull request

1. Check the size: `python3 tools/pipeline/pipeline.py pr-size`. If it is
   over budget, split the batch, or say in the PR why it cannot be split.
2. Push and open the PR. Its description lists `Closes #42` for each issue,
   what each change does, and the gate report of the last `check`. Give the
   PR the workflow label of its issues (for a mixed batch, the stricter one:
   the label whose workflow has more checks).

   ```bash
   gh pr create --title "<what it does>" --body-file <file> --label workflow:<name>
   ```

3. `python3 tools/pipeline/pipeline.py task clear`, then tell the user the
   PR's link and anything a reviewer must decide (a gate marked "needs
   review").
