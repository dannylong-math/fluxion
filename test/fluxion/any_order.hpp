#ifndef ANY_ORDER_HPP
#define ANY_ORDER_HPP

#include <concepts>
#include <type_traits>

// Whether a call with three arguments gives a type, or does not compile, in each of their six orders

template<class Result, class Function, class... Args>
concept call_gives =
  std::invocable<const Function &, Args...> && std::same_as<std::invoke_result_t<const Function &, Args...>, Result>;

template<class Result, class Function, class A, class B, class C>
concept gives_in_any_order = call_gives<Result, Function, A, B, C> && call_gives<Result, Function, A, C, B>
                             && call_gives<Result, Function, B, A, C> && call_gives<Result, Function, B, C, A>
                             && call_gives<Result, Function, C, A, B> && call_gives<Result, Function, C, B, A>;

template<class Function, class A, class B, class C>
concept rejects_in_any_order =
  !std::invocable<const Function &, A, B, C> && !std::invocable<const Function &, A, C, B>
  && !std::invocable<const Function &, B, A, C> && !std::invocable<const Function &, B, C, A>
  && !std::invocable<const Function &, C, A, B> && !std::invocable<const Function &, C, B, A>;

#endif
