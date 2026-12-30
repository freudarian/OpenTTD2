// Riverfold: a line that nobody on the way can read or change.
// It is the Noise protocol, Noise_NX_25519_ChaChaPoly_SHA256 (noiseprotocol.org): not a method of our own. The parts come from Monocypher (Sim/third, checked by Cure53 in 2020),
// except SHA-256, which was here already. Sim/tests/wire_test.cpp compares it with published test vectors.
//
// Who calls stays unknown, and who is called shows a lasting key. So a caller can see that it is the same computer as before, or the one of an invitation.
// Without that knowledge somebody in the middle could still pretend to be the host. A password closes that gap too: see Bond().
#pragma once
#include "rv/secret.h"
#include <vector>

namespace rv::secret {

Key PublicOf(const Key &own);              ///< What others may know of a lasting key.

class Veil {
public:
	static constexpr size_t MARK = 16;     ///< So many bytes longer is a closed message.
	static constexpr size_t MOST = 65535;  ///< The longest closed message.
	/** @param own The lasting key of who is called; who calls has none. @param once A new one for each line. @param about Both sides must say the same here. */
	Veil(bool calls, const Key &own, const Key &once = RandomKey(), std::string_view about = "Riverfold");
	~Veil();
	Veil(const Veil &) = delete;
	Veil &operator=(const Veil &) = delete;

	std::vector<uint8_t> Call(std::string_view text = {});                                              ///< The first message, by who calls. Its text is not hidden.
	bool Answer(const std::vector<uint8_t> &call, std::vector<uint8_t> &answer, std::string_view text = {}); ///< The second, by who is called. Then this side is ready. False: end the line.
	bool Hear(const std::vector<uint8_t> &answer, std::string *text = nullptr);                              ///< By who calls. Then this side is ready too.
	bool Ready() const { return this->ready; }

	/** Puts it closed behind `out`. At most MOST - MARK bytes. */
	void Close(const uint8_t *bytes, size_t count, std::vector<uint8_t> &out);
	/** Puts it open behind `out`. False: it was changed, repeated, or one is missing. End the line. */
	bool Open(const uint8_t *bytes, size_t count, std::vector<uint8_t> &out);

	const Key &Host() const { return this->host; } ///< The lasting key of who is called.
	const Key &Bond() const { return this->sum; }  ///< Only the two ends of one line have the same one. In a proof of a password it shows that nobody stands between.
private:
	struct Way { Key key{}; uint64_t number = 0; };
	bool calls, ready = false;
	Key own, once, chain, sum, host{}, other{};
	Way handshake, to, from;
	void Mix(const uint8_t *bytes, size_t count);
	bool MixKey(const Key &secret, const Key &open);
	void Split();
	static void Shut(Way &way, const uint8_t *more, size_t many, const uint8_t *bytes, size_t count, std::vector<uint8_t> &out);
	static bool Unshut(Way &way, const uint8_t *more, size_t many, const uint8_t *bytes, size_t count, std::vector<uint8_t> &out);
};

} // namespace rv::secret
