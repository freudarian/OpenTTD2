// Riverfold: a line that nobody on the way can read or change. See cipher.h.
#include "rv/cipher.h"
#include <cstring>
#define MONOCYPHER_CPP_NAMESPACE rv_monocypher
#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable: 4146 4244 4267 4701 4703)
#endif
#include "../third/monocypher.c"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace rv::secret {

namespace mono = rv_monocypher;

Key PublicOf(const Key &own) { Key k; mono::crypto_x25519_public_key(k.data(), own.data()); return k; }

/** @param pair The secret half, as Monocypher keeps it. */
static Key PairOf(Key seed, uint8_t (&pair)[64]) { Key open; mono::crypto_eddsa_key_pair(pair, open.data(), seed.data()); return open; } // It wipes the seed that it gets.
Key SignerOf(const Key &secret) { uint8_t pair[64]; return PairOf(secret, pair); }
Signature Sign(const Key &secret, std::string_view what)
{
	uint8_t pair[64];
	PairOf(secret, pair);
	Signature s;
	mono::crypto_eddsa_sign(s.data(), pair, reinterpret_cast<const uint8_t *>(what.data()), what.size());
	return s;
}
bool Signed(const Key &open, const Signature &signature, std::string_view what) { return mono::crypto_eddsa_check(signature.data(), open.data(), reinterpret_cast<const uint8_t *>(what.data()), what.size()) == 0; }

static constexpr std::string_view NAME = "Noise_NX_25519_ChaChaPoly_SHA256";
static std::string_view TextIn(const Key &k) { return {reinterpret_cast<const char *>(k.data()), k.size()}; }
static const uint8_t *BytesIn(std::string_view s) { return reinterpret_cast<const uint8_t *>(s.data()); }

/** Two keys out of the chain and something new: HKDF, as Noise says. */
static void Two(const Key &chain, std::string_view fresh, Key &first, Key &second)
{
	Key early = Hmac(chain.data(), chain.size(), fresh);
	const Key a = Hmac(early.data(), early.size(), std::string_view("\x01", 1));
	std::string more(TextIn(a));
	more += '\x02';
	const Key b = Hmac(early.data(), early.size(), more);
	first = a; second = b;
	mono::crypto_wipe(early.data(), early.size());
	mono::crypto_wipe(more.data(), more.size());
}

Veil::Veil(bool calls, const Key &own, const Key &once, std::string_view about) : calls(calls), own(own), once(once)
{
	static_assert(NAME.size() == sizeof(Key)); // A longer name would have to be summed first.
	std::memcpy(this->sum.data(), NAME.data(), this->sum.size());
	this->chain = this->sum;
	this->Mix(BytesIn(about), about.size());
}

Veil::~Veil() { for (Key *k : {&this->own, &this->once, &this->chain, &this->handshake.key, &this->to.key, &this->from.key}) mono::crypto_wipe(k->data(), k->size()); }

void Veil::Mix(const uint8_t *bytes, size_t count)
{
	std::vector<uint8_t> all(this->sum.begin(), this->sum.end());
	all.insert(all.end(), bytes, bytes + count);
	this->sum = Sha256(all.data(), all.size());
}

/** False: the other side sent a point that gives everybody the same secret. */
bool Veil::MixKey(const Key &secret, const Key &open)
{
	Key shared;
	mono::crypto_x25519(shared.data(), secret.data(), open.data());
	const bool good = !Same(shared, Key{});
	Key next;
	Two(this->chain, TextIn(shared), next, this->handshake.key);
	this->chain = next;
	this->handshake.number = 0;
	mono::crypto_wipe(shared.data(), shared.size());
	return good;
}

void Veil::Split()
{
	Key caller, called;
	Two(this->chain, {}, caller, called);
	this->to = {this->calls ? caller : called, 0};
	this->from = {this->calls ? called : caller, 0};
	mono::crypto_wipe(this->chain.data(), this->chain.size());
	mono::crypto_wipe(this->once.data(), this->once.size());
	mono::crypto_wipe(this->own.data(), this->own.size());
	mono::crypto_wipe(this->handshake.key.data(), this->handshake.key.size());
	this->ready = true;
}

static mono::crypto_aead_ctx Begun(const Key &key, uint64_t number)
{
	uint8_t nonce[12] = {};
	for (int i = 0; i < 8; i++) nonce[4 + i] = uint8_t(number >> (8 * i));
	mono::crypto_aead_ctx c;
	mono::crypto_aead_init_ietf(&c, key.data(), nonce);
	return c;
}

void Veil::Shut(Way &way, const uint8_t *more, size_t many, const uint8_t *bytes, size_t count, std::vector<uint8_t> &out)
{
	const size_t at = out.size();
	out.resize(at + count + MARK);
	mono::crypto_aead_ctx c = Begun(way.key, way.number++);
	mono::crypto_aead_write(&c, out.data() + at, out.data() + at + count, more, many, bytes, count);
	mono::crypto_wipe(&c, sizeof c);
}

bool Veil::Unshut(Way &way, const uint8_t *more, size_t many, const uint8_t *bytes, size_t count, std::vector<uint8_t> &out)
{
	if (count < MARK) return false;
	const size_t at = out.size(), text = count - MARK;
	out.resize(at + text);
	mono::crypto_aead_ctx c = Begun(way.key, way.number);
	const bool good = mono::crypto_aead_read(&c, out.data() + at, bytes + text, more, many, bytes, text) == 0;
	mono::crypto_wipe(&c, sizeof c);
	if (good) way.number++; else out.resize(at);
	return good;
}

/* ---------------------------------------------------------------- Getting to know each other */

std::vector<uint8_t> Veil::Call(std::string_view text)
{
	const Key open = PublicOf(this->once);
	std::vector<uint8_t> out(open.begin(), open.end());
	this->Mix(open.data(), open.size());
	out.insert(out.end(), text.begin(), text.end());
	this->Mix(BytesIn(text), text.size());
	return out;
}

bool Veil::Answer(const std::vector<uint8_t> &call, std::vector<uint8_t> &answer, std::string_view text)
{
	if (this->calls || this->ready || call.size() < sizeof(Key)) return false;
	std::copy(call.begin(), call.begin() + ptrdiff_t(sizeof(Key)), this->other.begin());
	this->Mix(this->other.data(), this->other.size());
	this->Mix(call.data() + sizeof(Key), call.size() - sizeof(Key));
	const Key open = PublicOf(this->once);
	this->host = PublicOf(this->own);
	answer.assign(open.begin(), open.end());
	this->Mix(open.data(), open.size());
	if (!this->MixKey(this->once, this->other)) return false;
	auto part = [&](const uint8_t *bytes, size_t count) {
		const size_t at = answer.size();
		Shut(this->handshake, this->sum.data(), this->sum.size(), bytes, count, answer);
		this->Mix(answer.data() + at, answer.size() - at);
	};
	part(this->host.data(), this->host.size());
	if (!this->MixKey(this->own, this->other)) return false;
	part(BytesIn(text), text.size());
	this->Split();
	return true;
}

bool Veil::Hear(const std::vector<uint8_t> &answer, std::string *text)
{
	constexpr size_t K = sizeof(Key);
	if (!this->calls || this->ready || answer.size() < K + K + MARK + MARK) return false;
	std::copy(answer.begin(), answer.begin() + ptrdiff_t(K), this->other.begin());
	this->Mix(this->other.data(), K);
	if (!this->MixKey(this->once, this->other)) return false;
	std::vector<uint8_t> open;
	auto part = [&](size_t at, size_t count) {
		open.clear();
		if (!Unshut(this->handshake, this->sum.data(), this->sum.size(), answer.data() + at, count, open)) return false;
		this->Mix(answer.data() + at, count);
		return true;
	};
	if (!part(K, K + MARK)) return false;
	std::copy(open.begin(), open.end(), this->host.begin());
	if (!this->MixKey(this->once, this->host)) return false;
	if (!part(K + K + MARK, answer.size() - (K + K + MARK))) return false;
	if (text) text->assign(open.begin(), open.end());
	this->Split();
	return true;
}

/* ---------------------------------------------------------------- Talking */

void Veil::Close(const uint8_t *bytes, size_t count, std::vector<uint8_t> &out) { Shut(this->to, nullptr, 0, bytes, count, out); }
bool Veil::Open(const uint8_t *bytes, size_t count, std::vector<uint8_t> &out) { return Unshut(this->from, nullptr, 0, bytes, count, out); }

} // namespace rv::secret
