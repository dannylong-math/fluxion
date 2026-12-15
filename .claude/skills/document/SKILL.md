---
name: document
description: How to write the Doxygen documentation of given functions without changing code, for an issue labelled workflow:document. Used by the work skill.
---

# Document

Gates: no suppressions, no rule files changed, no change to library code
(comments only), every public function in the files you touch fully
documented, with a `@code` example on each public class and free function.

- A one-line brief, then details only where the behaviour is not obvious:
  preconditions, units, complexity, what happens on bad input, thread safety.
- `@param` for every parameter, `@return` when a value is returned,
  `@throws` for exceptions.
- Describe the contract, not the implementation.
- Give every public class and free function a short example of its typical
  use in a `@code` ... `@endcode` block: a few lines that a user could
  paste, with the result shown in a comment. Base it on a passing test of
  that function, so that the example is known to work. Member functions
  need one only when their use is not obvious from the class example.

  ```cpp
  /// @brief Computes n! for small n.
  ///
  /// @code
  /// const int f = factorial(3);  // 6
  /// @endcode
  ///
  /// @param input n, at most 12
  /// @return n!
  ```
- If the code looks wrong, do not change it: describe it in the PR and
  suggest a fix-bug issue.
- `cmake --workflow --preset docs` must build without warnings.
