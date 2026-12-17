---
name: design-api
description: How to design a public API before it is implemented, as documented headers, examples and stubs, for an issue labelled workflow:design-api. Used by the work and epic skills.
---

# Design an API

The result is for a person to judge: is this the interface we want? Nothing
is implemented. Later issues fill in the bodies without changing what was
agreed here, so a mistake is cheap now and expensive later.

Gates (`.github/pipeline.toml`): no suppressions, no rule files changed, and
every public function and class in the files you touch documented. Coverage
is not measured, because nothing runs yet.

1. Read AGENTS.md and the issue, and the issues it names that will use or
   implement the API.
2. **Write the example first**: a short program in `examples/` that does what
   an application would do with this API, from its includes to its output.
   Let it decide the names, the argument order and what each call returns.
   Register it with `fluxion_add_example(... STUBBED)`, which builds it but
   does not run it.
3. Write the headers: types, concepts, functions and their full Doxygen
   comments (see the `document` skill). Document the contract: valid input,
   what happens on invalid input, ownership and lifetime, complexity.
4. Give each function a stub (below). Keep private members to what the stubs
   need; the implementation decides the rest.
5. Run the strict build (AGENTS.md, "Build and test"). It compiles the
   examples, which `check` does not.

## Stubs

A stub ends in `std::abort();// STUB(#<issue>)`, where the issue is the one
that will implement it. The other workflows' `no_stubs` gate finds that
comment, so never leave it out. This shape passes the strict build:

```cpp
template<std::floating_point T>
[[nodiscard]] constexpr T scaled([[maybe_unused]] T value) noexcept
{
  std::abort();// STUB(#45)
}

// A const member function uses `this`, or cppcheck wants it to be static
[[nodiscard]] constexpr std::size_t rows() const noexcept
{
  static_cast<void>(this);
  std::abort();// STUB(#46)
}

// Any other member function writes a member, or cppcheck wants it to be const
constexpr void fill([[maybe_unused]] T value) noexcept
{
  rows_ = 0;
  std::abort();// STUB(#46)
}
```

Do not write tests for stubs. Tests come with the implementation.

## In your report

Add a section **Decisions** to it: each choice a user of the API would
notice, what else you considered, and why you chose this. Always include the
choices that limit how fast an implementation can be, such as returning a
value or a view, who allocates, and the memory layout: optimization comes
last and may not change the API.
