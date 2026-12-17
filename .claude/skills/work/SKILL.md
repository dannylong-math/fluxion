---
name: work
description: Work on one or more GitHub issues of this repository from start to pull request, following each issue's workflow label. Use when the user says /work 42, "do #42", "work on issues 42 and 43" or similar.
---

# Work on issues

To work on a whole epic in stacked pull requests, use the `epic` skill
instead. Do not start on an issue of an epic that already has a branch
`dev-epic-<number>`: that skill is working on it.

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
`<number>-<short-title>`, from an up-to-date `origin/main`. The workflow
agents work in the session's directory, so the session itself must be in
that worktree: if it is not already in a fresh one, enter one with the
`EnterWorktree` tool first. Then:

```bash
git fetch origin main
git switch -c 42-short-title origin/main
```

## 3. Hand each issue to its workflow agent

You coordinate; you do not write the code. Each issue goes to the agent of
its workflow, `.claude/agents/<name>-worker.md`, which starts with a fresh
context, the workflow's skill, and its own model and effort:

| Workflow | Agent | Model | Effort |
| --- | --- | --- | --- |
| design-api, implement-feature, fix-bug, optimize | `<name>-worker` | opus | high |
| refactor | `refactor-worker` | opus | medium |
| write-tests | `write-tests-worker` | sonnet | medium |
| document | `document-worker` | sonnet | low |

For each issue, in order:

1. **Size.** If the issue is on the user's GitHub Project, read its Size
   field (`gh project item-list <project> --owner @me --format json`, the
   item whose `content.number` is the issue). Size `L` or larger: start the
   agent one effort level higher than its default (low, medium, high,
   xhigh). Size `XS`: one level lower. No Size, or no access to the
   Project: use the default.
2. **Start the agent and wait for it** (run it in the foreground, never in
   the background). Its prompt holds only what it needs:
   - the issue's number, title and body (`gh issue view <n> --json title,body`);
   - for the second and later issues of a batch, one line per earlier
     issue saying what it changed (from that agent's report), since its
     code is already in the working tree.
3. **Check its work yourself** when it returns:

   ```bash
   python3 tools/pipeline/pipeline.py check --workflow <name>
   ```

   The agent's stop hook ran the same gates, but confirm.
4. **Commit** the issue's work on its own, with `Refs #<n>` in the message.
   Keep the agent's report for the review and the PR.
5. **If its gates still fail** after the agent's three tries, do not hold
   up the rest of the batch: move its commits to a branch
   `<n>-needs-feedback`, open a draft PR for it with the `needs-feedback`
   label and the gate report in its description, and carry on with the next
   issue.

## 4. Review in a fresh context

When every issue is committed, start the `code-reviewer` agent and wait
for it. It must judge the code without your view of how it was written, so
its prompt holds **only**:

- for each issue: number, title, workflow, and the goal and "Done when"
  sections of its body;
- the branch name, and `git diff --stat origin/main...HEAD`;
- any constraint the issues or the user named that is not in AGENTS.md.

Never pass it the workers' reports, your reasoning or the diff's content:
it reads the code itself.

Then handle each finding:

- A `bug` or `risk` that you can confirm in the code: start the issue's
  workflow agent again (fresh, as in step 3) with the finding as its
  prompt, together with the issue, run `check`, and commit the fix with
  `Refs #<n>`.
- A finding you judge wrong, and every `nit`: do not change the code; list
  it in the PR description with your reason.
- An issue the reviewer says does not meet its goal: treat it as a `bug`.

If you fixed anything, review once more with a fresh `code-reviewer` (the
same prompt). Stop after two review rounds: list what remains in the PR.

## 5. Open the pull request

1. Check the size: `python3 tools/pipeline/pipeline.py pr-size`. If it is
   over budget, split the batch, or say in the PR why it cannot be split.
2. Run `python3 tools/pipeline/pipeline.py check --workflow <name>` once
   more on the whole branch (with the stricter workflow of a mixed batch).
3. Push and open the PR. Its description lists `Closes #<n>` for each
   issue, what each change does, the gate report of the last `check`, and a
   **Review** section: the findings fixed, and those left with the reason.
   Give the PR the workflow label of its issues (for a mixed batch, the
   stricter one: the label whose workflow has more checks).

   ```bash
   gh pr create --title "<what it does>" --body-file <file> --label workflow:<name>
   ```

4. Tell the user the PR's link and anything a reviewer must decide (a gate
   marked "needs review", a finding you left).
