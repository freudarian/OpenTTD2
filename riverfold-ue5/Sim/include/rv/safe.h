// Riverfold: what the standard library does with an exception, done without one.
//
// Unreal is built without exceptions. There a call of an empty std::function, at() with a key that is gone, or substr() behind the end of a text ends the game, and
// says nothing. These do nothing instead, or give an empty value. That is never right, only better than the end: look before you ask when something may be gone.
// Missed() counts, and the tests want 0. Game/Check/strict/throws.py finds what should be written with these. The models have the same in rvart/safe.h.
#pragma once
#include <atomic>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace rv {

/** How often something was asked that was not there. */
inline std::atomic<uint32_t> &Missed() { static std::atomic<uint32_t> times{0}; return times; }
inline uint32_t &MissedHere() { static thread_local uint32_t times = 0; return times; } ///< Only on this thread: reading a file must not be blamed for what a game beside it does.
/** The first place in the code that asked, for the report of a player. */
struct MissedPlace { std::atomic<const char *> file{nullptr}; std::atomic<uint32_t> line{0}; };
inline MissedPlace &MissedFirst() { static MissedPlace place; return place; }
inline void Miss(const std::source_location &where)
{
	if (Missed()++ == 0) { MissedFirst().line = uint32_t(where.line()); MissedFirst().file = where.file_name(); }
	MissedHere()++;
}

/** What stands in the place of something that is not there. A type whose empty value cannot be used writes its own: see Industry. */
template <class T> struct EmptyOf { static T Make() { return T(); } };
template <class T> struct EmptyOf<std::shared_ptr<T>> { static std::shared_ptr<T> Make() { return std::make_shared<T>(EmptyOf<std::remove_const_t<T>>::Make()); } }; ///< So that -> goes on to work.
template <class T> const T &Nothing();
template <class T> struct EmptyOf<const T *> { static const T *Make() { return &Nothing<T>(); } };
template <class T> const T &Nothing() { static const T none = EmptyOf<T>::Make(); return none; }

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
		Miss(std::source_location::current());
		if constexpr (std::is_reference_v<R>) return Nothing<std::remove_cvref_t<R>>();
		else if constexpr (!std::is_void_v<R>) return R();
	}
};

template <class T> T &Spare() ///< Another for each thread, and empty each time.
{
	if constexpr (std::is_const_v<T>) return Nothing<std::remove_const_t<T>>();
	else { static thread_local T spare; spare = EmptyOf<T>::Make(); return spare; }
}

/** all.at(key). When it is gone: an empty value, and what is written into it is forgotten. */
template <class All, class Key> requires requires { typename All::mapped_type; } auto &ItemOf(All &all, const Key &key, const std::source_location &where = std::source_location::current())
{
	if (const auto i = all.find(key); i != all.end()) return i->second;
	Miss(where);
	return Spare<std::remove_reference_t<decltype((all.begin()->second))>>();
}
/** The same for a list with numbers. */
template <class All, class Key> requires (!requires { typename All::mapped_type; }) auto &ItemOf(All &all, const Key &key, const std::source_location &where = std::source_location::current())
{
	if (const size_t i = size_t(key); i < std::size(all)) return all[i];
	Miss(where);
	return Spare<std::remove_reference_t<decltype(all[0])>>();
}

/** text.substr(from, count). Nothing when `from` lies behind the end. */
inline std::string Cut(const std::string &text, size_t from, size_t count = std::string::npos) { return from < text.size() ? text.substr(from, count) : std::string(); } // throws: no, because from is inside.

/** The whole number that the text is. `none`: it is something else, or too large. */
inline int64_t NumberIn(std::string_view text, int64_t none = 0)
{
	int64_t n = 0;
	const auto [end, bad] = std::from_chars(text.data(), text.data() + text.size(), n);
	return bad == std::errc() && end == text.data() + text.size() ? n : none;
}

} // namespace rv
