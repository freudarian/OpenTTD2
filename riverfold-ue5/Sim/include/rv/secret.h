// Riverfold: passwords that never travel and never lie anywhere in a readable form.
// SHA-256 (FIPS 180-4), HMAC (RFC 2104), PBKDF2 (RFC 8018), and the exchange of proofs of SCRAM (RFC 5802).
// This does not hide what is said: the line itself must be encrypted, which is the work of the network layer.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace rv::secret {

using Key = std::array<uint8_t, 32>;

Key Sha256(const uint8_t *bytes, size_t count);
Key Hmac(const uint8_t *key, size_t key_size, std::string_view text);
Key Stretch(std::string_view password, const Key &salt, uint32_t rounds);
Key RandomKey();                           ///< From the computer's own source of chance. Never for the world.
uint64_t RandomNumber();                   ///< The same. Never 0.
bool Same(const Key &a, const Key &b);     ///< Takes equally long, wherever they differ.
std::string TextOf(const Key &key);        ///< 64 letters.

/** What somebody keeps who has to check a password. It cannot be turned back into the password. */
struct Lock {
	Key salt{}, stored{}, server{};
	uint32_t rounds = 0;                   ///< 0: no password.
	bool Closed() const { return this->rounds > 0; }
	template <class S, class A> static void Fields(S &s, A &a) { a(s.salt, s.stored, s.server, s.rounds); }
};
constexpr uint32_t ROUNDS = 600000;        ///< The advice of OWASP for this method. Takes a part of a second.
constexpr uint32_t MOST_ROUNDS = 5000000;  ///< Nobody can let another computer work longer than this.
Lock LockFor(std::string_view password, uint32_t rounds = ROUNDS); ///< Slow, on purpose.

/* Who somebody is. The secret half never leaves their computer, so whoever checks a signature learns nothing that opens another door. EdDSA of Monocypher. */
using Signature = std::array<uint8_t, 64>;
Key SignerOf(const Key &secret);           ///< The open half. Anybody may know it.
Signature Sign(const Key &secret, std::string_view what);
bool Signed(const Key &open, const Signature &signature, std::string_view what);

/** Asked anew each time, so that an answer that was overheard is of no use. */
struct Question {
	Key salt{}, once{};
	uint32_t rounds = 0;
	template <class S, class A> static void Fields(S &s, A &a) { a(s.salt, s.once, s.rounds); }
};
struct Proof {
	Key proof{}, once{};
	template <class S, class A> static void Fields(S &s, A &a) { a(s.proof, s.once); }
};
Question Ask(const Lock &lock);
/** Slow, on purpose. @param what For what the password is, so that a proof for one thing does not open another. @param reply What the other side must answer if it knows the lock. */
Proof Prove(std::string_view password, const Question &question, std::string_view what, Key *reply = nullptr);
/** @param reply The answer that shows that this side knows the lock. */
bool Opens(const Lock &lock, const Question &question, const Proof &proof, std::string_view what, Key *reply = nullptr);

} // namespace rv::secret
