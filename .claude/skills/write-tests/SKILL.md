---
name: write-tests
description: How to raise the test coverage of given functions without touching library code, for an issue labelled workflow:write-tests. Used by the work skill.
---

# Write tests

Gates: no suppressions, no rule files changed, no change to library code
(comments only), new tests, and 100% branch coverage of every function your
new tests are tagged with (`fn:<qualified name>`).

1. Follow `test/TESTING.md`: one suite per unit, every test case tagged
   `fn:<qualified name>`, loops over types and inputs where they make the
   tests shorter. Start a new test file from its skeletons ("Starting a
   test file"), and copy each test case from the numbered pattern in
   `test/examples/patterns_tests.cpp` that fits:

   | Need | Pattern |
   | --- | --- |
   | the same check for several types | 1 |
   | a table of cases, each with its expected result | 2 |
   | the same check for many values | 3 |
   | exceptions | 4 |
   | shared setup, a precondition that stops the test | 5 |
   | a slow test (over about 100 ms) | 6 |
2. Run `python3 tools/pipeline/pipeline.py check` and read the function
   index (`out/functions/functions.md`) for the missing branch and MC/DC
   lines of the targets. Write a test for each; prefer tests that check
   behaviour (results, errors) over tests that only run lines. Aim past
   branch coverage, at full MC/DC.
3. Never change library code. A branch that no input can reach, or a test
   that shows a bug, is a finding: leave that test out, describe it in the
   PR, and suggest a fix-bug issue.
