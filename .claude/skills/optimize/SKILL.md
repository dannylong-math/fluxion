---
name: optimize
description: How to make given functions faster without changing behaviour or API, measured with nanobench, for an issue labelled workflow:optimize. Used by the work skill.
---

# Optimize

Gates: no suppressions, no rule files changed, every public function in the
files you touch documented, and every line and branch of the functions you
change covered, in each version of a template (AGENTS.md, "Coverage"). The
issue may give a speed-up goal: it is a stretch target on purpose, so do not
stop early or call it impossible without evidence.

1. The targets must be fully covered first (`pipeline.py check`); if not,
   stop and suggest a write-tests issue.
2. If a target has no benchmark, add one (AGENTS.md, "Benchmarks"), named
   after the qualified function, and commit it on its own before any change.
   Never edit it afterwards to make a result look better.
3. Measure on the machine the issue names (its Machine field), in the
   `bench` preset. Profile (`perf stat`, `perf record`) and write down the
   bottleneck before changing code.
4. Try one idea at a time, measure each, keep only the winners. Keep the
   tests green and the public API unchanged.
5. If the issue names a library to compare against, add it to the benchmark
   target only (CPM, pinned, `SYSTEM YES`), benchmark it on the same inputs
   as `competitor:<its function>`, and check that both return the same
   results.
   ADOL-C and Enzyme are the exception to CPM: they are optional, installed
   separately, and found by the benchmark target only (AGENTS.md,
   "Benchmarks").
6. In the PR: the bottleneck, a table of every attempt (idea, measured
   change, kept or not), the machine, and if the goal was missed, what limits
   further gains, backed by measurements.
