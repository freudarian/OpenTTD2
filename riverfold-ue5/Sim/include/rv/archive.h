// Riverfold: one list of fields for each struct, used for the fingerprint, for saving and for loading.
// A struct writes: template <class S, class A> static void Fields(S &s, A &a) { a(s.one, s.two); }
#pragma once
#include "rv/safe.h"
#include <array>
#include <atomic>
#include <bit>
#include <cstdint>
#include <deque>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

namespace rv {

/** Goes up when a saved struct gets another field. New fields come at the end of Fields, with a.Since(SAVE_VERSION, s.field). See Docs/saving.md. */
constexpr uint32_t SAVE_VERSION = 14;

/** The numbers of an enum lie below this. Add-ons bring more kinds of some things: those come after COUNT, which itself is never one. */
template <class E> uint64_t Beyond() { return uint64_t(E::COUNT); }
template <class E> bool Known(E v) { return uint64_t(v) < Beyond<E>() && v != E::COUNT; }

/** Walks through the fields. The three ways of use below say what happens with a number, and with the size of a list. */
template <class Me> class Archive {
public:
	uint32_t version = SAVE_VERSION; ///< Of the save. When loading it can be older.
	template <class... T> void operator()(T &...v) { (this->One(v), ...); }
	/** A field that older saves do not have. There it keeps the value that a new struct gives it. */
	template <class T> void Since(uint32_t first, T &v) { if (this->version >= first) this->One(v); }
	/** A choice out of an enum, or one more value beyond it that means none or all. */
	template <class T, class V> void OrNone(T &v, V none)
	{
		uint8_t n = v == none ? uint8_t(V::COUNT) : uint8_t(v);
		(*this)(n);
		if constexpr (!std::is_const_v<T>) v = Known(V(n)) ? V(n) : none;
	}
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
	void One(std::string &v) { this->Items(v); if constexpr (requires { this->Self().Text(v); }) this->Self().Text(v); }
	void One(const std::string &v) { this->Items(v); }
	template <class T, size_t N> void One(std::array<T, N> &v) { for (T &i : v) this->One(i); }
	template <class T, size_t N> void One(const std::array<T, N> &v) { for (const T &i : v) this->One(i); }
	template <class K, class V> void One(const std::map<K, V> &v) { this->Self().Size(v); for (auto &[k, i] : v) { this->One(k); this->One(i); } }
	template <class K, class V> void One(std::map<K, V> &v)
	{
		uint32_t count = this->Self().Count(v.size());
		v.clear();
		for (uint32_t n = 0; n < count && this->Self().Good(); n++) {
			if constexpr (requires { this->Self().Take(1, 1); }) if (!this->Self().Take(1, sizeof(K) + sizeof(V) + 48)) return;
			K k{}; V i{}; this->One(k); this->One(i);
			v.emplace(std::move(k), std::move(i));
		}
	}
	/* First which one, then its fields. */
	template <class... T> void One(const std::variant<T...> &v) { const uint8_t which = uint8_t(v.index()); this->One(which); std::visit([this](const auto &i) { this->One(i); }, v); }
	template <class... T> void One(std::variant<T...> &v)
	{
		if constexpr (requires { this->Self().Bad(); }) {
			uint8_t which = 0;
			this->One(which);
			if (which >= sizeof...(T)) { this->Self().Bad(); return; }
			uint8_t n = 0;
			((n++ == which ? void(v = T{}) : void()), ...);
			std::visit([this](auto &i) { this->One(i); }, v);
		} else this->One(std::as_const(v));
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
		if constexpr (std::is_same_v<T, double>) this->Whole(std::bit_cast<uint64_t>(v), 8);
		else if constexpr (std::is_same_v<T, float>) this->Whole(std::bit_cast<uint32_t>(v), 4);
		else if constexpr (sizeof(T) == 1) this->bytes.push_back(uint8_t(v));
		else if constexpr (std::is_signed_v<T>) this->Short(uint64_t(int64_t(v)) << 1 ^ uint64_t(int64_t(v) >> 63));
		else this->Short(uint64_t(v));
	}
	void Whole(uint64_t n, int size) { for (int i = 0; i < size; i++) this->bytes.push_back(uint8_t(n >> (8 * i))); }
	/** Small numbers take fewer bytes: 7 bits in each. */
	void Short(uint64_t n) { for (; n >= 128; n >>= 7) this->bytes.push_back(uint8_t(n | 128)); this->bytes.push_back(uint8_t(n)); }
	template <class T> void Size(const T &v) { this->Number(uint32_t(v.size())); }
};

/** Good UTF-8, without control signs and without signs that turn the direction of other text around. */
inline bool IsText(const std::string &v)
{
	for (size_t i = 0; i < v.size();) {
		const uint8_t first = uint8_t(v[i]);
		const size_t more = first < 0x80 ? 0 : first >= 0xC2 && first < 0xE0 ? 1 : first >= 0xE0 && first < 0xF0 ? 2 : first >= 0xF0 && first < 0xF5 ? 3 : 4;
		if (more == 4 || i + more >= v.size()) return false;
		uint32_t sign = more == 0 ? first : first & (0x3F >> more);
		for (size_t k = 1; k <= more; k++) { const uint8_t b = uint8_t(v[i + k]); if ((b & 0xC0) != 0x80) return false; sign = sign << 6 | (b & 0x3F); }
		const uint32_t least[4] = {0, 0x80, 0x800, 0x10000};
		if (sign < least[more] || sign > 0x10FFFF || (sign >= 0xD800 && sign < 0xE000)) return false;
		if (sign < 32 || (sign >= 0x7F && sign < 0xA0) || (sign >= 0x202A && sign <= 0x202E) || (sign >= 0x2066 && sign <= 0x2069)) return false;
		i += more + 1;
	}
	return true;
}
/** At most so many bytes of a name, without half a letter at the end and without signs that nobody can read. What comes out always is IsText, or empty: a saved game with anything else would not open. */
inline std::string ShortText(const std::string &v, size_t most)
{
	std::string out;
	for (size_t i = 0; i < v.size();) {
		size_t end = i + 1;
		while (end < v.size() && (uint8_t(v[end]) & 0xC0) == 0x80) end++;
		const std::string one = rv::Cut(v, i, end - i);
		if (out.size() + one.size() > most) break;
		if (IsText(one)) out += one;
		i = end;
	}
	return out;
}

/** Reads the same bytes. After damage Good() is false, and what was read must be thrown away. */
class Loader : public Archive<Loader> {
public:
	explicit Loader(const std::vector<uint8_t> &bytes) : bytes(bytes) {}
	uint32_t longest = UINT32_MAX; ///< No list or text may be longer. For what strangers send.
	bool strict = false;           ///< Refuses texts that are not good UTF-8, or hold signs that cannot be seen. For what strangers send.
	void Text(const std::string &v) { if (this->strict && !IsText(v)) this->good = false; }
	bool Good() const { return this->good; }
	void Bad() { this->good = false; }
	bool AtEnd() const { return this->at == this->bytes.size(); }
	const uint8_t *Rest() const { return this->bytes.data() + this->at; } ///< What was not read yet, for who reads it in another way.
	size_t Left() const { return this->bytes.size() - this->at; }
	template <class T> void Number(T &v)
	{
		if constexpr (std::is_enum_v<T>) {
			uint64_t n = sizeof(T) == 1 ? this->Whole(1) : this->Short();
			if (n >= Beyond<T>() || n == uint64_t(T::COUNT)) { this->good = false; n = 0; }
			v = T(n);
		} else if constexpr (std::is_same_v<T, bool>) v = this->Whole(1) != 0;
		else if constexpr (std::is_same_v<T, double>) v = std::bit_cast<double>(this->Whole(8));
		else if constexpr (std::is_same_v<T, float>) v = std::bit_cast<float>(uint32_t(this->Whole(4)));
		else if constexpr (sizeof(T) == 1) v = T(this->Whole(1));
		else {
			uint64_t n = this->Short();
			if constexpr (std::is_signed_v<T>) { int64_t i = int64_t(n >> 1) ^ -int64_t(n & 1); v = T(i); if (int64_t(v) != i) this->good = false; }
			else { v = T(n); if (uint64_t(v) != n) this->good = false; }
		}
	}
	uint64_t Whole(int size)
	{
		uint64_t n = 0;
		if (this->bytes.size() - this->at < size_t(size)) { this->good = false; this->at = this->bytes.size(); return 0; }
		for (int i = 0; i < size; i++) n |= uint64_t(this->bytes[this->at++]) << (8 * i);
		return n;
	}
	uint64_t Short()
	{
		uint64_t n = 0;
		for (int shift = 0; shift < 64 && this->at < this->bytes.size(); shift += 7) {
			uint8_t b = this->bytes[this->at++];
			n |= uint64_t(b & 127) << shift;
			if (b < 128) return n;
		}
		this->good = false;
		return 0;
	}
	uint32_t Count(size_t) { uint32_t n = 0; this->Number(n); if (n > this->bytes.size() - this->at || n > this->longest) { this->good = false; n = 0; } return n; } ///< Everything takes at least one byte.
	template <class T> void Size(T &v) { v.clear(); const uint32_t n = this->Count(0); if (this->Take(n, sizeof(typename T::value_type))) v.resize(n); }
	std::atomic<int64_t> *room = nullptr; ///< Bytes of memory that lists may still ask for, also for other readers of the same file. Few bytes in a file can ask for very much.
	bool Take(uint64_t count, size_t each)
	{
		if (!this->room || count == 0) return true;
		if (count <= uint64_t(INT64_MAX) / 2 / each && this->room->fetch_sub(int64_t(count * each)) >= int64_t(count * each)) return true;
		this->good = false;
		return false;
	}

private:
	const std::vector<uint8_t> &bytes;
	size_t at = 0;
	bool good = true;
};

/** A number that shows damage. */
inline uint64_t SealOf(const uint8_t *bytes, size_t count) { Hasher h; for (size_t i = 0; i < count; i++) h.Add(bytes[i]); return h.hash; }
/** Adds that number at the end. */
inline std::vector<uint8_t> Sealed(Saver &&s) { s.Whole(SealOf(s.bytes.data(), s.bytes.size()), 8); return std::move(s.bytes); }
/** Takes it away again. False when something is damaged. */
inline bool Unseal(const std::vector<uint8_t> &bytes, std::vector<uint8_t> &inside)
{
	if (bytes.size() < 8) return false;
	inside.assign(bytes.begin(), bytes.end() - 8);
	uint64_t seal = 0;
	for (int i = 7; i >= 0; i--) seal = seal << 8 | bytes[inside.size() + size_t(i)];
	return seal == SealOf(inside.data(), inside.size());
}

} // namespace rv
