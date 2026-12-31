// Riverfold: passwords. See secret.h.
#include "rv/secret.h"
#include <bit>
#include <cstring>
#include <random>
#ifdef _WIN32
/* Declared here, because the headers of Windows bring many short words along. See "BCryptGenRandom function" at Microsoft Learn. */
extern "C" __declspec(dllimport) long __stdcall BCryptGenRandom(void *algorithm, unsigned char *out, unsigned long size, unsigned long flags);
#	ifdef _MSC_VER
#		pragma comment(lib, "bcrypt.lib")
#	endif
#elif __has_include(<sys/random.h>)
#	include <sys/random.h>
#	define RV_ASK_SYSTEM
#endif

namespace rv::secret {

namespace {
constexpr uint32_t K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

/** The sum so far. A copy goes on from the same place, which makes Stretch twice as fast. */
struct Sum {
	uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	uint8_t rest[64];
	uint64_t count = 0;

	void Block(const uint8_t *p)
	{
		uint32_t w[64];
		for (int i = 0; i < 16; i++) w[i] = uint32_t(p[i * 4]) << 24 | uint32_t(p[i * 4 + 1]) << 16 | uint32_t(p[i * 4 + 2]) << 8 | p[i * 4 + 3];
		for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (std::rotr(w[i - 15], 7) ^ std::rotr(w[i - 15], 18) ^ (w[i - 15] >> 3)) + w[i - 7] + (std::rotr(w[i - 2], 17) ^ std::rotr(w[i - 2], 19) ^ (w[i - 2] >> 10));
		uint32_t s[8];
		std::memcpy(s, this->h, sizeof s);
		for (int i = 0; i < 64; i++) {
			const uint32_t a = s[7] + (std::rotr(s[4], 6) ^ std::rotr(s[4], 11) ^ std::rotr(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i];
			const uint32_t b = (std::rotr(s[0], 2) ^ std::rotr(s[0], 13) ^ std::rotr(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
			s[7] = s[6]; s[6] = s[5]; s[5] = s[4]; s[4] = s[3] + a; s[3] = s[2]; s[2] = s[1]; s[1] = s[0]; s[0] = a + b;
		}
		for (int i = 0; i < 8; i++) this->h[i] += s[i];
	}
	void Add(const uint8_t *p, size_t n)
	{
		for (size_t i = 0; i < n; i++) {
			this->rest[this->count++ % 64] = p[i];
			if (this->count % 64 == 0) this->Block(this->rest);
		}
	}
	Key End()
	{
		const uint64_t bits = this->count * 8;
		const uint8_t one = 0x80, none = 0;
		this->Add(&one, 1);
		while (this->count % 64 != 56) this->Add(&none, 1);
		uint8_t size[8];
		for (int i = 0; i < 8; i++) size[i] = uint8_t(bits >> (56 - 8 * i));
		this->Add(size, 8);
		Key out;
		for (int i = 0; i < 32; i++) out[size_t(i)] = uint8_t(this->h[i / 4] >> (24 - 8 * (i % 4)));
		return out;
	}
};

/** An HMAC with the key already in it. */
struct Keyed {
	Sum in, out;
	Keyed(const uint8_t *key, size_t size)
	{
		uint8_t pad[64] = {};
		if (size > 64) { const Key k = Sha256(key, size); std::memcpy(pad, k.data(), k.size()); }
		else if (size) std::memcpy(pad, key, size);
		for (uint8_t &b : pad) b ^= 0x36;
		this->in.Add(pad, 64);
		for (uint8_t &b : pad) b ^= 0x36 ^ 0x5c;
		this->out.Add(pad, 64);
	}
	Key Of(const uint8_t *text, size_t size) const
	{
		Sum a = this->in, b = this->out;
		a.Add(text, size);
		const Key k = a.End();
		b.Add(k.data(), k.size());
		return b.End();
	}
};

Key Mix(const Key &a, const Key &b) { Key out; for (size_t i = 0; i < out.size(); i++) out[i] = a[i] ^ b[i]; return out; }
Key HmacOf(const Key &key, std::string_view text) { return Hmac(key.data(), key.size(), text); }

/** Everything that both sides have said. */
std::string Said(const Question &q, const Key &once, std::string_view what)
{
	std::string s = "riverfold ";
	s += what;
	s += '\n';
	for (const Key *k : {&q.salt, &q.once, &once}) s.append(reinterpret_cast<const char *>(k->data()), k->size());
	return s + std::to_string(q.rounds);
}
} // namespace

Key Sha256(const uint8_t *bytes, size_t count) { Sum s; s.Add(bytes, count); return s.End(); }
Key Hmac(const uint8_t *key, size_t key_size, std::string_view text) { return Keyed(key, key_size).Of(reinterpret_cast<const uint8_t *>(text.data()), text.size()); }

Key Stretch(std::string_view password, const Key &salt, uint32_t rounds)
{
	const Keyed keyed(reinterpret_cast<const uint8_t *>(password.data()), password.size());
	uint8_t first[36] = {};
	std::memcpy(first, salt.data(), 32);
	first[35] = 1;
	Key u = keyed.Of(first, 36), out = u;
	for (uint32_t i = 1; i < rounds; i++) { u = keyed.Of(u.data(), u.size()); out = Mix(out, u); }
	return out;
}

Key RandomKey()
{
	Key k;
	/* The system itself knows best. The library of the language only stands in when it has no answer. */
#ifdef _WIN32
	if (BCryptGenRandom(nullptr, k.data(), static_cast<unsigned long>(k.size()), 2 /* BCRYPT_USE_SYSTEM_PREFERRED_RNG */) == 0) return k;
#elif defined(RV_ASK_SYSTEM) && defined(__linux__)
	if (getrandom(k.data(), k.size(), 0) == long(k.size())) return k;
#elif defined(RV_ASK_SYSTEM) && defined(__APPLE__)
	if (getentropy(k.data(), k.size()) == 0) return k;
#endif
	std::random_device chance;
	for (size_t i = 0; i < k.size(); i += 4) { const uint32_t v = chance(); for (size_t b = 0; b < 4; b++) k[i + b] = uint8_t(v >> (8 * b)); }
	return k;
}

bool Same(const Key &a, const Key &b)
{
	uint8_t other = 0;
	for (size_t i = 0; i < a.size(); i++) other = uint8_t(other | (a[i] ^ b[i]));
	return other == 0;
}

std::string TextOf(const Key &key)
{
	std::string s;
	for (uint8_t b : key) { s += "0123456789abcdef"[b >> 4]; s += "0123456789abcdef"[b & 15]; }
	return s;
}

static Lock Made(std::string_view password, const Key &salt, uint32_t rounds)
{
	Lock l;
	l.salt = salt;
	l.rounds = rounds;
	const Key long_one = Stretch(password, l.salt, rounds), client = HmacOf(long_one, "Client Key");
	l.stored = Sha256(client.data(), client.size());
	l.server = HmacOf(long_one, "Server Key");
	return l;
}

Lock LockFor(std::string_view password, uint32_t rounds) { return Made(password, RandomKey(), rounds); }
Lock LockFor(const Key &key) { return Made(TextOf(key), Key{}, 1); }
uint64_t RandomNumber() { const Key k = RandomKey(); uint64_t n = 0; for (int i = 0; i < 8; i++) n = n << 8 | k[size_t(i)]; return n ? n : 1; }
Question AskKey(const Key &once) { return {Key{}, once, 1}; }
Question Ask(const Lock &lock) { return {lock.salt, RandomKey(), lock.rounds}; }

Proof Prove(std::string_view password, const Question &question, std::string_view what, Key *reply)
{
	Proof p;
	p.once = RandomKey();
	const Key long_one = Stretch(password, question.salt, question.rounds), client = HmacOf(long_one, "Client Key"), stored = Sha256(client.data(), client.size());
	const std::string said = Said(question, p.once, what);
	p.proof = Mix(client, HmacOf(stored, said));
	if (reply) *reply = HmacOf(HmacOf(long_one, "Server Key"), said);
	return p;
}

bool Opens(const Lock &lock, const Question &question, const Proof &proof, std::string_view what, Key *reply)
{
	const std::string said = Said(question, proof.once, what);
	const Key client = Mix(proof.proof, HmacOf(lock.stored, said));
	if (!lock.Closed() || !Same(Sha256(client.data(), client.size()), lock.stored)) return false;
	if (reply) *reply = HmacOf(lock.server, said);
	return true;
}

} // namespace rv::secret
