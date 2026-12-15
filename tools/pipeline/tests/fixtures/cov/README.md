# Coverage fixtures

Real coverage output from compiling `f.cpp.txt`, a small function with an
`&&` and a loop. `test_covdata.py` reads these files with `covdata.py` and
checks the counts, so the parsers are tested against real compiler output
without needing a compiler in the job.

| File | Made by | Holds |
| --- | --- | --- |
| `gcc.gcov.json.gz` | GCC, `gcov --json-format` | lines, branches, conditions, paths |
| `clang.lcov` | `llvm-cov export --format=lcov` | lines, branches |
| `clang.json` | `llvm-cov export` | MC/DC records |

The source is kept as `.txt` so that clang-format, which checks every `.cpp`
file, leaves its line numbers matching the recorded data.
