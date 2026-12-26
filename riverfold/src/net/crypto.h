/*
 * This file is part of Riverfold, a game derived from OpenTTD.
 * Riverfold is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * Riverfold is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with Riverfold. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file crypto.h Keys and encryption between a server and its clients. Adapted from src/network/network_crypto.h of OpenTTD. */

#ifndef RIVERFOLD_NET_CRYPTO_H
#define RIVERFOLD_NET_CRYPTO_H

#include <array>
#include <string_view>

#include "bytes.h"

namespace rf::net {

using Key = std::array<uint8_t, 32>;
using Nonce = std::array<uint8_t, 24>;
using Mac = std::array<uint8_t, 16>;

/** Random bytes that nobody can guess. Never for the simulation. */
void SecretRandom(uint8_t *to, size_t size);

/** What a password becomes before somebody keeps it. */
Key HashPassword(std::string_view password, const Key &salt);
bool IsSame(const Key &a, const Key &b);

/** Encrypts one direction of a connection. */
class Cipher {
public:
	Cipher() = default;
	Cipher(const uint8_t *key, const Nonce &nonce);
	Cipher(const Cipher &) = delete;
	Cipher &operator=(const Cipher &) = default;
	~Cipher();

	Mac Encrypt(uint8_t *data, size_t size);
	/** @return False when somebody changed the data, or when the key is wrong. */
	bool Decrypt(const Mac &mac, uint8_t *data, size_t size);

private:
	std::array<uint64_t, 6> context{}; ///< A crypto_aead_ctx.
};

/**
 * The start of a connection. Both sides make a key pair, and mix the password of the game into the shared key.
 * Without the right password, the response of the client does not fit.
 */
class KeyExchange {
public:
	KeyExchange();
	~KeyExchange();
	KeyExchange(const KeyExchange &) = delete;
	KeyExchange &operator=(const KeyExchange &) = delete;

	/* At the server. */
	Bytes Challenge();
	bool CheckResponse(const Bytes &response, std::string_view password);
	Bytes Accept();

	/* At the client. */
	bool Respond(const Bytes &challenge, std::string_view password, Bytes &response);
	bool Accepted(const Bytes &accept);

	Cipher ToServer() const { return Cipher(this->keys.data(), this->nonce); }
	Cipher ToClient() const { return Cipher(this->keys.data() + 32, this->nonce); }

private:
	Key secret;
	Key own;   ///< Public key.
	Nonce first_nonce;
	Nonce nonce;
	std::array<uint8_t, 64> keys{};

	bool Mix(const Key &peer, bool server, std::string_view password);
};

} // namespace rf::net

#endif /* RIVERFOLD_NET_CRYPTO_H */
