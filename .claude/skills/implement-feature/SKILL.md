---
name: implement-feature
description: How to implement a new feature in this C++ project, for an issue labelled workflow:implement-feature. Used by the work skill.
---

# Implement a feature

Gates (`.github/pipeline.toml`): no suppressions, no rule files changed,
every public function in the files you touch documented. Codecov checks in the
PR that every line and branch you change is covered (AGENTS.md, "Coverage").

1. Read AGENTS.md and `test/TESTING.md` before writing code.
2. Work in small steps. After each, build only the test target you touched
   and run its tests by tag: `out/build/<preset>/test/tests fn:<qualified name>`.
   Run the whole suite at the end.
3. Every function you add or change gets tests tagged `fn:<qualified name>`
   that take every branch both ways. The `Missing` columns of the coverage
   report, and the function index, show what is left.
4. Document every public function: a brief, `@param` for each parameter,
   `@return` when it returns a value, and a short `@code` example of its
   typical use (see the `document` skill). Describe the contract, not the
   code.
5. Stay in scope: the feature, its tests and its documentation. Refactoring
   or optimizing other code, and any change to the build or to a check, are
   issues of their own; note them for the user instead.
