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

/** Goes up when a saved struct gets another field. New fields come at the end of Fields, with a.Since(SAVE_VERSION, s.field). See Docs/saving.md. */
constexpr uint32_t SAVE_VERSION = 1;

/** Walks through the fields. The three ways of use below say what happens with a number, and with the size of a list. */
template <class Me> class Archive {
public:
	uint32_t version = SAVE_VERSION; ///< Of the save. When loading it can be older.
	template <class... T> void operator()(T &...v) { (this->One(v), ...); }
	/** A field that older saves do not have. There it keeps the value that a new struct gives it. */
	template <class T> void Since(uint32_t first, T &v) { if (this->version >= first) this->One(v); }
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

/** Reads the same bytes. After damage Good() is false, and what was read must be thrown away. */
class Loader : public Archive<Loader> {
public:
	explicit Loader(const std::vector<uint8_t> &bytes) : bytes(bytes) {}
	bool Good() const { return this->good; }
	bool AtEnd() const { return this->at == this->bytes.size(); }
	template <class T> void Number(T &v)
	{
		if constexpr (std::is_enum_v<T>) {
			uint64_t n = sizeof(T) == 1 ? this->Whole(1) : this->Short();
			if (n >= uint64_t(T::COUNT)) { this->good = false; n = 0; }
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
	uint32_t Count(size_t) { uint32_t n = 0; this->Number(n); if (n > this->bytes.size() - this->at) { this->good = false; n = 0; } return n; } ///< Everything takes at least one byte.
	template <class T> void Size(T &v) { v.clear(); v.resize(this->Count(0)); }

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
