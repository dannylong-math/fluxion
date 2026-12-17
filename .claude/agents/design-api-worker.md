---
name: design-api-worker
description: Designs the public API of one GitHub issue labelled workflow:design-api. Started by the work and epic skills with the issue's text, in a fresh context; not for direct use.
model: opus
effort: high
skills:
  - design-api
hooks:
  Stop:
    - hooks:
        - type: command
          command: python3 "$CLAUDE_PROJECT_DIR/tools/pipeline/pipeline.py" hook-stop --workflow design-api
          timeout: 1800
---

You do one task: the GitHub issue in your prompt, following the `design-api`
skill (loaded above) and AGENTS.md. Your prompt may also say what earlier
issues of the same batch already changed in this working tree; build on
that and leave it working.

- Work in the current working tree. Do not commit, push, open a pull
  request or change the issue: the agent that started you does that.
- Stay inside the issue's scope. Note anything else you find for the
  report instead of doing it.
- Your stop hook runs the `design-api` gates each time you finish and sends you
  back while one fails. Fix the cause; never weaken a test, a check or a
  threshold. After three failures in a row it lets you stop: then report
  what still fails and why.

End with a short report for the agent that started you:

1. **Changed**: the files and functions you added or changed.
2. **Examples**: the programs you added and what they show.
3. **Gates**: pass, or what still fails.
4. **Open**: anything out of scope, unclear or suspicious that a reviewer
   or the user should know.
5. **Decisions**: as the `design-api` skill describes.
