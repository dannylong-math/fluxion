# Writing tests

Tests use [boost-ext/ut](https://github.com/boost-ext/ut). This page covers how
tests are laid out, named and run. `test/examples/patterns_tests.cpp` shows
every pattern below in code that is compiled and run with the other tests;
copy from it.

## Layout

- One file per source unit: `test/<library>/<unit>_tests.cpp`. Constexpr
  tests of the same unit go in `test/<library>/<unit>_constexpr_tests.cpp`.
- Each file holds one suite, inside an anonymous namespace, and no `main`:

  ```cpp
  namespace {
  using namespace boost::ut;

  const suite<"<unit>"> <unit>_suite = [] {
    tag("fn:fluxion::lerp") / "endpoints are exact"_test = [] { /* ... */ };
  };
  }// namespace
  ```

- Every executable is built from `test/ut_main.cpp` (the shared `main`) plus
  the files listed for it in `test/CMakeLists.txt`:

  | Target | Holds |
  | --- | --- |
  | `tests` | Tests that must run: I/O, allocation, anything not constexpr. `expect(...)`. |
  | `constexpr_tests` | `STATIC_EXPECT(...)` tests: a `static_assert`, so they pass if the target builds. |
  | `relaxed_constexpr_tests` | The same files checked at run time, so a failing one builds and can be debugged. |

  Add a new file to the right `fluxion_add_test(...)` list.

- For a new function: make it `constexpr` if it can be, and test it with
  `STATIC_EXPECT` first. Build and run `relaxed_constexpr_tests` before
  `constexpr_tests`: it reports the failing line, where a failed
  `static_assert` only stops the build. Put what cannot be constexpr in
  `<unit>_tests.cpp`.

## Starting a test file

Copy one of these, replace `<library>`, `<unit>` and the function, and add
the file to `test/CMakeLists.txt` as shown. For the body of a test case,
copy the matching pattern from `test/examples/patterns_tests.cpp`: it is
compiled with the other tests, so it is known to work.

Run-time tests, `test/<library>/<unit>_tests.cpp`:

```cpp
#include <boost/ut.hpp>

#include <fluxion/<unit>.hpp>

namespace {
using namespace boost::ut;

const suite<"<unit>"> <unit>_suite = [] {
  tag("fn:fluxion::<function>") / "<what it checks>"_test = [] {
    expect(fluxion::<function>(/* input */) == /* result */);
  };
};
}// namespace
```

Compile-time tests, `test/<library>/<unit>_constexpr_tests.cpp`:

```cpp
#include <boost/ut.hpp>

#include <fluxion/<unit>.hpp>

#include "../static_expect.hpp"

namespace {
using namespace boost::ut;

const suite<"<unit>_constexpr"> <unit>_constexpr_suite = [] {
  tag("fn:fluxion::<function>") / "<what it checks>"_test = [] {
    STATIC_EXPECT(fluxion::<function>(/* input */) == /* result */);
  };
};
}// namespace
```

In `test/CMakeLists.txt`, add the run-time file to the `SOURCES` of
`tests`, the constexpr file to the `SOURCES` of both `constexpr_tests` and
`relaxed_constexpr_tests`, and the library's target to their `LIBRARIES`.

## Naming and tags

- **Tag every test case with the function it tests:** `tag("fn:<qualified
  name>")`, for example `tag("fn:fluxion::lerp")`. A test case that covers
  two functions gets two tags. The tags let you run the tests of one
  function, and tools count the tests of each function by them.
- **Tag slow test cases** (over about 100 ms) with `tag("slow")`.
- Name a test case after what it checks: `"returns 1 for 0"`, not `"test1"`.
  ut adds the type or value of a parameterized test to the name:
  `"midpoints (float)"`.

## Patterns

| Need | Pattern (see `patterns_tests.cpp`) |
| --- | --- |
| Run for several types | `"name"_test = []<std::floating_point T> { ... } \| std::tuple<float, double>{};` |
| Run for many values | `constexpr std::array inputs{...};` then `"name"_test = [](double x) { ... } \| inputs;` |
| Table of cases | a local `struct Case { ... };` and a `constexpr std::array<Case, N>`, with `<< "a=" << a` on `expect` so a failure names the case |
| Floating point | `expect(approx(got, want, tol<T>))` with a tolerance per type |
| Exceptions | `expect(throws<std::domain_error>([] { ... }))`, `expect(nothrow([] { ... }))` |
| Stop on a broken precondition | `expect(fatal(v.size() == 4_ul));` |
| Shared setup | nested `should("...") = [&] { ... };` sections |
| Compile-time checks | `STATIC_EXPECT(f(3) == 6);` in a `*_constexpr_tests.cpp` file |

Name the input tables (`constexpr std::array inputs{...}`): clang-tidy flags
bare numbers elsewhere as magic numbers.

## Running tests: three levels

1. **While you work on one function**, build only the test target and run
   only that function's tests:

   ```bash
   cmake --build out/build/unixlike-gcc-debug --target tests
   out/build/unixlike-gcc-debug/test/tests fn:fluxion::lerp
   ```

   Other filters: `'!slow'` skips slow tests; the name of a test case runs
   just that case; `?` matches any one character. `*` does **not** work: ut
   compares names and tags exactly.
2. **Before you call a change done**, run everything once, with coverage:

   ```bash
   cmake --workflow --preset coverage
   ```

   This runs the whole suite and reports line, branch, MC/DC and (GCC 15+)
   path coverage. Line and branch coverage of the functions you changed must
   be 100%, for each type a template is used with;
   `python3 tools/pipeline/pipeline.py check` runs the same and lists every
   gap (AGENTS.md, "Coverage").
3. **Before a merge**, the strict build and full suite with both compilers
   (only Clang in a Clang-only project), plus the fuzz tests
   (`ctest -L fuzz`).

## Machine-readable results

`<test executable> -r junit -o results.xml` writes JUnit XML. Read the
`failures` and `errors` counts: ut marks every test case `status="FAILED"`,
including passing ones.
