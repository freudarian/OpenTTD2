// Riverfold: one list of fields for each struct, used for the fingerprint, for saving and for loading.
// A struct writes: template <class S, class A> static void Fields(S &s, A &a) { a(s.one, s.two); }
#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <vector>

namespace rv {

/** Walks through the fields. The three ways of use below say what happens with a number, and with the size of a list. */
template <class Me> class Archive {
public:
	template <class... T> void operator()(T &...v) { (this->One(v), ...); }
	/** A list of things with x and y. */
	template <class T> void Pairs(T &v) { this->Self().Size(v); for (auto &p : v) { this->One(p.x); this->One(p.y); } }

private:
	Me &Self() { return static_cast<Me &>(*this); }

	template <class T> void One(T &v)
	{
		using P = std::remove_const_t<T>;
		if constexpr (std::is_arithmetic_v<P> || std::is_enum_v<P>) this->Self().Number(v);
		else P::Fields(v, *this);
	}
	template <class T> void Items(T &v) { this->Self().Size(v); for (auto &i : v) this->One(i); }
	template <class T> void One(std::vector<T> &v) { this->Items(v); }
	template <class T> void One(const std::vector<T> &v) { this->Items(v); }
	template <class T> void One(std::deque<T> &v) { this->Items(v); }
	template <class T> void One(const std::deque<T> &v) { this->Items(v); }
	void One(std::string &v) { this->Items(v); }
	void One(const std::string &v) { this->Items(v); }
	template <class T, size_t N> void One(std::array<T, N> &v) { for (T &i : v) this->One(i); }
	template <class T, size_t N> void One(const std::array<T, N> &v) { for (const T &i : v) this->One(i); }
	template <class K, class V> void One(const std::map<K, V> &v) { this->Self().Size(v); for (auto &[k, i] : v) { this->One(k); this->One(i); } }
	template <class K, class V> void One(std::map<K, V> &v)
	{
		uint32_t count = this->Self().Count(v.size());
		v.clear();
		for (uint32_t n = 0; n < count && this->Self().Good(); n++) { K k{}; V i{}; this->One(k); this->One(i); v.emplace(std::move(k), std::move(i)); }
	}
	template <class T> void One(const std::shared_ptr<const T> &v) { this->One(*v); }
	template <class T> void One(std::shared_ptr<const T> &v) { auto made = std::make_shared<T>(); this->One(*made); v = made; }
};

/** Makes a number of 64 bits that differs when anything differs. */
class Hasher : public Archive<Hasher> {
public:
	uint64_t hash = 14695981039346656037ull;
	void Add(uint64_t v) { this->hash = (this->hash ^ v) * 1099511628211ull; this->hash ^= this->hash >> 29; }
	template <class T> void Number(const T &v)
	{
		if constexpr (std::is_same_v<T, double>) this->Add(std::bit_cast<uint64_t>(v)); else this->Add(uint64_t(int64_t(v)));
	}
	template <class T> void Size(const T &v) { this->Add(v.size()); }
};

/** Writes bytes, the lowest first, so that every computer can read them. */
class Saver : public Archive<Saver> {
public:
	std::vector<uint8_t> bytes;
	template <class T> void Number(const T &v)
	{
		uint64_t n;
		if constexpr (std::is_same_v<T, double>) n = std::bit_cast<uint64_t>(v); else n = uint64_t(int64_t(v));
		for (size_t i = 0; i < sizeof(T); i++) this->bytes.push_back(uint8_t(n >> (8 * i)));
	}
	template <class T> void Size(const T &v) { this->Number(uint32_t(v.size())); }
};

/** Reads the same bytes. After damage Good() is false, and what was read must be thrown away. */
class Loader : public Archive<Loader> {
public:
	explicit Loader(const std::vector<uint8_t> &bytes) : bytes(bytes) {}
	bool Good() const { return this->good; }
	bool AtEnd() const { return this->at == this->bytes.size(); }
	template <class T> void Number(T &v)
	{
		if (this->bytes.size() - this->at < sizeof(T)) { this->good = false; this->at = this->bytes.size(); v = T{}; return; }
		uint64_t n = 0;
		for (size_t i = 0; i < sizeof(T); i++) n |= uint64_t(this->bytes[this->at++]) << (8 * i);
		if constexpr (std::is_enum_v<T>) {
			if (n >= uint64_t(T::COUNT)) { this->good = false; n = 0; }
			v = T(n);
		} else if constexpr (std::is_same_v<T, bool>) v = n != 0;
		else if constexpr (std::is_same_v<T, double>) v = std::bit_cast<double>(n);
		else v = T(n);
	}
	uint32_t Count(size_t) { uint32_t n = 0; this->Number(n); if (n > this->bytes.size() - this->at) { this->good = false; n = 0; } return n; } ///< Everything takes at least one byte.
	template <class T> void Size(T &v) { v.clear(); v.resize(this->Count(0)); }

private:
	const std::vector<uint8_t> &bytes;
	size_t at = 0;
	bool good = true;
};

} // namespace rv
