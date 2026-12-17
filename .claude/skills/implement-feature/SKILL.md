---
name: implement-feature
description: How to implement a new feature in this C++ project, for an issue labelled workflow:implement-feature. Used by the work skill.
---

# Implement a feature

Gates (`.github/pipeline.toml`): no suppressions, no rule files changed,
every public function in the files you touch documented, and every line and
branch of the functions you change covered, in each version of a template
(AGENTS.md, "Coverage").

1. Read AGENTS.md and `test/TESTING.md` before writing code.
2. Work in small steps. After each, build only the test target you touched
   and run its tests by tag: `out/build/<preset>/test/tests fn:<qualified name>`.
   Run the whole suite at the end.
3. Every function you add or change gets tests tagged `fn:<qualified name>`
   that take every branch both ways. `pipeline.py check` lists what is left.
4. Document every public function: a brief, `@param` for each parameter,
   `@return` when it returns a value, and a short `@code` example of its
   typical use (see the `document` skill). Describe the contract, not the
   code.
5. If the API was designed beforehand, its functions are stubs marked
   `// STUB(#<issue>)`. Replace every one that names your issue, and drop the
   `STUBBED` option of an example in `examples/` once nothing it calls is a
   stub. Keep the agreed signatures and contracts; if one cannot work, stop
   and report why instead of changing it.
6. Stay in scope: the feature, its tests and its documentation. Refactoring
   or optimizing other code, and any change to the build or to a check, are
   issues of their own; note them for the user instead.
