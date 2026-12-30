// Riverfold: a function that may be called when it is empty.
//
// Unreal is built without exceptions: there a call of an empty std::function ends the game, and says nothing. This one gives an empty value. The rules have the same
// in rv/safe.h, with more.
#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <utility>

namespace rv::art {

/** How often something was asked that was not there. */
inline std::atomic<uint32_t> &Missed() { static std::atomic<uint32_t> times{0}; return times; }

template <class T> const T &EmptyResult() { static const T none{}; return none; }

/** A std::function that may be called when it is empty: then it gives an empty value. */
template <class Sort> class SafeFunction;
template <class T> struct IsSafeFunction : std::false_type {};
template <class S> struct IsSafeFunction<SafeFunction<S>> : std::true_type {};
template <class R, class... A> class SafeFunction<R(A...)> : public std::function<R(A...)> {
	using Base = std::function<R(A...)>;
	template <class F> static Base From(F &&f) { if constexpr (IsSafeFunction<std::remove_cvref_t<F>>::value) { if (!f) return Base(); } return Base(std::forward<F>(f)); }
public:
	SafeFunction() = default;
	SafeFunction(std::nullptr_t) {}
	template <class F> requires (!std::is_same_v<std::remove_cvref_t<F>, SafeFunction> && !std::is_base_of_v<SafeFunction, std::remove_cvref_t<F>> && std::is_constructible_v<std::function<R(A...)>, F>)
	SafeFunction(F &&f) : Base(From(std::forward<F>(f))) {}

	R operator()(A... a) const
	{
		if (*this) return Base::operator()(std::forward<A>(a)...);
		Missed()++;
		if constexpr (std::is_reference_v<R>) return EmptyResult<std::remove_cvref_t<R>>();
		else if constexpr (!std::is_void_v<R>) return R();
	}
};

} // namespace rv::art
