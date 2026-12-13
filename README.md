# cpp-template

[![ci](https://github.com/dannylong-math/cpp-template/actions/workflows/ci.yml/badge.svg)](https://github.com/dannylong-math/cpp-template/actions/workflows/ci.yml)

A template for C++23 libraries that enforces code quality with tools.
Derived from [cpp-best-practices/cmake_template](https://github.com/cpp-best-practices/cmake_template).

When built as the top-level project, the default configuration has

- warnings as errors, with a strict warning set for GCC and Clang
- AddressSanitizer and UndefinedBehaviorSanitizer
- clang-tidy and cppcheck on every source file
- hardening flags (`_GLIBCXX_ASSERTIONS`, stack protector, control-flow protection)
- function complexity limits, checked by lizard as part of `ctest`
- unit tests with [boost-ext/ut](https://github.com/boost-ext/ut), including compile-time (constexpr) tests
- fuzz tests with libFuzzer when the compiler is Clang
- one-command test coverage: `cmake --workflow --preset coverage`

When it is consumed by another project (`add_subdirectory`, CPM,
FetchContent) or configured with `-Dmyproject_PACKAGING_MAINTAINER_MODE=ON`,
all of that is off and it builds as a plain library.

The only dependency is boost-ext/ut, fetched with
[CPM](https://github.com/cpm-cmake/CPM.cmake) and only when testing. Add your
own in `Dependencies.cmake`.

## Start a project from the template

1. Click **Use this template** on GitHub and create the repository. Give it a
   description; it ends up in the README.
2. Wait for the **Template Janitor** workflow to finish. It renames the
   placeholder project `myproject` to the name of the new repository
   (`-` and `.` become `_`), installs a project README, removes the
   template-only files and commits.
3. Clone and build:

   ```bash
   cmake --preset unixlike-clang-debug        # or unixlike-gcc-debug
   cmake --build out/build/unixlike-clang-debug
   ctest --test-dir out/build/unixlike-clang-debug --output-on-failure
   ```

Requirements: CMake 3.29 or newer, Ninja, GCC 16 or Clang 23, and for the
default build clang-tidy, cppcheck and lizard. A requested tool that is
missing stops the configuration instead of being skipped; the install
commands are at the end of [AGENTS.md](AGENTS.md).

## Clang-only projects

For a project that only builds with Clang, for example because it uses the
[Enzyme](https://enzyme.mit.edu/) plugin, change one line near the top of
`CMakeLists.txt`:

```cmake
set(myproject_CLANG_ONLY ON)
```

Configuring with another compiler then fails with a clear message, and CI
reads the same line and drops its GCC jobs.

## Coverage

```bash
cmake --workflow --preset coverage         # coverage-clang to force Clang
```

configures a coverage build, runs every test and prints a per-file table
whose `Missing` column lists the lines no test executed. Reports are written
to `out/build/coverage/coverage/` as text, JSON, HTML and Cobertura XML.
Set `myproject_COVERAGE_MIN_LINES` or `myproject_COVERAGE_MIN_BRANCHES` to
make the command fail below a percentage.

## AI agents

[AGENTS.md](AGENTS.md) holds the working rules for coding agents: never
disable a check, how to build, test and read the coverage report, and the
C++ conventions. `CLAUDE.md` points Claude Code at the same file.
[HUMAN_GUIDELINES.md](HUMAN_GUIDELINES.md) explains the reasoning.

## Continuous integration

`.github/workflows/ci.yml` builds and tests Debug and Release with GCC 16 and
Clang 23 in the strict configuration, reports coverage and checks
formatting with clang-format. The compiler versions are two variables at the
top of that file.

## What changed from upstream

- Catch2 replaced by boost-ext/ut; fmt, spdlog, CLI11, FTXUI and
  lefticus/tools removed together with the demo program
- Docker/devcontainer, WebAssembly, GitLab CI, Codecov and CodeQL removed
- CI reduced to Linux with GCC and Clang
- `AGENTS.md`, `HUMAN_GUIDELINES.md` and the lizard complexity check, adapted
  from upstream pull request #112
- warnings-as-errors through `COMPILE_WARNING_AS_ERROR`, from upstream pull
  request #165
- packaging rewritten with CMake's own modules; upstream downloaded two
  helper projects at configure time
- clang-tidy analyses each target with that target's own flags
