---
name: refactor
description: How to make given functions simpler without changing what they do, for an issue labelled workflow:refactor. Used by the work skill.
---

# Refactor

Gates: no suppressions, no rule files changed, every public function in the
files you touch documented. Codecov checks in the PR that every line and
branch you change is covered (AGENTS.md, "Coverage").

1. Before you start, the targets must be fully covered: run
   `python3 tools/pipeline/pipeline.py check` and read the index. If they are
   not, stop and suggest a write-tests issue first; the tests are your
   safety net.
2. Prefer deleting code, using the standard library and splitting a function
   by job (never by line count) over adding layers.
3. Keep the tests passing after every step, and do not edit existing tests.
   Keep the public API unless the issue allows changing it.
4. A bug you find is a fix-bug issue, not part of this change.
5. In the PR, say what changed and why it is simpler.
