---
name: fix-bug
description: How to fix a bug in this C++ project, starting from a failing test, for an issue labelled workflow:fix-bug. Used by the work skill.
---

# Fix a bug

Gates: no suppressions, no rule files changed, a new test, every public
function in the files you touch documented, and every line and branch of the
functions you change covered, in each version of a template (AGENTS.md,
"Coverage").

1. Write a test that reproduces the bug first. Tag it `fn:<qualified name>`
   and run it to see it fail. Commit it on its own, so the history shows it
   failing before the fix.
2. Find the root cause. Fix it once, where it lives, not in one caller.
3. Run the new test, then the whole suite.
4. Stay in scope: the smallest fix of the cause and its test. A feature or a
   refactor you notice is a new issue; tell the user.
5. In the PR description, say what the cause was and how the test shows it.
