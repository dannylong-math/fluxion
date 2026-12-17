# fluxion

[![ci](https://github.com/dannylong-math/fluxion/actions/workflows/ci.yml/badge.svg)](https://github.com/dannylong-math/fluxion/actions/workflows/ci.yml)
[![codecov](https://codecov.io/gh/dannylong-math/fluxion/graph/badge.svg)](https://codecov.io/gh/dannylong-math/fluxion)



## Build and test

Requires CMake 3.29 or newer, Ninja and a C++23 compiler (GCC 16 or Clang 23).
The default build also needs clang-tidy, cppcheck and lizard; see the tool
list at the end of [AGENTS.md](AGENTS.md).

```bash
cmake --preset unixlike-clang-debug        # or unixlike-gcc-debug
cmake --build out/build/unixlike-clang-debug
ctest --test-dir out/build/unixlike-clang-debug --output-on-failure
```

Test coverage, with the lines no test reaches:

```bash
cmake --workflow --preset coverage
```

To build without the developer checks, for example to install the library:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -Dfluxion_PACKAGING_MAINTAINER_MODE=ON
cmake --build build
cmake --install build --prefix <where>
```

## Contributing

[HUMAN_GUIDELINES.md](HUMAN_GUIDELINES.md) describes how this project is
developed. AI agents follow [AGENTS.md](AGENTS.md).
